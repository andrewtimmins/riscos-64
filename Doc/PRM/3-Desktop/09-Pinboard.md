# 9. The Pinboard

## Introduction

The Pinboard (module title `Pinboard`) is a port of RISC OS 5.30's: pinned
shortcuts, iconised windows, the backdrop picture, TinyDirs and the
commands *Pin, *Pinboard, *BackDrop, *PinboardOptions and *Desktop_Pinboard
behave as before (`Sources/Desktop/Pinboard/cmhg`, `c/iconize`,
`c/backdrop`). RiscOS-64 makes it **the desktop** as well: a per-user
Desktop folder whose files appear on the backdrop, stacks, sorting,
widgets, more kinds of wallpaper, a Modern look, and minimising windows to
the window list instead of iconising them (`c/desktop`, header).

**Classic with nothing chosen leaves every RISC OS 5.30 path as it was**:
the Wimp draws the icons, the task polls as 5.30's does, and none of the new
code runs (`c/desktop`, header; `pb_custom`).

## Overview

| Feature | Modern default | Classic default | Source |
|---|---|---|---|
| Desktop icons shown | on | on | `c/desktop`, `defaults` |
| Desktop folder's files on the backdrop | on | off | |
| Stacks | off | off | |
| Desktop entries in the menu | on | off | |
| Keep sorted | off | off | |
| Iconise goes to the window list | on | off | |
| Grid | on | *PinboardOptions -Grid | |
| Sort | by name | none | |
| Wallpaper | Theme | Backdrop (5.30's) | `c/wallpaper` |

## Technical details

### Settings

The settings are per style: `Choices:Pinboard.Desktop` (written to
`<Choices$Write>.Pinboard.Desktop`) has a section for Classic and one for
Modern, written by Configure's Pinboard page (`!PinSetup`). The theme in
force is read with Wimp_ReadSysInfo 64 before the backdrop is first drawn
(`h/desktop`, `PB_SETTINGS_READ`; `c/desktop`, `setting`). Keys:

| Key | Values |
|---|---|
| Icons, Folder, Stacks, Menu, Arrange | 0 or 1 |
| Grid | -1 (use *PinboardOptions), 0, 1 |
| Minimise | `List` to send iconised windows to the window list; anything else iconises |
| Sort | `Name`, `Kind`, `Date`, or none |
| Wallpaper | `Backdrop`, `Theme`, `Pair`, `Slideshow`, `Colour`, `Gradient` |
| Light, Dark | the pair's pictures |
| Fit | `Scale`, `Centre`, `Tile` |
| Slides, Minutes | slideshow folder and interval (default 30) |
| Colour, Colour2 | `&RRGGBB` |
| Place | weather location `lat,lon` (empty hides the weather card) |
| FolderPath | another folder instead of `Users$Home.Desktop` |
| Display1 to Display3 | a picture for each further display |

`*PinboardDesktop` makes the Pinboard read them again.

Other files: `Choices:Pinboard.Widgets` (one line per widget,
`<name> <on> <x> <y>`, in `[Classic]` and `[Modern]` sections),
`Choices:Pinboard.Notes` (the notes card's text), `Choices:Pinboard.Places`
(where the Desktop folder's files are placed) (`h/desktop`).

### The Desktop folder

`Users$Home.Desktop`, per account. Its files are real files shown on the
backdrop beside the pinned shortcuts; shortcuts carry a small arrow to tell
them apart. New objects created there belong to the account (`c/desktop`).

### Stacks

With Stacks on, the Desktop folder's files are grouped by kind into piles
that open on a click: Pictures, Documents, Downloads, Other (`h/desktop`,
`PBS_*`). An open stack's files are laid out straight after its pile.

### The Modern look

In Modern the Pinboard draws its icons itself: each Wimp icon is a bare
click area. A Paper icon, a white label over a soft shadow, a rounded
highlight under the pointer, a tinted selection with its label in an
accent pill, Shift or Ctrl with Select to add to the selection, and a
translucent rubber band. Translucent shapes are blended with the
backdrop's cached pixels (`c/look`). In Classic each of these appears only
when chosen on the Pinboard page, drawn with Wimp_PlotIcon exactly as the
Wimp would.

### Widgets

Cards drawn on the backdrop, behind every window: Clock (with the month's
calendar), Weather, Status (battery and network), Recent files, Notes.
Each is off until turned on from the desktop's menu (Widgets) or the
Pinboard page, and is moved by dragging. The weather comes from Open-Meteo
(no key), fetched every half hour on a worker thread with the Internet
module's SWIs; only the two numbers of the place typed on the Pinboard page
are sent, and with no place nothing is fetched (`c/widgets`, header).

### Wallpapers

| Choice | What it shows |
|---|---|
| Backdrop | whatever *Backdrop last said (5.30's) |
| Theme | the Theme page's picture from `Choices:Boot.PreDesk.ThemeSetup`, taken from the Modern or ModernDark theme as the desktop is light or dark, so it follows dark mode |
| Pair | a light and a dark picture of the person's choosing (Classic shows the light one) |
| Slideshow | the Sprite and JPEG files of a folder in turn, every so many minutes |
| Colour, Gradient | a plain colour, or two from top to bottom |

The chosen picture is put where *Backdrop puts one, so it is cached and
drawn as any backdrop; a later *Backdrop (from a boot file) is overridden,
and the cache is not rebuilt if the picture is unchanged. Each further
display may have its own picture, read with OS_ScreenMode 69 and 70
(`c/wallpaper`, header).

### Iconising to the window list (Wimp_Extend 68,5)

When a window is iconised (Message_Iconize) and the settings say
`Minimise List` (Modern's default), the Pinboard acknowledges the message
and calls **Wimp_Extend 68,5** with the window handle. The Wimp hides the
window behind the back windows and lists it for Alt+Tab, which opens it
again. If the Wimp refuses the reason, the Pinboard iconises the window as
RISC OS 5.30 does (`c/messages`, `Iconize`). See
[chapter 3](03-Desktops.md) for the SWI.

## * Commands

| Command | Status | Notes |
|---|---|---|
| *Desktop_Pinboard, *Pinboard, *Pin, *BackDrop, *PinboardOptions | Unchanged | Syntax in `Resources/UK/CmdHelp` |
| *PinboardDesktop | New | re-read `Choices:Pinboard.Desktop`: the Desktop folder, stacks, sorting, wallpaper and widgets |

## Application notes

- To put a file on a person's desktop, save it in `<Users$Home>.Desktop`;
  the Pinboard shows it (in Modern, or in Classic with Folder chosen).
- A program that iconises its own windows should still send Message_Iconize
  as usual; whether the window goes to the backdrop or the list is the
  person's choice.

## Related

- [Chapter 3: Wimp_Extend 68](03-Desktops.md)
- [Chapter 10: the Pinboard page](10-Configure.md)
