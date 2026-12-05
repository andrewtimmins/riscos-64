# 4. Surfaces

## Introduction

A **surface** is a window whose work area shows a buffer of pixels that its
owner supplies, read by the compositor where it is. It is what the
WaylandServer builds Wayland windows from, and any native program may use
it (`*WimpDemo Surface`). RISC OS 5.30 has nothing like it: everything here
is **new** and provisional in the allocations register
(`Doc/Plans/Allocations`, Wimp_Extend 65 and Wimp_Poll 64).

Source: `Sources/Desktop/Wimp/c/surface`, `h/surface`. The design note
`Doc/Interface/Desktop` ("Windows whose contents a program supplies") is the
lead for this chapter; where it differs from the code, the code is given.

## Overview

```mermaid
sequenceDiagram
  participant P as Program (window owner)
  participant W as Wimp
  participant C as Compositor / vblank
  P->>W: Wimp_Extend 65,1 CreateBuffer (or 2 ImportBuffer)
  P->>P: draw pixels into the buffer
  P->>W: 65,4 Attach (window, buffer)
  P->>W: 65,5 Damage (rectangles)
  P->>W: 65,6 Commit (flags)
  W->>C: damage put on the screen
  C-->>P: Wimp_Poll 64: FrameDone / Presented
  C-->>P: Wimp_Poll 64: BufferRelease (old buffer free to reuse)
```

- Buffer pixel (0,0) is the work area's top left, one buffer pixel to one
  screen pixel unless a viewport scales it. Scroll offsets are ignored.
- Make the window `WF_AUTOREDRAW`: the Wimp paints any part of the work area
  the buffer does not cover in the work area's background colour.
- All calls run under the Wimp's lock on the caller's thread and are
  SMP-safe. Every call except Info needs a calling task; window arguments
  must be the caller's own windows and buffer arguments the caller's own
  buffers.
- **Formats:** 0 XRGB8888, 1 ARGB8888 (premultiplied; opaque unless
  `*WimpSurfaces Translucent On`). Each pixel a little-endian word
  &AARRGGBB. Info's R1 is a bit mask of the formats (3: formats 0 and 1).
- A buffer imported from a file (a memfd, a shm object) is **copied** into
  the Wimp's own shadow at Commit and released at once, as Weston and
  wlroots do with shm buffers (`c/surface`, header).

## SWI calls

### Wimp_Extend 65: surfaces

R0 = 65; R1 the reason.

| R1 | Name | On entry | On exit |
|---|---|---|---|
| 0 | Info | | R0 interface version (3: viewports, presentation, ImportBO, ImportYUV); R1 formats as a bit mask (3: formats 0 and 1); R2 most pixels a side (8192); R3 switches: bit 0 viewports, bit 1 translucent ARGB8888, bit 2 surface planes, bit 3 magnifier lens on, bit 4 YUV; R4 open-zoom time in ms (0 none) |
| 1 | CreateBuffer | R2 width, R3 height (1 to 8192), R4 format | R0 buffer handle; R1 address of pixel (0,0) in the Wimp's window buffer area (shared space, writable at EL0); R2 stride (width × 4). Zeroed |
| 2 | ImportBuffer | R2 a file descriptor of the caller's (memfd, shm object, any cached file) open for reading; R3 offset of pixel (0,0); R4 width; R5 height; R6 stride (at least width × 4, multiple of 4); R7 format | R0 buffer handle. The pages are mapped for the Wimp (OS_VM 8) and held; the descriptor may be closed afterwards |
| 3 | DestroyBuffer | R2 handle | The handle is gone at once; the memory goes when nothing reads it. No BufferRelease follows |
| 4 | Attach | R2 window; R3 buffer handle, or 0 for none | Pending until Commit. The first Attach makes the window a surface |
| 5 | Damage | R2 window; R3 count; R4 block of x0, y0, x1, y1 (buffer pixels from the top left, x1 and y1 exclusive). R3 = 0 or R4 = 0: the whole buffer | Pending until Commit; at most 16 rectangles kept, extra ones merged into the last |
| 6 | Commit | R2 window; R3 flags: bit 0 post FrameDone, bit 1 post Presented or Discarded | R0 the commit's serial (1 up, per window) |
| 7 | Detach | R2 window | An ordinary window again; buffers released |
| 8 | SetTaskUser | R2 uid, or -1 for none | Only a caller whose effective uid is 0. Sets the uid the Task Manager shows for the calling task (Wimp_ReadSysInfo 20, R8) |
| 9 | SetViewport | R2 window; R3 to R6 source x, y, width, height in buffer pixels, 24.8 fixed point (R5 ≤ 0: whole buffer); R7, R8 destination width and height in screen pixels (≤ 0: the source's size) | Pending until Commit. Pointer coordinates are then in destination pixels; damage stays in buffer pixels |
| 10 | ImportBO | R2 a GPU buffer object's global name; R3 offset; R4 width; R5 height; R6 stride; R7 format | R0 buffer handle. The Wimp holds its own reference (V3D_OpenBO, or Panfrost_OpenBO on a Pinebook Pro) until the buffer goes |
| 11 | SetOpaque | R2 window; R3 to R6 a box (x0, y0, x1, y1) | Pending until Commit: the part of an ARGB8888 buffer that is opaque |
| 12 | SetInputMargin | R2 window; R3 to R6 margins on each side in pixels (clamped 0 to 32) | Immediate |
| 13 | ImportYUV | R2 a decoded frame's global name (VideoDecode_V4L2 4); R3 width, R4 height (even); R5 DRM fourcc (NV12 or YUV420); R6 block: luma offset and pitch, first chroma offset and pitch, second (YUV420), then colour flags (bit 0 BT.709, bit 1 BT.601, bit 2 full range) | R0 buffer handle. Only while `*WimpSurfaces YUV On`. Converted on the CPU at each commit, or shown as a scaled plane with `YUVPlane On` |

Errors: &1C4 "Wimp: no such surface buffer" (bad handle or unknown reason),
&1C4 "Wimp: a surface buffer's size, stride or format is not one the Wimp
shows", &1C4 "Wimp: no room for a surface buffer", &288 "Illegal window
handle", &29B "Access to window denied" (not the caller's window), &298
"Illegal task handle" (no calling task, or SetTaskUser by non-root).

Source: `Sources/Desktop/Wimp/c/surface`, `wimp_surface_swi`,
`create_buffer`, `import_buffer`, `import_bo`, `import_yuv`.

*Note:* `Doc/Interface/Desktop` gives Info's R0 as 2 and omits reasons 11
and 12; the code returns 3 and implements both.

## Wimp_Poll reason 64: Surface_Event

Never masked; only a task with a surface or a buffer is sent one. The block
(`c/surface`, `post`; constants `SURFACE_*` in `h/surface`):

| Offset | Contents |
|---|---|
| +0 | window handle (0 for BufferRelease of a buffer on no window) |
| +4 | event |
| +8 onwards | as below |

| Event | Name | Data |
|---|---|---|
| 1 | FrameDone | +8 commit serial, +12 monotonic time (ms), +16 primary display's vblank count. At most one queued per window, brought up to date |
| 2 | BufferRelease | +8 buffer handle: no longer read; may be written again |
| 3 | PointerEnter | +8 x, +12 y (buffer pixels, 24.8, from the top left), +16 time |
| 4 | PointerLeave | +16 time |
| 5 | PointerMotion | +8 x, +12 y, +16 time; coalesced |
| 6 | PointerButton | +8 button as Linux input codes (&110 Select, &112 Menu, &111 Adjust), +12 1 pressed / 0 released, +16 time, +20 x, +24 y. A press grabs the pointer until all buttons are up. No Mouse_Click, drags or menus are made for presses on the buffer |
| 7 | Key | +8 internal key number (KeyV's), +12 1 down / 0 up, +16 time. Sent while the window has the caret; Key_Pressed is sent as well |
| 8 | Axis | +8 across (right positive), +12 up (away positive), in wheel notches, +16 time |
| 9 | Presented | +8 serial, +12 vblank count, +16 and +20 time shown (monotonic ns, low and high), +24 refresh period (ns), +28 flags (1 vsync, 2 hardware clock, 4 hardware completion) |
| 10 | Discarded | +8 serial: replaced before shown, or made while not on screen |

## Surface windows as menus

Wimp_CreateMenu with a surface window's handle opens it as the menu's
dialogue box. Wimp_CreateSubMenu with another surface window while the
dialogue is a surface window opens the new one above it and keeps both, up
to eight deep. A click outside the tree takes the whole chain away with one
Message_MenusDeleted (`Doc/Interface/Desktop`; `c/menu`).

## * Commands

`*WimpSurfaces [Viewports On|Off] [Translucent On|Off] [Check On|Off] [YUV On|Off] [YUVPlane On|Off]`
and `*WimpPlanes Surfaces On|Off` (`cmhg/WimpHdr`). Defaults: Viewports on,
the rest off.

## Application notes

- Reuse a buffer only after its BufferRelease. A buffer attached but not
  yet committed is replaced by the next Attach.
- Use Commit's bit 1 and the Presented event for frame pacing; FrameDone
  means the composite containing the commit has finished (it is shown at
  the next vblank).
- Translated (26/32-bit) programs can call these reasons, but the design
  targets native code: buffer addresses from CreateBuffer are in the shared
  space and may be above 4 GB.

## Related

- [Chapter 1: the Window Manager](01-Wimp.md)
- `Doc/Plans/Wayland`, `Doc/Plans/VideoDisplay` (design)
