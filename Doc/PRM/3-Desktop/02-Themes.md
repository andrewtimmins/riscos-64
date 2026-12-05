# 2. Themes, the Modern panel and effects

## Introduction

RISC OS 5.30 changes the desktop's look with tool sprites, icon sprites, a
palette file and *WimpVisualFlags. RiscOS-64 keeps all of those and adds a
second style, **Modern**, switched by `*WimpTheme`. The original look is
called **Classic**, and with Modern off nothing in this chapter changes how
anything is drawn: every Modern code path in the Wimp first asks
`wimp_theme_modern()` (`Sources/Desktop/Wimp/c/theme`, file header).

All of this chapter is **new** in RiscOS-64 unless marked.

## Overview

| What | Classic | Modern |
|---|---|---|
| Window frame | 5.30 furniture from the tool sprites | top-level windows get rounded corners (12 px), a hairline edge and a two-layer shadow from the compositor; title-bar buttons on the title bar (`c/frame`) |
| Icon bar | 5.30's strip, 132 OS units | a floating panel 64 px high, 10 px in from the screen edges (`c/panel`) |
| Menus | 5.30's; *WimpEffects Menus may make them translucent | translucent (frosted) unless `-Opaque` |
| Theme sprites | none | a sprite layer looked in before every other sprite (`c/sprites`) |
| Iconise button | as *Configure WimpIconiseButton | always, unless `-NoIconise` |
| Formatted text icons | every line centred | a non-centred, non-right-justified formatted icon is laid out from the top left, first sentence in semibold (`c/paint`, `formatted_modern`) |

## Technical details

### *WimpTheme and its keys

`*WimpTheme` parses its arguments with OS_ReadArgs and the key string
`Modern/S,Classic/S,Dark/S,Light/S,Accent/E,Frame/E,Palette/K,Buttons/K,Arrows/S,NoArrows/S,Icons/K,Iconise/S,NoIconise/S,Panel/S,NoPanel/S,Translucent/S,Opaque/S`
(`c/theme`, `keys`). With no arguments it prints the current settings.

| Key | Effect |
|---|---|
| `-Modern` | Modern style on |
| `-Classic` | Everything back to Classic: style, accent and frame defaults, the palette the theme replaced, buttons, arrows, theme sprite layer released, iconise, panel and translucency defaults |
| `-Dark`, `-Light` | Dark or light variant; sets the frame colour to &16161A or &C6C6CC. If the loaded tool sprites are the Modern theme's, their other variant is loaded and measured |
| `-Accent &RRGGBB` | Accent colour (default &2A6FDB) |
| `-Frame &RRGGBB` | Frame colour |
| `-Palette <file>` | A palette file read as 24-bit colours (Wimp_SetPalette with "TRUE"). Read before anything changes, so a bad file changes nothing |
| `-Icons <file>` | The theme sprite layer (below). A missing file is an error and leaves the layer as it was |
| `-Buttons RISCOS\|Right\|Left` | Where Modern's title-bar buttons go (`THEME_BUTTONS_*` in `h/wimp`): RISCOS = back and close left, iconise and toggle right |
| `-Arrows`, `-NoArrows` | Scroll bar arrows in Modern (default off) |
| `-Iconise`, `-NoIconise` | The iconise button in Modern |
| `-Panel`, `-NoPanel` | Modern's icon bar as the panel, or as Classic's strip |
| `-Translucent`, `-Opaque` | Modern's menus and panel frosted (default) or solid |

If `-Palette` names a file ending `.Palette` and no `-Icons` is given while
Modern is on, the Wimp looks for `Icons` beside it and loads it as the
layer if present.

After any change: Wimp$Theme is set; Edit$Options is set to
`h11 w11 nInter.Regular` in Modern if it was empty, and removed in Classic
if it still has that value; the tool tables, tiling and furniture sizes are
remeasured; the icon bar is laid out for the style; and every window is
redrawn (`c/theme`, `wimp_theme_command`; `c/wimp`,
`invalidate_whole_screen`). The command runs under the Wimp's lock.

`*WimpPalette <file>` loads a 5.30 palette file (type &FED) as the sixteen
desktop colours, border and pointer colours (`wimp_palette_command`).

Configure's Theme page (`!ThmeSetup`, `Sources/SystemRes/DesktopBoot/Configure/c/themesetup`)
writes these into `Choices:Boot.PreDesk.ThemeSetup`, with -Translucent or
-Opaque on a line of its own so that an older Wimp still takes the main
line (`Doc/Interface/Desktop`, "The theme").

### Reading the theme

A program has three ways to learn the style:

1. **Wimp_ReadSysInfo 64** (preferred): R0 bit 0 Modern, bit 1 dark, bit 2
   translucent; R1 accent, R2 frame, &BBGGRR00. An error means Classic.
   See [chapter 1](01-Wimp.md).
2. **Wimp$Theme**: `Classic`, `Modern` or `ModernDark` (`c/theme`).
3. Message_PaletteChange / redraw: a theme change redraws every window; a
   program that lays itself out by the theme should read it again when its
   windows are redrawn or on a timer. !Notify, for example, looks every two
   seconds (`Sources/Desktop/Notify/App/c/notify`, `POLL_LOOK_CS`).

### The theme sprite layer

`*WimpTheme -Icons <file>` loads a sprite file into an area of its own that
is searched **before everything else while Modern is on**: before the
Wimp's sprite pool (so a name an application's `!Boot` merged later does
not win) and before a task's own sprite area. Only names the theme's file
contains are replaced; every other sprite is found where it always was. In
Classic nothing looks in the layer (`c/sprites`, `wimp_theme_sprite_find`).

File selection: `<file>` with the screen's sprite suffix first (for
example `Icons22`), then the squarer suffixes, then `<file>` alone
(`theme_file`). A second, optional file `<file>L` (for example `IconsL22`)
holds large drawings of the same names, used where an icon has room for
them (the Filer's large icons, laid out by the size of the `large_icons`
sprite) (`wimp_theme_large_find`).

The shipped themes are `Sources/SystemRes/DesktopBoot/Themes/Modern` and
`ModernDark` (Icons, IconsL, Sprites, Tools, Palette, Backdrop at each
suffix), generated by `Themes/mkpaper`, `mkicons`, `mktools`, `mkmarks`.

**Naming conventions in the shipped layer** (from `Themes/mkpaper`; these are
conventions of the theme files, not rules the Wimp enforces):

| Prefix or name | Used for |
|---|---|
| `ic_<app>` | an application's icon bar sprite, where RISC OS 5.30 has one |
| `sm!<app>` | small application sprite (5.30's convention) |
| `small_<type>`, `file_<type>` | file type sprites |
| `ib_task` | the Modern panel's glyph for an application icon with neither sprite nor text (see below) |
| `wifi`, `wifion`, `bt_off`, `bt_on`, `bt_conn`, `bt_<kind>` | Wi-Fi and Bluetooth status items |
| `vol0` to `vol3`, `volmute` | the volume status item |
| `pwr`, `pwra`, `pwrc`, `pwrr` | the battery status item |
| `fi_search`, `fi_find`, `fi_clear` | the search icon and search field |
| `badge_<name>`, `sbadge_<name>` | Filer badges, large and small (see [chapter 6](06-Filer.md)) |
| `bin`, `binfull` | the Bin |

**No per-task `ib_` symbols.** The panel shows a text-only icon's text
(MemNow's figure is its display) and uses `ib_task` only for an icon with
neither sprite nor text (`c/panel`, `bar_glyph`). Earlier versions of
`mkpaper` also made an `ib_memorydis` sprite for a per-task lookup that the
Wimp never did; it was removed on 05/12/2026 rather than implemented, as a
per-task symbol would replace the text that text-only icons show by design (05/12/2026).

### The Modern icon bar panel

The icon bar is still the one window, handle -2, at the back; every icon on
it is the icon its program created. In Modern (unless `-NoPanel`) the Wimp
paints the whole window itself (`Sources/Desktop/Wimp/c/panel`, header):

```
 screen edge
 |<10>|<-------------------------- panel, 64 px high, radius 18 --------------------------->|<10>|
      | [dev][dev][dev] ...           ...[app][app][app] | [st][st][st]  12:34 |
      |  devices: from the left,         applications:   |  status items, the  |
      |  sprite with name under          44 px cells, no |  time drawn by the  |
      |                                  name labels     |  Wimp               |
 bottom margin 10 px
```

- The window covers the bottom 84 pixels of the primary display, edge to
  edge (10 + 64 + 10). Windows are kept clear of that height (the toggle
  size icon, snapping, maximised Wayland and Wine windows):
  `wimp_iconbar_reserve` returns `(10*2 + 64) * dy` in Modern, the
  template's 132 OS units in Classic.
- The panel is what is behind it blurred (sigma 15) under 62% white (dark:
  62% of #1C1C20), a 1 px ring of 55% white (dark 10%), a 1 px ring of 8%
  black outside it, and a shadow (sigma 12, 6 px down, 16%).
- **Devices** (icons created on the left, handle -2 in Wimp_CreateIcon):
  laid out from the left, each cell at least 64 px wide and 16 px wider than
  its name; sprite at the top, name under it.
- **Applications** (handle -1, the right): 44 px cells, sprite only, **no
  name label**. An icon that is only text (for example MemNow's free memory
  figure) shows that text in a cell as wide as it. An icon with neither
  sprite nor text shows the theme's `ib_task`, or nothing if the theme has
  none.
- **Status area** at the far right, after a 1 px separator line: icons whose
  owners made them status items (Wimp_Extend 67), drawn at half size, 34 px
  apart, ordered by their place number, then **the time**, which the Wimp
  draws.
- A status item at place 100 or more is **the clock's**: its icon is given
  the time's cell, so a click on the time goes to that program, and the
  icon is never drawn (the Wimp draws the time there). While that icon is
  selected, an accent dot left of the time shows something unread (used by
  !Notify, [chapter 5](05-Notifications.md)).

In Classic, and in Modern with `-NoPanel`, the bar is exactly RISC OS
5.30's, and status items are ignored.

### Title-bar furniture in Modern

In Modern a top-level window's outline is its edge: nothing inside draws a
frame; the compositor draws a hairline one pixel outside it, rounds the four
corners (radius 12 px) and puts a two-layer shadow under it, larger for the
window with the input focus. Child windows and panes have none of it. The
furniture's sizes are still the tool sprites' as measured; only where the
buttons go is decided in `c/frame` (by `-Buttons`), for drawing and for
hit-testing alike. Wimp_Extend 11 reports the Modern title bar's free space
to the Filer (see [chapter 1](01-Wimp.md)). Source:
`Sources/Desktop/Wimp/c/frame`.

### Translucency and effects

`*WimpEffects` sets effects drawn by the GPU's 2D engine (the V3D module's
on a Raspberry Pi, or Mali/RGA on a Pinebook Pro) or, where it cannot, the
CPU. Only the primary display, at 32 bits a pixel, has effects
(`Sources/Desktop/Wimp/c/effects`, header).

| Setting | Default (`c/effects`, `set`) | Notes |
|---|---|---|
| Engine On\|Off | on | use the 3D block at all |
| Shadows On\|Off [strength% [size]] | on, 50, 8 | behind windows and menus; CPU fallback |
| Menus On\|Off [opacity%] | off, 85 | Classic's translucent menus (Modern uses -Translucent) |
| Drags On\|Off [opacity%] | off, 70 | window translucent while dragged; CPU fallback |
| Smooth On\|Off | on | bilinear scaling of scaled surfaces; engine only (sets Wimp$SmoothScaling) |
| Zoom On\|Off [ms] | off, 150 | a window zooms as it opens; engine only |
| Magnifier On\|Off [times] | off, 2 | a lens by the pointer; Ctrl+Alt+M toggles while a caret exists |

Configure's Windows page keeps them in
`Choices:Boot.PreDesk.WindowSetup`. A window's buffer is opaque to the
compositor: translucency is given to menus, the panel and drags, not to
ordinary windows. A surface with an ARGB8888 buffer can be blended over
what is behind it with `*WimpSurfaces Translucent On` (see
[chapter 4](04-Surfaces.md)).

## SWI calls

### Wimp_Extend 67: an icon bar status item (new)

| | |
|---|---|
| SWI | Wimp_Extend (&400FB) |
| On entry | R0 = 67; R1 icon handle on the icon bar, owned by the caller; R2 place among the status items: 1 to 255, lower further left; 0 not a status item. Values above 255 are taken as 255 |
| On exit | registers preserved |
| Errors | &28E "Bad icon handle": no such icon, deleted, or not the caller's |
| Places in use | 5 quick settings, 10 Wi-Fi, 20 Bluetooth, 30 volume, 40 battery, 100 the clock's (notifications). Places 100 to 255 are the clock's (see above) |
| Notes | Only the Modern panel looks at it. In Classic the icon is an ordinary right-hand icon. Callable from any thread of the owner; runs under the Wimp's lock |
| Source | `Sources/Desktop/Wimp/c/window`, `wimp_iconbar_set_status`; callers `Sources/Networking/WiFi/c/app`, `Sources/HWSupport/Bluetooth/Desktop/front.c`, `Sources/HWSupport/Sound/SoundControl/App/c/volume`, `Sources/HWSupport/Portable/App/c/power`, `Sources/Desktop/Notify/App/c/notify` |

### Wimp_ReadSysInfo 64

See [chapter 1](01-Wimp.md).

## * Commands

| Command | Syntax |
|---|---|
| *WimpTheme | `*WimpTheme [-Modern\|-Classic] [-Dark\|-Light] [-Accent &RRGGBB] [-Frame &RRGGBB] [-Palette <file>] [-Icons <file>] [-Buttons RISCOS\|Right\|Left] [-Arrows\|-NoArrows] [-Iconise\|-NoIconise] [-Panel\|-NoPanel] [-Translucent\|-Opaque]` |
| *WimpPalette | `*WimpPalette <filename>` |
| *WimpEffects | `*WimpEffects [Engine On\|Off] [Shadows On\|Off [<strength%> [<size>]]] [Menus On\|Off [<opacity%>]] [Drags On\|Off [<opacity%>]] [Smooth On\|Off] [Zoom On\|Off [<ms>]] [Magnifier On\|Off [<times>]]` |

`*Help WimpTheme` and the syntax message list all seventeen keys, as the
parser takes them (`c/theme`, `keys`); the command accepts up to 16
arguments, enough for every key at once (it was 12 until 05/12/2026, too
few for every key with its value).

## Application notes

See [chapter 11](11-ProgrammerNotes.md) for how to make a program look
right in both styles.

## Related

- `Sources/Desktop/Wimp/c/theme`, `c/panel`, `c/frame`, `c/sprites`, `c/effects`
- `Doc/Plans/ModernTheme`, `Doc/Plans/ModernTheme2` (design; code wins)
