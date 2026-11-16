---
name: wimp-metrics-come-from-the-tool-sprites
description: "03/10/2026: the Wimp's damage region, furniture sizes and pointer are now measured from the original, not chosen; where each came from"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-03T08:50:41.109Z
---

03/10/2026: the three guesses Andy found by testing are replaced, each
reimplemented in C from the 32-bit source. Nothing in the Wimp's layout is
a number somebody picked any more.

1. **Damage is a list of rectangles.** `Sources/Desktop/Wimp/c/region`, from
   `RiscOS/Sources/Desktop/Wimp/s/Wimp01` (`addtolist`, `addsub`, `subrect`,
   `addrect`, `loserects`, `assign`; `maxrects` is 512 in both). The
   compositor in `c/redraw` goes front to back keeping what is still
   uncovered, so no pixel is written twice, which is what `subwindowrect`
   does there. Before this it repainted the whole screen on every change,
   and that was the flicker.

2. **Furniture sizes are measured from the tool sprites.**
   `Sources/Desktop/Wimp/c/tools`, from `s/Wimp10` (`spritetable`,
   `default_params`, `maketoollist`). The fallback when a tool has no sprite
   is 40 OS units, from `s/Wimp01:5211` ("always 40 OS units!"), which is why
   the old constants looked nearly right. Sprite names take the suffix
   `'0' + (1 << eig)` for each axis, with any `1` becoming `2`.
   The icon bar's height is the `iconbar` window in the Wimp's own
   `Resources/UK/Templates,fec` (now shipped, as `s/Iconbar createsystemp`
   reads it): **132** OS units, not the 120 that was invented.

3. **The pointer is RISC OS's `ptr_default`.** `Video/Render/VDU/c/pointer`
   keeps four 2bpp shapes (OS_Word 21,0) and three colours (VDU 19,n,25,r,g,b);
   `c/sprite` answers OS_SpriteOp 36 following SprExtend's
   `Go_SetPointerShape`; the Wimp hands it over in `c/paint`. The colours are
   the four beyond the sixteen in `Desktop/Wimp/s/!Palette`: cyan, dark blue,
   red. On screen that is 56 cyan and 78 dark blue pixels, which is the
   sprite exactly.

**Why:** these are the facts that are easiest to re-guess wrong, and each
one has a single file in the original that settles it.

**How to apply:** `Doc/Interface/Desktop`, "Three things that were guessed at
and are now measured", has the long form. See
[[reimplement-from-the-original-no-guesswork]], [[desktop-is-running]] and
[[check-the-screen-not-the-code]].
