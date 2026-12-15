---
name: test-against-the-originals-files
description: "Test against files 32-bit RISC OS wrote, not files this tree wrote: six real bugs hid until the original's Templates and Messages were loaded"
metadata:
  node_type: memory
  type: feedback
---

02/10/2026, Andy: "so why not grab proper template files from the 32bit
sources and use those?" and "so when i said port it; you didnt listen did
you?". Both were right, and both changed the outcome.

I had written my own Wimp template file to test `Wimp_LoadTemplate`. It
passed. Loading `RiscOS/Sources/Desktop/Switcher/Resources/UK/Templates,fec`
instead found eight bugs in an afternoon, none of which our own files could
have found:

- an icon's declared length is the buffer's room, not what is in the file
  (the last icon of `taskmenu` runs past the end of its entry);
- a new-format window (bit 31) keeps its furniture in bits 24-30, not 0-3,
  so every real template drew with no title bar or scroll bars;
- redraws were clipped to the window outline, so tasks drew over their own
  furniture;
- the scroll slider was scaled across the whole well including the arrows;
- dynamic area names lived in the EL1-only system heap, so any task reading
  one aborted (RISC OS keeps them in the RMA for exactly this reason);
- a menu item is exactly 24 bytes, and the Pinboard's were 28, so the Wimp
  read every item after the first from the wrong offset and followed a
  pointer that was not one;
- `tool_clip_back`, the rectangle the tool sprites' tiling restores the
  graphics clip to, was only ever set by a window's redraw, so anything
  else borrowing the tool sprites had its later drawing silently clipped to
  whatever window was painted last;
- every vertical text centring used a character cell height and ignored that
  `wimp_text` puts the Font Manager's baseline six units above the y it is
  given, so titles, menu items and icon labels all sat high.

**Why:** our reader agreeing with our writer proves only that they agree
with each other. `Images/BCM2837/test/checkcard` already says this about
discs; it applies to every format we claim to read.

**How to apply:** when implementing a RISC OS format, find a real file in
the 32-bit RISC OS source tree (`RiscOS`, beside this one) and load that. There are 157
`Templates,fec` files there. And when Andy says "port", port the original's
behaviour, not its appearance. See [[check-the-screen-not-the-code]] and
[[port-the-mechanism-not-the-name]].
