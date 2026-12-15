# Sound streams (SoundStream)

**New in RiscOS-64.**

| | |
|---|---|
| Module | SoundStream |
| SWI chunk | `&81EC0` (RiscOS-64's own, `Doc/Plans/Allocations`) |
| Errors | from `&81EC0` |
| Source | `Sources/HWSupport/Sound/SoundStream/c/module` (output), `c/input` (input), `h/resample`; driver interface `Sources/HWSupport/Sound/Common/h/soundinput` |

## Introduction

SoundStream lets code that cannot install a SharedSound handler play
and record sound. That means anything in user mode: POSIX ports, SDL,
PortAudio and the PulseAudio library. Each **output stream** is a ring
in the module's memory plus one SharedSound handler, named by the
program. SharedSound steps it to the output rate, applies its volume
and mixes it. Each **input stream** is a ring filled by an input
device's driver and converted to the stream's rate.

## Overview

- **Format.** Always interleaved 16-bit signed stereo: left then right
  in memory (the Unix order). On output, `SoundStream_Write` swaps each
  frame into SoundDMA's order (left in bits 31-16) unless R3 bit 1 says
  the data is already in that order.
- **Limits.** Sixteen output streams (`MAX_STREAMS`), sixteen input
  streams and eight input devices.
- **Ownership.** A stream belongs to the task that opened it
  (`OS_Process 5`). It is closed when that task ends
  (`Service_ProcessEnded`).
- **Handles.** Output handles are `(generation << 8) | slot`, where
  slot is 1-16. Input handles have bit 7 of the low byte set.
  `SoundStream_Close` and `SoundStream_Info` take either kind.
- **Threads.** Each output ring has one producer (the caller of
  `Write`) and one consumer (SharedSound's fill on the device's
  thread). A full ring makes a waiting `Write` sleep on `OS_Futex`
  until the fill takes data.

## SWI calls

Registers are for native AArch64 callers (X0-X7). All the SWIs are
SMP-safe (`module-is-smp-safe`) and may be called by programs and
modules from any thread. Do not call them from an interrupt handler:
`Open`, `Close`, `Write`, `OpenInput` and `Read` allocate memory or
may wait.

The module defines these errors:

| Number | Meaning |
|---|---|
| &81EC0 | Bad sound stream handle |
| &81EC1 | Too many sound streams |
| &81EC2 | SharedSound is not playing |
| &81EC3 | Not enough memory for a sound stream |
| &81EC4 | There is no sound input |
| &81EC5 | No such sound input |
| &81EC6 | The sound input has gone |
| &81EC7 | The sound input could not be started |

### SoundStream_Open (&81EC0)

Opens an output stream.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | flags: must be 0 |
| | X1 | sample rate in Hz, or 0 for the output's rate |
| | X2 | pointer to a name for the stream (up to 31 characters; "SoundStream" if 0 or empty) |
| | X3 | bytes the program writes at a time, or 0 for 2048 |
| On exit | X0 | handle |
| | X1 | rate in Hz |
| | X2 | ring size in bytes |
| | X3 | output rate in Hz |

- The ring is the smallest power of two that is at least 16384 bytes
  and at least twice X3, up to 65536.
- The stream is installed as a SharedSound handler named X2.
  `SharedSound_SampleRate` is then set to X1 × 1024.
- Errors: &81EC2 if SharedSound has no rate (nothing playing),
  &81EC1, &81EC3, or any error from `SharedSound_InstallHandler`.

### SoundStream_Close (&81EC1)

Closes an output or input stream.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | handle |
| | X1 | bit 0 set: close at once. Clear: play what is queued first. |

When bit 0 is clear, the call waits at most the ring's playing time
plus 100 ms for the queue to drain. The SharedSound handler is then
removed. If another SWI is still inside the stream, the ring is freed
by the last one out. Input handles are passed to the input side.

### SoundStream_Write (&81EC2)

Queues samples on an output stream.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | handle |
| | X1 | pointer to the data |
| | X2 | number of bytes (rounded down to whole 4-byte frames) |
| | X3 | bit 0: wait for room. Bit 1: data is already in SoundDMA's order (left in 31-16). |
| On exit | X2 | number of bytes taken |

Without bit 0 the call takes what fits and returns. With bit 0 it waits
(in 100 ms slices) until everything is taken or the stream is closing.

### SoundStream_Info (&81EC3)

Reads a stream's state.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | handle |
| On exit | X1 | bytes queued (output) or waiting to be read (input) |
| | X2 | ring size in bytes |
| | X3 | underruns (output) or overruns (input) |
| | X4 | bytes played (output) or read (input), low 32 bits |
| | X5 | rate in Hz |

On output, a buffer the handler cannot fill after the stream has
started counts as an underrun.

### SoundStream_OpenInput (&81EC4)

Opens an input (recording) stream.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | flags: bit 0 set means X4 names the device; clear means the default input |
| | X1 | rate in Hz, or 0 for the device's rate |
| | X2 | pointer to a name |
| | X3 | bytes the program reads at a time, or 0 for 2048 |
| | X4 | device number, if X0 bit 0 is set |
| On exit | X0 | handle (bit 7 set) |
| | X1 | rate in Hz |
| | X2 | ring size in bytes (at least 16384 and at least 4 × X3, up to 262144) |
| | X3 | the device's rate in Hz |
| | X4 | the device number |

The device is started when its first stream opens. Data is converted
from the device's rate by linear interpolation; mono becomes stereo.
Errors: &81EC4, &81EC5, &81EC1, &81EC3, &81EC7.

### SoundStream_Read (&81EC5)

Takes recorded samples from an input stream.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | input handle |
| | X1 | pointer to a buffer |
| | X2 | buffer size in bytes (whole frames) |
| | X3 | bit 0: wait (in 20 ms slices) until at least some data arrives |
| On exit | X2 | bytes read |

Frames are 16-bit left then right in memory. Returns &81EC6 if
nothing was read because the device has gone.

### SoundStream_Input (&81EC6)

Lists and controls the input devices. X0 is the reason code.

| X0 | Reason | In | Out |
|---|---|---|---|
| 0 | Enumerate | X1 index (0 first) | X1 device number (0 at the end), X2 pointer to name, X3 rate, X4 channels, X5 flags (bit 0 default, bit 1 has level, bit 2 muted, bit 3 running), X6 gain (dB×16), X7 max gain << 16 \| min gain (low 16 bits) |
| 1 | Level and peak | X1 device | X2 gain (dB×16), X3 mute, X4 peak since last asked |
| 2 | Set level | X1 device, X2 gain (dB×16, or `&80000000` to keep), X3 mute (negative to keep) | none |
| 3 | Read default | none | X1 default device, or 0 |
| 4 | Set default | X1 device | none |

- Gain is clamped to the device's range.
- A device without `SOUNDINPUT_HAS_LEVEL` ignores reason 2.
- Any other reason gives &1E6.

### SoundStream_Register (&81EC7)

For driver modules only. Registers a sound input device.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | pointer to a `soundstream_input_t` (`Common/h/soundinput`). It must stay valid until deregistered. |
| On exit | X0 | device number |
| | X1 | pointer to the `push` function: `void push(uint32_t device, const int16_t *frames, uint32_t count)` |

- `push` copies the data at once and never waits. Call it from a
  thread, not from an interrupt.
- `start`, `stop`, `set_level` and `get_level` are called from SWIs,
  on the caller's thread.
- The structure's version must be `SOUNDINPUT_VERSION` (1).

### SoundStream_Deregister (&81EC8)

For driver modules only.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | device number |

If the device was running, `stop` is called first. Its streams then
read &81EC6 once they are empty.

### SoundStream_SystemSound (&81EC9)

**New.** Plays one of the desktop's system sounds (`c/syssound`; `Doc/Plans/Accent` 6).

| | Register | Meaning |
|---|---|---|
| On entry | R0 | the sound, 0 to 6 (Login, Notify, Error, BinEmpty, Screenshot, DeviceIn, DeviceOut), or pointer to its name |
| On entry | R1 | bit 0 play even when system sounds are switched off; bits 8 to 15 the volume (0: `SystemSounds$Volume`) |

Without bit 0, nothing is played while system sounds are off, and DeviceIn and DeviceOut
are not played while the machine starts.

## * Commands

### *SoundStreams

Shows each stream: its task, SharedSound handler, rate, bytes queued,
written and played, and underruns.

### *SystemSound

`*SystemSound [<name>|-list]` plays a system sound at `SystemSounds$Volume`, even when
they are switched off; with no name, or `-list`, lists them. **New.**

### *SoundInput

```
*SoundInput [-device <name>] [-default <name>] [-level <dB>] [-mute on|off]
```

With no options, lists the inputs and the streams recording from
them. With options, changes them:

- `-device <name>` selects which input the following options change.
- `-default <name>` makes an input the one programs record from.
- `-level <dB>` sets the selected input's level.
- `-mute on|off` mutes or unmutes it.

Configure's Microphone page writes these lines to
`Choices:Boot.PreDesk.MicSetup`.

## Related

[Sound](20-Sound.md). SharedSound's **5.30** SWIs: see the RISC OS 5.30 PRM.
