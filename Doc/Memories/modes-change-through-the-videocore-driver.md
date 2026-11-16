---
name: modes-change-through-the-videocore-driver
description: "05/10/2026: BCMVideo replaces FirmwareFB and mode changes work end to end, VDU to GraphicsV to firmware; 16-bit modes look wrong in QEMU and will not on a Pi"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-04T23:51:50.741Z
---

05/10/2026.  The screen mode can be changed, from `*WimpMode` and from
the Display Manager, and the driver decides what is possible.

**The chain**, which is RISC OS 5's and not an arrangement of ours:
`*WimpMode <string>` → `OS_ScreenMode 13` (mode string to selector,
ported from the 32-bit kernel's `ScreenMode_ModeStringToSpecifier`) →
`Wimp_SetMode` → `OS_ScreenMode 0` → the VDU builds a **VIDC list type
3** → **GraphicsV 19 (VetMode2)** then **2 (SetMode)** → BCMVideo →
`OS_Screen 5` → HAL → the VideoCore's property mailbox.  Enumeration
(`OS_ScreenMode 2`) and `OS_CheckModeValid` put every mode to the driver
too, so what is offered is what the display says it can show.

**BCMVideo** (Sources.Video.HWSupport.BCMVideo) replaces FirmwareFB,
which is deleted.  It does what the 32-bit BCMVideo does, through the
property mailbox rather than VCHIQ and Dispmanx, because an emulator has
no Dispmanx: the shape of the display, the framestore, and the hardware
pointer (tags &8010 and &8011, which QEMU does not implement, so the VDU
keeps drawing the pointer there).

**Two traps worth keeping.**

  - **Never narrow a GraphicsV register.**  `_kernel_swi_regs` holds
    longs here; `regs.r[i] = (int)r[i]` handed the driver the bottom half
    of a pointer and it took a data abort.  The pointer shape block
    passed to GraphicsV 5 is widened to 64-bit addresses for the same
    reason (Doc.Interface.Graphics says so now).
  - **A 16-bit mode looks wrong in QEMU and will be right on a Pi.**
    Measured: with the pixel-order tag this HAL sends, the emulator's
    framestore is BGR 565 while the Pi's firmware gives RGB 565 whatever
    the tag says (the 32-bit driver declares 16bpp DataFormatSub_RGB with
    ModeFlag_64k unconditionally, s.BCMVideo:1298).  Red and blue are
    swapped in C64K on the emulator only; the desktop runs in 32 bits,
    where the two agree.  Written up in Doc.Interface.Gaps.

Also from this: ModeFlags bit 7 is `ModeFlag_64k` at sixteen bits a
pixel and `FullPalette` at eight, and is **clear** at thirty-two; setting
it there made the mode unnameable by any pixel format.  ColourTrans
decides "the number is the pixel" by depth, not by that bit.

Related: [[the-console-lock-is-the-inner-one]] (a mode change was its
narrow case) and [[check-the-screen-not-the-code]].
