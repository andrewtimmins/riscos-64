---
name: how-far-the-desktop-is-from-the-original
description: "Measured 02/10/2026: the desktop is roughly 15-25% of RISC OS's as a shell and 0% as somewhere RISC OS software runs; templates, data transfer and the translator are what stand in the way"
metadata:
  type: project
---

02/10/2026, measured rather than guessed, because Andy asked how far off we
are.

By volume (original ARM against ours in C, which is maybe three times
denser, so divide the gap by three and it is still four to five times):

    Window Manager  62,734 lines  against  5,980
    Filer           19,347        against    779
    Pinboard        11,065        against    652
    Switcher         7,154        against    818

By interface: 44 of the Wimp's 62 SWIs answer and 18 refuse by name, but
several of the 44 are partial.  We name 20 of 71 message actions and
implement almost none of the application-level ones.  Two of about sixteen
icon button types.  Icon validation strings are ignored entirely.  RISC OS
5's Pi ROM has 187 modules; we have 21.

What actually blocks an application, in the order worth doing:

  1. Templates (Wimp_OpenTemplate, Wimp_LoadTemplate).  Nearly every RISC OS
     program builds its windows from a Templates file, so none can make its
     interface at all.
  2. Icon validation strings and the rest of the button types.
  3. Data transfer: Message_DataSave, DataLoad, RAMFetch, with DragASprite.
     That protocol is how RISC OS works, and none of it exists.
  4. Nested windows (Wimp_Extend 11): panes, toolbars, the Toolbox.
  5. SpriteExtend and Draw.

Missing supporting modules a desktop leans on: SpriteExtend, Draw,
ColourPicker, Toolbox, TaskWindow, DragASprite, Filter, Clipboard, Free,
ShellCLI, WindowScroll, Printers.  None of the thirty-odd bundled
applications.  The Filer lists and opens but cannot select, copy, move,
delete or rename.  The keyboard does not reach the desktop at all.

**Why:** what is built is the Wimp's own machinery and three applications
written fresh; what is not built is nearly everything an application talks
to.  Saying "the desktop works" without that qualification is misleading.

**How to apply:** quote the honest figure, which is 15 to 25 per cent as a
shell and nothing as an environment for existing software, and start with
templates.  See [[desktop-is-running]] and
[[port-the-mechanism-not-the-name]].
