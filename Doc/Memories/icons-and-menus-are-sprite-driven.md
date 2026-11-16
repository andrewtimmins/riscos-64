---
name: icons-and-menus-are-sprite-driven
description: "03/10/2026: where RISC OS's icon borders, menu rows, tick/arrow sprites, menu width, shallow-sprite palette and text placement actually come from in the 32-bit source"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-03T10:47:22.549Z
---

03/10/2026, Andy: "the shapes of the icons etc are still not correct ...
everything is sprite driven so you need to read the existing code to see what
sprites are used." The facts, each with the file that settles it. Read these
before touching the Wimp's appearance again.

- **Icon borders come from the validation string**, `R<n>[,<highlight>]`, not
  from the button type. Eight of them: 0 plain, 1 slab out, 2 slab in,
  3 ridge, 4 channel, 5 action, 6 default action, 7 **writable field**.
  `s/Wimp10` getborder, adjustforborder, plot_slab, render_bbox; colours and
  their defaults in `s/Wimp04` mungetruecolours. Sizes eaten:
  `0,4,4,8,8,4,12,8` OS units. Ours is `Sources/Desktop/Wimp/c/border`.
- **The menu file is `s/Wimp05`** and it needs `grep -a` (the file has
  high-bit bytes). `int_create_menu` is in there; a menu is a real window and
  every row is **three icons**: tick 24 OS units, item, arrow 24.
- **The tick and arrow are sprites named by control characters**: `&80` tick,
  `&89` right arrow, `&88` left. They are in RISC OS's `Sprites` file under
  exactly those names (a name dump that splits on NUL shows them as blank).
- **Menu width is measured**: title and items in the desktop font, plus 18 OS
  units; the block's own width only wins for a menu with a writable item
  (`fixupmenuwidth`). Item height minimum 44 OS units.
- **A sprite under 8bpp with no palette is drawn through the Wimp palette**,
  via map1bpp `0,7` / map2bpp `0,2,5,7` / map4bpp identity
  (`s/Wimp04` cachespritepixtable). Not the BBC colours, which is what the
  kernel's own default 4bpp palette is.
- **Text placement**: margin 3 pixels each end; baseline =
  `(y0 + y1 - fy1 - fy0) / 2` using the font's bounding box from
  Font_ReadInfo, which returns **OS units** (`s/Wimp04` findtextorigin).
- **The desktop font** is `Wimp$Font` / `Wimp$FontSize` (192 = 12pt default) /
  `Wimp$FontWidth`, found at the screen's own resolution (0, 0). RISC OS ships
  with none set; Configure writes them into Choices. Our Desktop module sets
  them when nothing else has.
- **A submenu may be a window handle**, not a menu block: "menus are on word
  boundaries, windows aren't". Reading one as a menu block aborts mid-paint.

**Why:** every one of these was guessed wrong first time, and each has exactly
one place in the original that settles it.

**How to apply:** `Doc/Interface/Desktop`, "What an icon is made of", has the
long form. See [[reimplement-from-the-original-no-guesswork]],
[[wimp-metrics-come-from-the-tool-sprites]] and
[[test-against-the-originals-files]].
