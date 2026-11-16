---
name: tool-sprites-restore-the-clip
description: "Anything that borrows the Wimp's tool sprites must say what the graphics clip goes back to, or everything drawn after the title bar ignores the compositor's rectangle"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-04T18:42:50.970Z
---

04/10/2026, found while making menus and dialogue boxes draw in the right
order.

`tool_tile_across` and `tool_tile_up` (Desktop.Wimp c.paint) set a clip of
their own around each tiled run and then put it back to
`tool_clip_back`, which `wimp_tool_clip_restores_to()` sets.  A window
sets that to its own outline before painting its furniture.  `c.menu`
set it to **the whole screen**, because a menu is drawn straight onto the
screen with no outline of its own.

The effect: the menu's background rectangle was clipped correctly, and
then the title bar ran, and from that moment every item, every piece of
text and every level after it was drawn unclipped.  That is why a
dialogue box opened from a menu item had the menu's text printed across
it however the compositor's rectangles were arranged.

**How to apply.**  Two things, and the second is the one that cannot be
got wrong again:

  - `wimp_menu_paint()` takes the rectangle being painted and restores
    the clip to that;
  - `c.redraw` wraps the menu pass in `wimp_clip_limit(piece)`, which is
    the limit every `wimp_clip()` is intersected with, the same way the
    window furniture is drawn.  Anything else that borrows the tool
    sprites outside a window wants the same pair.

Related: [[check-the-screen-not-the-code]], [[measure-dont-describe]].
