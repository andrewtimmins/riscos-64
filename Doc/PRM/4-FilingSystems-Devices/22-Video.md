# Video: GraphicsV drivers, displays, DisplayLink, GPU, VideoDecode and VideoEncode

This chapter covers the **driver** side of video. Drawing, the VDU
module, the Wimp and the compositor belong to the graphics and desktop
volumes.

## Display drivers on GraphicsV

**GraphicsV reasons 0-28 are 5.30's** (`hdr.GraphicsV`). Drivers claim
GraphicsV and register with `OS_ScreenMode 64`, as in 5.30. The VDU
driver (`Sources/Video/Render/VDU`) is a module, not part of the
kernel.

| Module | Hardware | Notes | Source |
|---|---|---|---|
| BCMVideo | Pi: VideoCore via the firmware property mailbox, with HDMI and HVS driven by the HAL | 5.30 module name. Uses the property mailbox, not VCHIQ/Dispmanx. Overlays (`c/gvoverlay`). `*NightLight` (`c/nightlight`). | `Sources/Video/HWSupport/BCMVideo/` |
| RKVideo | RK3399 VOP | Same command table as BCMVideo (`*NightLight`) | `Sources/Video/HWSupport/RKVideo/` |
| RKDisplayPort | RK3399 eDP/DP | `*DPInfo` | `Sources/Video/HWSupport/RKDisplayPort/` |
| DisplayLink | USB 2 DisplayLink adapters | see below | `Sources/Video/HWSupport/DisplayLink/` |
| HDMI1Display | Pi 5: the second HDMI port as a further display, driven by the HAL (HAL_VideoHVS 32 to 38) | Its own framestore; a NeedsDamage head the Wimp composes onto (GraphicsV 33); pointer in the HAL's plane. Needs `max_framebuffers=2` and `hdmi_force_hotplug:1=1` in config.txt. `*HDMI1Info` | `Sources/Video/HWSupport/HDMI1Display/` |
| VNCDisplay | A head seen only through VNC (test driver for heads with no scan-out) | in VNCServer | `Sources/Networking/VNCServer/c/display` |

Modes change through the driver (GraphicsV), never by asking the
firmware directly. `*WimpMode` and the Display Manager both go through
GraphicsV.

### Multiple displays (New, numbers provisional)

The primary display keeps 5.30's behaviour exactly: `OS_ScreenMode`
11 and 64-68, `Service_DisplayChanged`, and `Service_DisplayStatus`
0/1/128/129. The additions are registered in `Doc/Plans/Allocations`
section 6.

| Item | State in code |
|---|---|
| GraphicsV 8 (DisplayFeatures) R0 bit 7 `NeedsDamage` | **Implemented** (`GV_FEATURE_NEEDS_DAMAGE`, `Sources/Video/Render/VDU/h/vdu`) |
| GraphicsV 33 Damage: R0 flags (bit 0 copy now), R1 rectangles (inclusive x0, y0, x1, y1 from the head's top left), R2 count, R3 composed pixels, R5 pitch; out R0 sequence number | **Implemented** by DisplayLink and VNCDisplay, issued by VDU and the Wimp |
| GraphicsV 35 HeadFeatures: R0 head; out R0 flags (connected, removable, scan-out), R1 heads that cannot be live with it, R2 name, R3 the head's mode as a VIDC list type 3 | **Implemented** |
| GraphicsV 29-32 (Flip, Wait, BufferAlloc, BufferFree), 34, 36-38 | Reserved in the register. Not found implemented. |
| GraphicsV 39 | No definition found in the sources |
| OS_ScreenMode 69 EnumerateDisplays: R1 previous display (-1 to start); out R1 display (-1 at end), R2 flags (bit 0 primary, bit 1 scans out, bit 2 hardware pointer, bit 3 head flag 2), R3 driver, R4 head | **Implemented** (`Sources/Video/Render/VDU/c/driver`, `vdu_display_reason`) |
| OS_ScreenMode 70 ReadDisplayInfo, 71 SelectDisplayMode (display 0 is exactly OS_ScreenMode 0), 72 SetDisplayPlacement, 73 PresentDisplay | **Implemented** in the same function. Register detail is in `Doc/Plans/Displays` section 9 and is not reproduced here. |
| Service_DisplayStatus 2 HeadConnected, 3 HeadDisconnected (R2 driver, R3 head, R4 display) | as the register |

### DisplayLink

Source: `Sources/Video/HWSupport/DisplayLink/ReadMe`, `c/module`,
`c/dlproto`, `c/dldecode`.

- Drives the **USB 2.0 generation only**: DL-120, DL-160 and the
  DL-1x5 family (vendor &17E9, interface class &FF/0/0, which is Linux
  udl's rule).
- Uses the USB client interface (`Service_USB` &80). One adapter at a
  time.
- The head has no scan-out, so it uses `NeedsDamage` and GraphicsV 33.
- The ReadMe states the module has **not yet run on a real adapter**.
  The encoder is checked against the protocol documentation, captured
  register bytes and a decoder model (`*DisplayLinkTest` at every
  start).
- **DL3 generation docks** (USB 3 and USB-C, for example 17E9:6000)
  are recognised and named in one log line, then left alone: no
  display. The open-source DL3 driver Vino is GPL-2.0, and the ReadMe
  says it cannot be brought into this Apache-2.0 tree as it stands.
  Project plans say otherwise (port Vino). The code is the authority
  here.

`*DisplayLinkInfo` and `*DisplayLinkTest` (**New**).

## GPU drivers (New)

The 3D GPUs are DRM render nodes for Mesa. Each driver registers
`/dev/dri/renderD128` with `OS_Descriptor 31` (DeviceName). Linux
programs' ioctls arrive through the DRM SWI at offset +&E.

| Module | GPU | Chunk | SWIs |
|---|---|---|---|
| V3D | Pi VideoCore IV V3D, Pi 5 V3D 7.1 | &81C80 | GetParam, CreateBO, MapBO, FreeBO, CreateShaderBO, SubmitCL, WaitSeqno, WaitBO, GetHangState, SelfTest (0-9), ExportBO, OpenBO, CloseBO (10-12), Engine (13), DRM (14), Usage (15, V3D 7.1 only) |
| Panfrost | RK3399 Mali-T860 | &82080 | GetParam (0), SelfTest (9), ExportBO, OpenBO, CloseBO (10-12), Usage (13), DRM (14), Engine (15); others reserved |
| RGA | RK3399 2D engine | &82040 | Engine (0) |
| VideoCore | Pi | &81C40 | Usage (0) |

- The buffer SWIs sit at the same offsets in V3D and Panfrost, so CLib,
  the WaylandServer and the Wimp can use either driver by its chunk.
- `*_Engine` gives a 2D engine with a common block, used by the Wimp's
  effects.
- Errors are each chunk plus Linux's errno.

### The Usage block (New)

VideoCore_Usage (&81C40), Panfrost_Usage (&8208D) and V3D_Usage
(&81C8F) fill in one block for the task manager's Usage window
(`Sources/Desktop/Switcher/c/usage`). R0 = 0, R1 = the block, R2 = its
size; on exit R0 = the bytes written (56 for the whole block). R0 = 1
(start counting) and R0 = 2 (stop; each 1 matched by a 2) are needed
only by VideoCore_Usage, which powers the VideoCore IV's 3D block and
sets its performance counters going; Panfrost_Usage and V3D_Usage accept
them and do nothing, as their time is always counted.

| Offset | Contents |
|---|---|
| +0 | Flags. Bit 0: +8 and +16 are counted. Bit 1: the HVS shows a list (+24, +28). Bit 2: the firmware gave its memory split (+36, +40). Bit 3: the GPU's memory pool is given (+40, +48, +52). Bit 4: +8 and +16 are the time a job was and was not running, ns, not QPU cycles (V3D_Usage) |
| +4 | QPUs (VideoCore IV IDENT1, V3D 7.1 CORE0_IDENT1: slices x QPUs per slice) or, from Panfrost_Usage, shader cores |
| +8 | Idle: QPU cycles idle (VideoCore_Usage), or ns with no job running (Panfrost_Usage, V3D_Usage), 64 bits |
| +16 | Busy: QPU cycles executing or stalled, or ns with a job running, 64 bits |
| +24 | Planes in the HVS's display list |
| +28 | Words of that list |
| +32 | Words of display list memory |
| +36 | VideoCore memory base (VideoCore_Usage) |
| +40 | VideoCore memory size, or the GPU pool's size (bit 3) |
| +44 | The framestore, bytes (VideoCore_Usage) |
| +48 | VideoCore memory allocated by driver modules, or the pool's bytes allocated (bit 3) |
| +52 | In how many allocations, or buffer objects (bit 3) |

What each module gives:

- **VideoCore_Usage** (Pi 3 and Pi 5): the HVS and memory lines; the 3D
  block's cycles on the Pi 3 only (the VideoCore IV's performance
  counters). On the Pi 5 bit 0 is clear.
- **Panfrost_Usage** (Pinebook Pro): bits 0 and 3, the time the Mali had
  a job running, shader cores and its pool; +24 to +36 are 0.
- **V3D_Usage** (Pi 5 only; on the Pi 3 it is an unknown SWI): bits 0, 3
  and 4: the time the V3D 7.1 had a job running (from a job's start at
  the head of the driver's one queue to its end, the 2D engine's jobs and
  Mesa's alike), since the block first started, a running job counted up
  to now; the QPUs; the pool. +24 to +36 and +44 are 0: the scaler and
  the VideoCore's memory are VideoCore_Usage's.

The Usage window reads VideoCore_Usage, or Panfrost_Usage where that is
the one there; if the block it gets has bit 0 clear, it reads V3D_Usage
and shows its share and pool beside the first block's scaler and memory
lines. A line nobody measures is left out.

Register detail is in each module's source (`Sources/Video/HWSupport/V3D/`,
`Panfrost/`, `RGA/`, `VideoCore/`). This chapter only lists the SWIs.

## VideoDecode (New)

| | |
|---|---|
| Chunk | &82200. SWIs Engines, Open, Feed, Frame, Release, Close, Picture, Register (0-7) are **reserved, not implemented**: the handler returns an error for any offset other than 14. |
| Implemented | **VideoDecode_V4L2 (&8220E)**: `/dev/video10`, a V4L2 memory-to-memory stateful decoder for Linux programs (FFmpeg `*_v4l2m2m`, GStreamer, mpv) |
| Engines | RK3399: the Hantro VPU and RKVDEC (`c/hantro`, `c/rkvdec`, `c/rkengine`). Pi: VideoCore (`c/vcengine`). Bitstream parsers exist for H.264, HEVC, MPEG-2, VP8 and VP9 (`c/h264`, `c/hevc`, `c/mpeg2`, `c/vp8`, `c/vp9`). Which codec runs on which engine was not traced for this chapter. The V4L2 header comment names H.264 as the OUTPUT format. |
| Source | `Sources/Video/HWSupport/VideoDecode/` (`c/module`, `c/v4l2`, `c/frames`) |

VideoDecode_V4L2 reasons (`c/v4l2`, around line 2095):

| R0 | Reason | Entry | Exit |
|---|---|---|---|
| 0 | ioctl | R1 handle, R2 request, R3 block | |
| 1 | map | R1 handle, R2 mmap offset, R3 length | R0 address |
| 3 | is a buffer | R1 address, R2 bytes (for munmap) | |
| 4 | FrameInfo | R1 a frame descriptor from `VIDIOC_EXPBUF` | R0 global name, R1 size |
| 5 | OpenFrame | R1 1, R2 name | R0 reference, R1 address any task can read, R2 physical address, R3 size |
| 6 | CloseFrame | R1 1, R2 reference | |

The SWI returns 0 or -errno. Errors are `&82200` + errno.

How the device behaves:

- OUTPUT buffers take H.264 Annex B access units. CAPTURE buffers give
  NV12.
- Buffers are MMAP only, from `PCI_RAMAlloc`.
- Decoding happens in the caller's QBUF, straight into a free CAPTURE
  buffer (zero copy).
- Frames come back in display order.
- `V4L2_DEC_CMD_STOP` drains the queue.

`*VDecInfo` and `*VDecTest` (**New**).

## VideoEncode (New)

Chunk &82640 (`Sources/Video/HWSupport/VideoEncode/c/module`). Engine:
the Pi's VideoCore through MMAL (`c/vcenc`). There is no RK3399 engine
yet (`c/noenc`). The engine handles one session at a time; a session
whose program sends no frame for 10 s is taken over by the next open.
Errors are `&82640` + errno.

| SWI | No. | Entry | Exit |
|---|---|---|---|
| VideoEncode_Engines | &82640 | | R0 bit 0 H.264; R1, R2 largest picture |
| VideoEncode_Open | &82641 | R0 width, R1 height, R2 input fourcc (YU12, NV12, XB24, XR24), R3 bits per second, R4 frames per second × 1000, R5 key frame interval | R0 session, R1 line length, R2 lines of the engine's buffer |
| VideoEncode_Frame | &82642 | R0 session, R1 frame, R2 line length, R3 time (µs), R4 bit 0 force key frame, R5 output buffer, R6 size | R1 bytes (Annex B, SPS/PPS before each key frame), R2 bit 0 key frame, R3 engine time (µs) |
| VideoEncode_Close | &82643 | R0 session | |
| VideoEncode_V4L2 | &8264E | `/dev/video11` | |

`*VEncInfo` describes the encoder: its block, what it can encode, its sessions and what it
has encoded. `*VEncTest <frames> <file> [<width> <height> [<kbit/s>]]` encodes a moving
test pattern to an H.264 Annex B file and gives the time per frame and CPU load (1280 by
720 at 4000 kbit/s unless given). Both **New**.

## Related

[Camera](23-Camera.md), [USB](12-USB.md), [Sound](20-Sound.md) (video
and audio sync).
