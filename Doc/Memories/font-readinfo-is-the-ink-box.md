---
name: font-readinfo-is-the-ink-box
description: "Font_ReadInfo must return the box the glyphs occupy, not the Outlines header's design bbox; everything the Wimp centres vertically depends on it"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-03T12:23:59.936Z
---

03/10/2026. Every vertically centred thing in the desktop is placed by
`baseline = (y0 + y1 - fy1 - fy0) / 2` using Font_ReadInfo's box
(`s/Wimp04` findtextorigin, V case). So Font_ReadInfo decides whether the
desktop's text looks right.

**It is not the Outlines file's header bounding box.** 32-bit RISC OS answers
from the header of the *rendered* characters — "Font_ReadInfo returns
whichever box happens to be defined" (`Video/Render/Fonts/FontManager`
`s/Fonts01`, `hdr1_boxy0` and `SWIFont_ReadInfo`) — and `scalepixtoOS` shifts
it from pixels to OS units.

For Homerton Medium at 12pt the difference is large and visible:

| | design y0 | design y1 | OS units at 12pt |
|---|---|---|---|
| Outlines header bbox | −155 | 627 | −9.3 .. 37.6 |
| what the characters occupy | −110 | 374 | −6.6 .. 22.4 |

Using the header box put every title bar and every label **6 OS units (3 px)
too low**, which is exactly what Andy reported. Ours now measures the box
once when the font opens, from the bounding box each character carries in
front of its outline, skipping characters built out of other characters
(`Video/Render/Fonts/FontManager/c/outlines`, `font_outlines_ink`).

Useful numbers for this font at 12pt: em = 30 OS units, cap height ≈ 21.6,
descender ≈ 6.6.

**Why:** it looks like a Font Manager detail and it is actually the single
number that decides whether the desktop looks like RISC OS.

**How to apply:** if text sits wrong vertically, check what Font_ReadInfo
returns before touching the Wimp. See
[[icons-and-menus-are-sprite-driven]] and
[[reimplement-from-the-original-no-guesswork]].
