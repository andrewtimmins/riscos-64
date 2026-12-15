# Sound

This chapter covers the whole sound system: playback, recording, the
drivers, volume, the desktop controls, translated 26/32-bit sound code
and how Linux programs' audio gets to the hardware. The SWI reference
for the new SoundStream module is in [Sound streams (SoundStream)](21-SoundStream.md).

Legend used throughout this volume:

| Mark | Meaning |
|---|---|
| **5.30** | Same interface as RISC OS 5.30. Use the RISC OS 5.30 PRM. |
| **Changed** | 5.30 interface with a RiscOS-64 difference, described here. |
| **New** | RiscOS-64's own. Fully documented here. |

## Introduction

RiscOS-64 keeps RISC OS 5.30's whole sound stack: SoundDMA (level 0),
SoundChannels (level 1), SoundScheduler (level 2), the voice modules,
SharedSound and SoundControl. Each one is a C port with 5.30's SWIs,
commands and service calls. RiscOS-64 adds four things:

- **SoundStream**, so that user-mode programs (POSIX ports, SDL, the
  PulseAudio library) can play and record without installing a
  handler.
- **Sound input** (microphones), through SoundStream.
- **New output devices**: HDMI driven by the HAL, the Pinebook Pro's
  ES8316 codec, USB Audio Class devices and Bluetooth A2DP headsets.
- The **desktop controls**: the !Volume status item, the on-screen
  volume display, and Configure's Sound and Microphone pages.

## Overview

### There is one mixer, and it is SharedSound

The code has exactly one software mixer, **SharedSound** (5.30's
module, ported). SoundStream is not a mixer. Each SoundStream stream is
one SharedSound handler, and SharedSound steps it to the output rate,
applies its volume and mixes it with every other handler (comment at
the top of `Sources/HWSupport/Sound/SoundStream/c/module`). The
PulseAudio library adds no mixing, resampling or volume of its own
(`Ports/recipes/libpulse/files/stream.c`). The 8-bit
SoundChannels path sits beside SharedSound, not on top of it. Both are
called from the same SoundDMA buffer fill.

```mermaid
flowchart TB
  subgraph Programs
    A[Native module: SharedSound handler]
    B[User-mode program: SoundStream_Write]
    C[Linux program: libpulse / SDL2 / PortAudio]
    D[26/32-bit program: Sound_Configure level 1/2 handler]
    E[Voice modules: WaveSynth, StringLib, Percussion]
  end
  C --> B
  B -->|one handler per stream| SS[SharedSound: step, volume, saturating mix]
  A --> SS
  D -->|Translate -sound task| L1
  E --> L1[SoundChannels level 1, SoundScheduler level 2]
  L1 --> DMA[SoundDMA fill, on the device's thread]
  SS -->|Sound_LinearHandler| DMA
  DMA --> DEV{default sound controller}
  DEV --> BCM[BCMSound: Pi 3.5 mm jack via VCHIQ]
  DEV --> HDMI[HDMIAudio: Pi HDMI via HAL MAI + DMA]
  DEV --> RK[RKSound: RK3399 I2S1 + ES8316]
  DEV --> USBA[USB Audio Class playback]
  DEV --> A2DP[Bluetooth A2DP sink]
```

### The order of one buffer fill

`Sources/HWSupport/Sound/SoundDMA/c/fill` makes each buffer in 5.30's
order (s.Sound0):

1. Note any change in channel count, gain or stereo positions.
2. Level 2: the scheduler (SoundScheduler).
3. Level 1: the channels (SoundChannels and the voices), one byte per
   channel per sample, in VIDC log format.
4. Convert those bytes to 16-bit stereo through the log table, placed
   by stereo position, scaled and clipped.
5. Call the **linear handler** (`Sound_LinearHandler`): SharedSound,
   which mixes every handler and every SoundStream stream into the
   buffer. It is told whether the buffer holds sound (1), silence (2)
   or nothing valid (0).
6. Mono, 2x oversampling and stereo reversal, as the flags say.
7. Keep the last sample for the next buffer.

### Threads, not interrupts (Changed)

On 5.30 the fill runs in an RTSupport routine or an interrupt, with
interrupts off, and the sound SWIs are entered with interrupts off.
On RiscOS-64:

- The output device asks for each buffer from its **own thread**. All
  the drivers are synchronous devices (HAL audio device API 3,
  `AudioFlag_Synchronous`). Each one runs a worker (`OS_Worker`) at
  real-time level 7 (`AUDIO_LEVEL`, `Sources/HWSupport/Sound/HDMIAudio/c/module`),
  the same for every audio path including Bluetooth's.
- SoundDMA's state belongs to the module and is protected by a spin
  lock that is held only while the fill copies what it needs. A SWI
  that removes something a fill might be using (a level 1 or 2
  handler, the linear handler) waits until no fill is running
  (`sounddma_wait_fill`, `Sources/HWSupport/Sound/SoundDMA/c/module`).
- SharedSound's handler table has a lock that the fill only *tries*.
  If a SWI holds it, the fill leaves the buffer as it is, which is
  5.30's "paused" behaviour. 5.30's CallBack and Process handlers are
  called in the same pass, after the Immediate ones, rather than from
  a later `OS_AddCallBack` (`Sources/HWSupport/Sound/SharedSound/c/module`).
- SoundChannels shares a spin lock between its SWIs and the fill. The
  fill releases it while a voice fills, as 5.30 lets interrupts in
  (`Sources/HWSupport/Sound/SoundChannels/c/module`).
- SoundScheduler keeps 5.30's 256-slot wheel and 8 KB element pool to
  the element. A spin lock replaces interrupts-off, and it is never
  held while an event is dispatched
  (`Sources/HWSupport/Sound/SoundScheduler/c/module`).

How the modules find each other is RiscOS-64's own. 5.30 used fixed
addresses in kernel workspace (`SoundLevel0Base`, `SoundLevel1Base`).
RiscOS-64 uses C function tables (`Sources/HWSupport/Sound/Common/h/soundsys`),
found the same way 5.30 finds them: `Sound_Configure` R3/R4,
`Sound_InstallVoice` and the HAL device list.

### Only native code is called directly

A voice generator, linear handler, scheduled event or SharedSound
handler must be **native module code**. The test is
`sound_native_code()`: the address must lie in the module area
`&8000_0000` to `&1_0000_0000`. A voice must also carry
`SOUND_VOICE_MAGIC` (`&34365643`, "CV64").
Source: `Sources/HWSupport/Sound/Common/h/soundsys`.

- SharedSound handlers are AAPCS64 functions. They receive 5.30's
  R0-R7 as their first eight arguments and the fill code table (5.30's
  R8) as the ninth, and return the new flags (5.30's R3 on exit).
  Source: `Sources/HWSupport/Sound/Common/h/sharedsound`.
- A level 1 or 2 handler from 26/32-bit code is bridged by the
  translator (see [Translated sound code](#translated-26-and-32-bit-sound-code)).
- A 32-bit **voice generator** is refused by `Sound_InstallVoice`.
- A 32-bit **scheduled event** is dropped.

## Technical details

### Output devices (drivers)

All the output drivers are HAL audio controller devices that SoundDMA
finds in the kernel's device list (`OS_Hardware 4`, `Service_Hardware`),
as on 5.30.

| Module | Hardware | Rates | Mixer | Status |
|---|---|---|---|---|
| BCMSound | Pi 3.5 mm jack, VideoCore "AUDS" service over VCHIQ | 8, 11.025, 12, 16, 22.05, 24, 32, 44.1, 48 kHz | yes: one channel, -1638 to +64 (dB×16) | 5.30 port, **Changed** destination |
| HDMIAudio | Pi HDMI: the HAL's encoder MAI, fed by DMA | 32, 44.1, 48 kHz (CTA-861 basic audio) | no | **New** |
| RKSound | RK3399 I2S1 + Everest ES8316 (Pinebook Pro) | 48 kHz only | codec gain | **New** |
| PCMSound | Pi 3 40-pin header: the BCM2835 PCM/I2S block, DMA, to a DAC needing no set-up (PCM5102A, HiFiBerry DAC) | 48 kHz only | no | **New** |
| RP1Sound | Pi 5 40-pin header: RP1's I2S0 on GPIO 18 to 21 with RP1's DMA, to a DAC (and from an ADC) needing no set-up. Written without the board; not yet heard | 48 kHz | no | **New** |
| USB (uaudiodrv) | USB Audio Class 1/2 OUT endpoints | 48 kHz 16-bit if offered, else nearest | feature unit | **New** |
| Bluetooth (a2dp) | A2DP sink (headphones, speakers), SBC | the stream's one rate | no | **New** |

**The I2S header drivers** (`Sources/HWSupport/Sound/PCMSound`, `RP1Sound`) follow
HDMIAudio's shape: a worker at level 7 keeps a ring of periods about 40 ms ahead of the
DMA. The HAL describes the path and the codec (HAL_Audio). Commands, all **New**:

| Command | Effect |
|---|---|
| `*AudioCodec [off\|hifiberry-dac\|generic]` | What is on the board's I2S connector: off, hifiberry-dac (a PCM5102A DAC) or generic (an I2S DAC and ADC needing no set-up). With no word, says which. Every board's I2S driver has it; Configure's Sound page writes it in `Boot.PreDesk.SndSetup` |
| `*RP1SoundCodec [off\|hifiberry-dac\|generic]` | The same, RP1Sound's own name for it |
| `*PCMSoundStats [-reset]`, `*RP1SoundStats [-reset]` | Periods played and filled, underruns, and the DMA and I2S registers (RP1Sound: also the codec and how each block's end was seen); `-reset` zeroes the counts |

**BCMSound** (`Sources/HWSupport/Sound/BCMSound/c/module`) keeps
5.30's messages and their order, its buffer bookkeeping, about 50 ms
queued ahead, the rate table and the mixer. What changed:

- The destination is always the **headphone jack**
  (`AUDIO_DEST_HEADPHONES`, CONTROL sent after every OPEN). On 5.30 it
  is `AUDIO_DEST_AUTO`, so the firmware drives HDMI. Here the HAL owns
  HDMI, and firmware audio reaching into it blanked the monitor.
- All VideoCore traffic goes through one worker. Buffers are copied
  into a ring of 32 uncached buffers, because VCHIQ bulk transfers are
  read some time after they are queued.

**HDMIAudio** (`Sources/HWSupport/Sound/HDMIAudio/c/module`) follows
Linux's vc4 arrangement:

- The HAL sets up the encoder's MAI (`HAL_HDMIAudio`).
- The module converts each 16-bit stereo buffer to IEC958 subframes
  (alsa-lib's layout) and keeps a cyclic DMA ring about 40 ms ahead.
- The DMA interrupt only counts periods. A period reached before it
  was refilled is an underrun: it replays its old contents and is
  counted.

**RKSound** (`Sources/HWSupport/Sound/RKSound/c/module`, `c/es8316`,
`c/pl330`) drives the PL330 DMA into I2S1:

- The 12.288 MHz master clock is divided by 4 for the bit clock and
  by 64 for the frame, giving **48000 Hz, the only rate offered**.
  SharedSound steps everything else to it.
- The speaker amplifier is on while nothing is in the headphone jack.
  It is always on where the jack is the serial console
  (`HAL_AUDIO_FLAG_JACK_IS_UART`). The headphone outputs stay on and
  feed the speaker (`jack_check`).
- The file-header comments still say "nothing here has been heard
  yet". They predate board testing.

**USB Audio Class** playback (`Sources/HWSupport/USB/c/uaudiodrv`):

- Added as a sound controller and made the default controller when
  the device is found.
- Eight 1 ms isochronous transfers are kept queued, with a ring 40 ms
  ahead. The feedback endpoint is honoured for asynchronous devices.
- On unplug, SoundDMA goes back to the previous controller
  (`Service_Hardware`).

**Bluetooth A2DP** (`Sources/HWSupport/Bluetooth/c/a2dp`, `c/avdtp`,
`c/sbc`):

- The device is added once a sink's stream is configured and made the
  default controller, as PulseAudio's module-switch-on-connect does.
  It is removed when the stream goes.
- Buffers are asked for at the stream's pace, encoded as SBC and sent
  as RTP media packets of up to 15 frames.
- `Sound_Enable` starts the stream (AVDTP Start). Disabling suspends
  it.
- A sink lost to a link timeout is retried after 1, 2, 4, 8, 16, 32
  and 64 s.
- AVRCP is also present (`c/avrcp`).

### Choosing the output

The output is the **default sound controller**. Ways to change it:

- `Sound_SelectDefaultController` (**5.30**).
- Configure's Sound page.
- Automatically, when a USB audio device or an A2DP sink arrives.

`Sound_EnumerateControllers` and `Sound_ControllerInfo` list the
controllers (**5.30**).

### Sample rates and resampling

| Stage | What it does | Source |
|---|---|---|
| SoundDMA | Plays at one of the controller's rates (`Sound_SampleRate`, **5.30**). | `SoundDMA/c/module` |
| SharedSound | Linear driver picks the nearest `Sound_SampleRate` to the rate asked. Each handler has its own rate; SharedSound steps it (8.24 fixed point) to the output rate. | `SharedSound/c/module` |
| SoundStream output | Opens at any rate. `SharedSound_SampleRate` sets the handler's rate (Hz×1024), so SharedSound does the conversion. | `SoundStream/c/module` |
| SoundStream input | Converts from the device rate to the stream's rate by linear interpolation. Mono devices become stereo. | `SoundStream/h/resample` |

### Latency

These figures are read from the code, not measured:

| Path | Buffering | Source |
|---|---|---|
| BCMSound | about 50 ms queued (at least two buffers, two more at 8 and 16 kHz) | `BCMSound/c/module` |
| HDMIAudio, RKSound, USB playback | about 40 ms ahead of the DMA | the three modules |
| A2DP | one SoundDMA buffer plus the sink's own | `Bluetooth/c/a2dp` |
| SoundStream ring | 16 KB minimum (about 85 ms at 48 kHz), 64 KB maximum; at least twice the block size given to `SoundStream_Open` | `SoundStream/c/module` (`RING_MIN`, `RING_MAX`) |
| libpulse | reports a 40 ms sink latency; its feeder moves 10 ms at a time | `Ports/recipes/libpulse/files/stream.c` |

The 16 KB minimum is deliberate. RKSound stops after 3 s of silence
and then asks for about ten buffers in a burst every 50 ms. A 4 KB
ring underran in every burst, and VLC's clock stalled (comment at
`RING_MIN`).

### Microphones and sound input (New)

Input is SoundStream's alone (`Sources/HWSupport/Sound/SoundStream/c/input`):

- A driver registers an input device with `SoundStream_Register`,
  passing a `soundstream_input_t` (`Sources/HWSupport/Sound/Common/h/soundinput`).
  It gets back a device number and a `push` function.
- SoundStream calls `start` when the device's first stream opens and
  `stop` when its last stream closes.
- The driver calls `push` from a thread (never from an interrupt)
  with interleaved 16-bit frames.
- Each input stream has a ring (16 KB to 256 KB). If a reader falls
  behind, `push` drops what does not fit and counts it as an overrun.

Registered inputs:

| Driver | Input name | Format |
|---|---|---|
| RKSound | "Built-in microphone" | ES8316 ADC, mono, 48 kHz, gain through PGA + ADC (`RKSound/c/module`, `cap_register`) |
| USB Audio Class | "USB: \<product\>" | IN endpoint; feature unit volume and mute; 16-bit from the top of each subslot (`USB/c/uaudiodrv`) |

The Pi has no built-in input. A USB microphone works on both boards.

### Volume and mute

- The machine's volume is the **default controller's system mixer
  channel**: SoundControl category 0 (`SoundCtrl_GetMix`/`SetMix`,
  **5.30**).
- These all change that one control:
  - the keyboard's volume keys (`Sources/HWSupport/USB/c/consumer`);
  - the !Volume panel;
  - Configure's Sound page;
  - any PulseAudio client's sink volume
    (`Ports/recipes/libpulse/files/riscos.c`, `pa__system_volume`).
- Each program's own level is its SharedSound handler volume
  (`SharedSound_HandlerVolume`, **5.30**).
- A volume key press also calls **Notify_OSD** (`&82807`) with R1 = 0
  (volume). The Notify module shows the on-screen level. Brightness
  keys use R1 = 1. Notify is documented in the desktop volume.

**!Volume** (`Sources/HWSupport/Sound/SoundControl/App/c/volume`,
started by `*Desktop_Volume`, **New**):

- Modern look only: a status item on the right of the icon bar
  (`Wimp_Extend 67`, order 30, after Wi-Fi's 10 and Bluetooth's 20,
  before the battery's 40). In the Classic look it shows no icon.
- The speaker icon has zero to three waves for the level, or a cross
  when muted.
- Select opens a transient panel with a level bar, Mute and "Sound
  settings...". Menu gives Info, Mute, Sound settings... and Quit.
  Adjust does nothing.
- The level is shown as 0 to 100% of `SoundCtrl_ExamineMixer`'s range.
- With no mixer, the program exits.

### Configure: Sound and Microphone pages (New)

**Sound page** (`Sources/SystemRes/DesktopBoot/Configure/c/sndsetup`):

| Section | What it sets |
|---|---|
| Output | Controller list. Volume in 5% steps, heard at once. Cancel restores it. |
| Input | SoundStream inputs, level and mute (`SoundStream_Input` 2 and 4). |
| Beeps | WimpFlags bit 4, loud or quiet (CMOS `&10` bit 1), voice (CMOS `&94`), Try. |

Set writes:

- `Choices:Boot.PreDesk.SndSetup`: an `*Audio` line and `*MixVolume`;
  5.30's other lines are kept.
- `Choices:Boot.PreDesk.MicSetup`.
- CMOS.

**Microphone page** (`Sources/SystemRes/DesktopBoot/Configure/c/micsetup`):

- Input chooser, level in dB, Mute.
- "Test microphone" opens an input stream and reads it ten times a
  second. The meter goes green, then amber above -12 dB, then red
  above -3 dB. Nothing is kept.
- Set writes `*SoundInput` lines to `Choices:Boot.PreDesk.MicSetup`.

### Translated 26- and 32-bit sound code

There are two cases.

**Level 1 and level 2 handlers** (`Sound_Configure` R3/R4) **work.**
The translator installs a native stand-in for each, a `sound_level1_t`
(`Sources/Programmer/Translator/c/sound`):

1. For every buffer, the stand-in copies the logical buffer and wakes
   a dedicated translated task, "Translate -sound". The translator
   starts this task the first time a handler is installed and keeps it.
2. The task runs the program's fill code in the shared 32-bit module
   area while holding the 32-bit world's lock, then copies the buffer
   back.
3. A buffer that is not done within a few buffer times is left silent.

Only a handler in the shared 32-bit module area can be bridged.
`Sound_Configure`'s returned R3/R4 give the 32-bit caller back its own
block, so save-and-restore code works. Digital Symphony's ProRM is
the case this was built for.

**Voice generators do not work.** SoundChannels' `Sound_InstallVoice`
refuses any voice that is not native C carrying `SOUND_VOICE_MAGIC`
(`Sources/HWSupport/Sound/SoundChannels/c/module`, line 364). A
32-bit program that installs its own voice module therefore gets an
error. MineHunt's `!Run` loads such sound modules. An error in a
translated module's initialisation now fails only that `*RMLoad`; it
no longer kills the translator's host task (comment in
`Sources/Programmer/Translator/c/bridge`, around line 284). The
program runs without its own voices. The built-in native voices
(WaveSynth-Beep, StringLib, Percussion) are available to translated
programs through 5.30's SWIs.

### Linux programs' audio

Linux programs never reach a driver directly. Every path ends in one
SoundStream stream per program stream, and therefore one SharedSound
handler:

```mermaid
flowchart LR
  FF[Firefox / Chromium / VLC] --> PULSE[libpulse.so.0, ours]
  SDLAPP[SDL2 games, mpv] --> SDL[libSDL2 'riscos' driver]
  PA[PortAudio programs] --> PAR[PortAudio riscos host]
  PULSE --> SST[SoundStream_Write / _Read]
  SDL --> SST
  PAR --> SST
  SST --> SHS[SharedSound handler per stream]
  SHS --> DMA2[SoundDMA] --> HW[default controller]
```

- **PulseAudio** (`Ports/recipes/libpulse`). RiscOS-64's own
  `libpulse.so.0`, `libpulse-simple.so.0` and
  `libpulse-mainloop-glib.so.0`. They export all 388 names of Debian's
  libpulse0 17.0 under `PULSE_0`, and there is no server.
  - A playback `pa_stream` is one SoundStream stream at the program's
    own rate. libpulse converts any sample format or channel layout to
    16-bit stereo, without changing the rate.
  - A feeder thread moves 10 ms at a time. Timing comes from
    `SoundStream_Info`.
  - Stream volume is `SharedSound_HandlerVolume`. Sink volume is the
    system mixer.
  - Record streams are SoundStream input streams, with one source per
    SoundStream input plus a monitor source that cannot be recorded
    from (`files/context.c`).
- **SDL2** (`Ports/recipes/sdl2/files/SDL_riscosaudio.c`).
  Opens at the output's own rate, 16-bit stereo, so SDL does any
  conversion. Its audio thread is paced by `SoundStream_Write` waiting
  on a full ring.
- **PortAudio**:
  `Ports/recipes/portaudio/files/pa_riscos_soundstream.c`.
- **ALSA** (`Doc/Plans/LinuxBinaries` 6.2). A Debian program using
  Debian's `libasound.so.2` directly plays through SoundStream: the launcher (`Ports/apps/UnixGUI/launch`, after `prepare`) appends
  `/opt/unixgui/share/alsa/riscos.conf` to `ALSA_CONFIG_PATH` (after the
  program's own `alsa.conf`, or Debian's in `!UnixGUI.share.alsa` for one that
  carries none) and sets `ALSA_PLUGIN_DIR` to `/opt/unixgui/lib/alsa-lib`.
  `riscos.conf` makes ALSA's `default` PCM and control Debian's alsa-plugins
  `pulse` plugins, unmodified, which talk to our `libpulse.so.0`: each PCM is
  one SoundStream stream mixed by SharedSound, its rate stepped there, and the
  control is the system mixer (SoundControl). ALSA adds no mixing, resampling
  or volume of its own (05/12/2026; packaged by `mkappsunix`).
  A person's `~/.asoundrc` is still read last and may override.
- **OSS and PipeWire** have no implementation.

### Video and audio synchronisation (mpv and hardware decode)

- mpv is built with SDL audio only. ALSA, Pulse and PipeWire are off
  (`Ports/recipes/mpv/Recipe`).
- Its audio clock is therefore whatever SDL reports. The RiscOS-64
  SDL driver has no delay query of its own; it relies on
  `SoundStream_Write` pacing.
- Hardware decode goes through FFmpeg's V4L2 M2M decoders on
  VideoDecode's `/dev/video10` (`--hwdec=v4l2m2m-copy`), or DRM PRIME
  frames to the WaylandServer (`--vo=dmabuf-wayland --hwdec=drm`).
  Neither path changes the audio side.
- Programs on libpulse (VLC, Firefox) get a timing estimate from
  `SoundStream_Info`'s bytes played plus a 40 ms sink latency.
- No A/V-sync code specific to RiscOS-64 was found beyond this.

## Service calls

| Service | Number | Status | Notes |
|---|---|---|---|
| Service_Sound | &54 | **5.30** | Reasons 0, 1, 6, 7, 8, 9, 10 as 5.30. SoundStream acts on 7 (SharedSound dying) by closing its streams. |
| Service_Hardware | &D9 | **5.30** | SoundDMA and SoundControl track devices coming and going. Used for USB and A2DP hot-plug. |
| Service_ProcessEnded | &81C42 | **New** (kernel) | SoundStream closes the ending task's streams. |

## SWI calls

| Chunk | Module | Status |
|---|---|---|
| &40140 Sound_Configure … Sound_ControllerInfo | SoundDMA | **5.30**. Level 1/2 handler pointers must be native or bridged (above). |
| &40180 Sound_Volume … Sound_WriteControlBlock | SoundChannels | **5.30**. `Sound_InstallVoice` refuses non-native voices. |
| &401C0 Sound_QInit … Sound_QInterface | SoundScheduler | **5.30**. Non-native event code is dropped. |
| &4B440 SharedSound_InstallHandler … SharedSound_HandlerType | SharedSound | **5.30**. Handlers are AAPCS64 functions (above). No log driver (`Sound_ChannelHandler`), and no 32-bit driver tables. |
| &50000 SoundCtrl_ExamineMixer, _SetMix, _GetMix | SoundControl | **5.30** |
| &81EC0 SoundStream_Open … SoundStream_Deregister | SoundStream | **New**. See [SoundStream](21-SoundStream.md). |

## * Commands

| Command | Module | Status |
|---|---|---|
| `*Audio`, `*Speaker`, `*Stereo`, `*SoundGain`, `*Configure SoundSystem` | SoundDMA | **5.30** |
| `*Volume`, `*Voices`, `*ChannelVoice`, `*Sound`, `*Tuning`, `*Configure SoundDefault` | SoundChannels | **5.30** |
| `*Tempo`, `*QSound` | SoundScheduler | **5.30** |
| `*MixVolume` | SoundControl | **5.30** |
| `*SharedSound` | SharedSound | **New**: driver, rate, buffers filled and skipped, handlers |
| `*SoundStreams` | SoundStream | **New**: each stream's task, handler, rate, bytes queued, written, played, underruns |
| `*SoundInput [-device <name>] [-default <name>] [-level <dB>] [-mute on\|off]` | SoundStream | **New**: list or set inputs |
| `*Desktop_Volume` | SoundControl | **New**: starts !Volume (use `*Desktop`) |
| `*BCMSoundStats [-reset]`, `*BCMSoundCapture <seconds> \| Save <file>` | BCMSound | **New** diagnostics |
| `*HDMIAudioStats [-reset]`, `*HDMIAudioCapture <seconds> \| Save <file>` | HDMIAudio | **New** diagnostics |
| `*RKSoundStats [-reset]`, `*RKSoundTest`, `*RKSoundCodec` | RKSound | **New** diagnostics |

Sources: each module's `cmhg` header under `Sources/HWSupport/Sound/`.

## Programmer notes

**Playing from a native application.** Use SoundStream. It needs no
privileged code, and the stream is closed for you when the task ends.

```c
/* AArch64, X0-X3 in, X0-X3 out; X bit = 0x20000 */
long r[8] = { 0, 48000, (long)"MyApp", 4096 };
swi(0x20000 | 0x81EC0, r);          /* SoundStream_Open  -> r[0] handle */
long h = r[0];
long w[8] = { h, (long)pcm, bytes, 1 }; /* bit 0: wait for room          */
swi(0x20000 | 0x81EC2, w);          /* SoundStream_Write: L,R int16 pairs */
long c[8] = { h, 0 };               /* play what is queued, then close   */
swi(0x20000 | 0x81EC1, c);
```

- Give your **own** rate. SharedSound converts it; do not resample
  yourself.
- Use flag bit 0 (wait) for a simple blocking writer. Leave it clear
  and use `SoundStream_Info` R1/R2 for a non-blocking writer or a
  poll loop.
- For low latency, pass a small block in `SoundStream_Open` R3. The
  ring is still at least 16 KB, but you can keep it partly full and
  watch R1 (bytes queued) from `SoundStream_Info`. The device's own
  40-50 ms is the floor.

**Recording.** Call `SoundStream_OpenInput` (R0 = 0 for the default
input), then `SoundStream_Read` with R3 bit 0 to wait. You get
interleaved 16-bit stereo, left first, at the rate you asked for.
`SoundStream_Input 1` gives a peak level for a meter.

**Modules** that need sample-accurate mixing can still install a
SharedSound handler (**5.30** SWIs). Write it as an AAPCS64 function in
the module. It runs on the device's real-time thread, so it must not
block.

**Writing an output driver.** Copy HDMIAudio's shape: a HAL audio
controller device, API 3, synchronous; a worker at level 7; an
uncached ring; the interrupt only wakes the worker. A2DP and USB Audio
are the same shape.

**Writing an input driver.** Fill a `soundstream_input_t`, call
`SoundStream_Register`, and call `push` from a worker. See
`RKSound/c/module` `cap_register` and `USB/c/uaudiodrv`.

## Related

- [SoundStream SWIs](21-SoundStream.md)
- [Driver modules](11-Driver-Modules.md), [USB](12-USB.md), [Bluetooth](31-Bluetooth.md)
- RISC OS 5.30 PRM, "The sound system", for every **5.30** SWI above.
- Plans (leads only): `Doc/Plans/Audio`, `Doc/Plans/AudioInput`, `Doc/Plans/LinuxBinaries` 6.
