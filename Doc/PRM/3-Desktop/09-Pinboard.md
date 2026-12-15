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
| Place | the weather's place: a name (`Bristol`, `Leeds, UK`) or `lat,lon`; empty: the card asks for one |
| Units | `C` (the default) or `F`, the weather's temperatures |
| FolderPath | another folder instead of `Users$Home.Desktop` |
| Display1 to Display3 | a picture for each further display |

`*PinboardDesktop` makes the Pinboard read them again.

Other files: `Choices:Pinboard.Widgets` (one line per widget,
`<name> <on> <x> <y>`, in `[Classic]` and `[Modern]` sections),
`Choices:Pinboard.Notes` (the notes card's text), `Choices:Pinboard.Places`
(where the Desktop folder's files are placed) (`h/desktop`),
`Choices:Pinboard.Weather` (the places the weather's names were found to
be: what was typed, latitude, longitude, name, region, country, separated
by tabs, the newest first, eight at most; `h/weather`).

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
Pinboard page, and is moved by dragging.

The weather comes from Open-Meteo (open data, no key, plain HTTP), on a
worker thread with the Internet module's SWIs (`c/widgets`). The place is
typed on the Pinboard page as a name, looked up once with Open-Meteo's
geocoding service (`geocoding-api.open-meteo.com`, sent the name and
nothing else; `UK` after a comma is asked as `GB`) and remembered in
`Choices:Pinboard.Weather`, or as two numbers. The forecast
(`api.open-meteo.com`) is sent only the latitude and longitude rounded to
two places, every half hour. The card is always shown when it is on, and
says what it is doing (`c/wxcard`): with no place, "Choose a place..."
(a click opens the Pinboard page at the place, through `PinSetup$Show`);
while asking, "Getting the weather for <place>..."; on a failure, why (No
network, Place not found, No answer from the weather service) and "Click
to try again", asked again by itself after 30 seconds, then longer each
time up to the half hour; answered, the place, the temperature, the day's
high and low, the weather in words and as an icon, and when it was
updated. A reading that cannot be renewed stays for three hours, saying
so. The replies' parsing and the card are plain C, tested on the build
machine against captured replies (`test/`, `gmake test`).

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

## Panels (widgets) from any program (new)

Design `Doc/Plans/PinboardPanels`, approved 13/12/2026; register-level reference
`Doc/Interface/PinboardPanels`; C header KernelLib `h/pinpanels`; a worked example in the
SDK's `Examples.Panels` (`!PanelDemo`). A panel is one card on the desktop behind every
window. The user turns it on from the desktop's Widgets menu or Configure's Pinboard
page and drags it where they want it; it comes back there at the next log-in. The
Pinboard places the cards, draws their frames in the current look, gives each a menu,
starts the provider when one of its cards is turned on, and tells it what happens. Its
own cards (Clock, Weather, Battery, System, Network, Recent files, Notes) use the same
interface as provider "Pinboard". A panel is either drawn by its program or declared (a
property list the Pinboard draws), which is the only kind a module may offer.

Numbers: SWI chunk &83400, Message_PinboardPanel &83400, errors &83400 to &8340B,
Service_PinboardStarted &81C52, Service_PinboardPanel &81C53.

| SWI | Number | Entry | Exit |
|---|---|---|---|
| Pinboard_PanelRegister | &83400 | R0 flags (bit 0 drawn, bit 2 a module), R1 name, R2 provider, R3 the Panels file or 0 | R0 type |
| Pinboard_PanelDeregister | &83401 | R0 type | |
| Pinboard_PanelUpdate | &83402 | R0 instance, R1 the list, R2 its size (declared panels) | |
| Pinboard_PanelState | &83403 | R0 instance, R1 a `pinpanel_state_t`, R2 its size | R0 flags (bit 0 on, 1 shown, 2 hidden, 3 stopped, 4 overflowed) |
| Pinboard_PanelMenu | &83404 | R0 instance, R1 flags: bit 0 clear, R2 your menu or 0, R3 buffer, R4 size; bit 0 set, R2 Wimp_Poll 9's block | clear: R0 the menu, R1 the first standard entry; set: R0 1 if a standard entry was chosen |
| Pinboard_PanelEvents | &83405 | R0 type, R1 buffer, R2 size (modules) | R0 records, R1 bytes |
| Pinboard_PanelOpen | &83406 | R0 type, R1 display or -1 | R0 instance |
| Pinboard_PanelClose | &83407 | R0 instance | Taken off the desktop, its place kept |
| Pinboard_PanelEnumerate | &83408 | R0 0 types or 1 instances, R1 cursor (0 first), R2 a `pinpanel_info_t`, R3 size | R1 next cursor, -1 at the end |
| Pinboard_PanelSettings | &83409 | R0 instance | The provider is sent a Settings event |
| Pinboard_PanelInternal | &8340A | | The Pinboard's own task only |

Limits: 16 types and 32 cards per provider, 64 cards on a desktop; a description 16 KB
and 64 elements; four updates a second to one card. `*PinboardPanels
[<application>|-List]` lists the panels offered.

## Related

- [Chapter 3: Wimp_Extend 68](03-Desktops.md)
- [Chapter 10: the Pinboard page](10-Configure.md)
