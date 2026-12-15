# Camera

**New in RiscOS-64.**

| | |
|---|---|
| Module | Camera |
| Chunk | &82600 (errors &82600 + Linux errno) |
| Hardware | USB Video Class (UVC) cameras (`c/uvc`, `c/uvcparse`), through the USB client interface; board cameras through camera engine modules (`h/camengine`), announced with Service_Hardware |
| Linux | `/dev/video0` via Camera_V4L2 (`c/v4l2`) |
| Source | `Sources/HWSupport/Camera/c/module` |

The module is SMP-safe. Its SWIs run on the caller's thread.
`Camera_Frame` may wait.

### Camera engines

A board's camera interface is a driver module of its own, a camera engine, so the
Camera module names no board's hardware. **RP1Camera** (`Sources/HWSupport/RP1Camera`,
**New**, from 13/12/2026) drives the Raspberry Pi 5's RP1 CSI-2 ports that HAL_Camera
(HAL entry 152) offers: a DesignWare CSI-2 host and D-PHY, with RP1's DMA writing packed
RAW10 frames; the sensor is started over I2C (OS_IICOp), and each frame is debayered to
half-size YUYV in the module's worker, with its own exposure and white balance. Written
without a board: what could not be checked is said in the log when relied on
(`Doc/Plans/RaspberryPi5` 5.14).

## SWI calls

| SWI | No. | Entry | Exit |
|---|---|---|---|
| Camera_Enumerate | &82600 | R0 index (0 first) | R0 camera number (from 1) or -1 at end, R1 name, R2 modes, R3 bit 0 streaming, R4 list generation (changes as cameras come and go) |
| Camera_Formats | &82601 | R0 camera, R1 mode index | R0 fourcc (0 past the last), R1 width, R2 height, R3 default frame interval (100 ns units), R4 number of intervals, R5 pointer to them (words) |
| Camera_Open | &82602 | R0 camera, R1 fourcc (0 any), R2 width, R3 height (0, 0 for the largest), R4 interval (0 default) | R0 stream (the camera's number), R1 fourcc, R2 width, R3 height, R4 interval |
| Camera_Frame | &82603 | R0 stream, R1 last sequence number seen (0 none), R2 centiseconds to wait for a newer frame | R0 frame address or 0, R1 bytes, R2 sequence number, R3 monotonic time (ns). The frame is held until the next call. |
| Camera_Close | &82604 | R0 stream | |
| Camera_Control | &82605 | R0 camera, R1 reason: 0 enumerate (R2 index; out R2 id or 0, R3 min, R4 max, R5 step, R6 default, R7 name); 1 read (R2 id; out R3 value); 2 write (R2 id, R3 value). Control ids are V4L2's. | |
| Camera_Privacy | &82606 | R0 -1 read, 0 cameras allowed, 1 every camera off | R0 previous state |
| Camera_V4L2 | &8260E | `/dev/video0` ioctls and mmap | |

Offsets 7-13 are reserved.

## * Commands and services

All commands are **New**:

| Command | Meaning |
|---|---|
| `*CameraInfo` | Cameras, modes and controls |
| `*CameraGrab <file> [<format> [<width> <height> [<camera>]]]` | Save a frame: JPEG (&C85) from MJPEG, otherwise the raw frame |
| `*CameraOff [On\|Off]` | Privacy switch (Camera_Privacy) |
| `*CameraControl <camera> <id> [<value>]` | Read or set a V4L2 control |

- Camera follows USB device arrival and departure through `Service_USB`
  (&D2).
- Configure has a Camera page (`Sources/SystemRes/DesktopBoot/Configure/c/camsetup`).

## Related

[USB](12-USB.md), [Video](22-Video.md) (VideoEncode).
