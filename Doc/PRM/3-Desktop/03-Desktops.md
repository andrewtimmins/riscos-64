# 3. Desktops, snapping and the window switcher

## Introduction

RISC OS 5.30 has one desktop, no window snapping and no window switcher.
RiscOS-64 adds all three in the Window Manager. Everything in this chapter
is **new**.

## Overview

- **Several desktops** (1 to 16, 4 at the start). A top-level window is on
  one desktop, or on all of them (desktop 0). Windows on another desktop
  stay open to their tasks; they are simply not shown and take no input
  (`Sources/Desktop/Wimp/c/desks`, header).
- **Snapping.** A window dragged to the left or right edge of the screen
  fills that half; to the top, the whole screen. Win+arrow keys do the
  same.
- **The window switcher.** Alt+Tab shows a panel of open windows with
  pictures of them; the Task Manager draws the panel, the Wimp supplies the
  list, titles and pictures (`c/switch`, header;
  `Sources/Desktop/Switcher/c/altswitch`). Modern only.
- **Minimise to the list.** Wimp_Extend 68,5 hides a window behind the
  back windows and lists it for Alt+Tab, which the Pinboard uses instead of
  iconising ([chapter 9](09-Pinboard.md)).

Nothing is opened behind a task's back: a snap or a switch is sent to the
window's task as Open_Window_Request, and the task opens the window as
usual (`c/desks`, `request`; `c/switch`, reason 5).

## Technical details

### The keys

The Wimp sees these on EventV as low-level key numbers, with no caret
needed (`c/desks`; `c/switch`; dispatched from `c/watchdog`). The key that
completes a combination is removed from the keyboard buffer and is not sent
to surfaces. Win is either Windows/Acorn key (KeyNo &68, &69).

| Keys | Action | Condition |
|---|---|---|
| Win+Ctrl+Left / Right | previous / next desktop | *WimpDesktops Keys On (default) |
| Win+Ctrl+1 to 9 | that desktop | as above |
| Win+Ctrl+Shift+Left / Right | the caret's window to the previous / next desktop | as above |
| Win+Left / Right | snap the window to that half | Keys On |
| Win+Up | snap to the whole screen | Keys On |
| Win+Down | put back as it was before snapping | Keys On |
| Alt+Tab, Alt+Shift+Tab | window switcher: show, next, previous | Modern only, desktop running, screen not locked |
| Alt+\` (key left of 1) | the same among the front window's program's windows | as above |
| release Alt | choose | |
| Escape (while showing) | give up | |
| Print Screen, Shift+Print Screen | Message_WindowSwitch 6 to every task | |

The window the snap keys act on is the one with the caret, or else the
front one.

### Snapping rules

The snap zones are the left 4 and right 8 OS units of the whole canvas, and
the top 8 (`wimp_desk_snap_zone`). The snapped visible area is that half or
the whole of the display the window is on, with the furniture inside it,
the icon bar kept clear on the primary display, rounded to whole pixels
(`wimp_desk_snap_box`). The window's box before its first snap is
remembered and restored by "snap none" (`wimp_desk_snapped`,
`snap_window`). Desktop 0 windows ("always" windows), child windows and
windows not shown are not snapped.

### Which windows the switcher lists

A window is listed if it is top-level, owned by a task, not one of the
Wimp's own windows (the error box, the command window), not the icon bar or a back window, has a title bar,
is shown on this desktop (or has been minimised), and is not the panel
task's own (`c/switch`, `listed`). With no panel task registered, Alt+Tab
fronts the next window at once.

## SWI calls

### Wimp_Extend 66: desktops and snapping

| | |
|---|---|
| SWI | Wimp_Extend (&400FB), R0 = 66 |
| R1 = 0 | Read. Out: R0 desktop showing (1 up), R2 how many, R3 options |
| R1 = 1 | Show desktop R2 (1 to count). Out as R1 = 0 |
| R1 = 2 | Set: R2 count (clamped 1 to 16), R3 options (bit 0 snapping, bit 1 keys). Windows on a desktop past the new count move to the last. Out as R1 = 0 |
| R1 = 3 | Which desktop window R2 is on (its top-level ancestor's). Out: R0 the desktop, 0 for all desktops |
| R1 = 4 | Put window R2 on desktop R3 (0 = all). R4 bit 0: show that desktop too. Out as R1 = 0 |
| R1 = 5 | Put every window of task R2 on desktop R3; R4 bit 0 as above. Out as R1 = 0 |
| R1 = 6 | Snap window R2: R3 0 back as it was, 1 left half, 2 right half, 3 whole screen. Sent to the task as Open_Window_Request. No outputs |
| Errors | &1C5 "Wimp: there is no such desktop"; &288 "Illegal window handle"; &298 "Illegal task handle"; &297 bad reason code |
| Re-entrancy | Under the Wimp's lock; any thread |
| Source | `Sources/Desktop/Wimp/c/desks`, `wimp_desk_swi`; constants `WIMP_DESK_SNAP`, `WIMP_DESK_KEYS`, `WIMP_SNAP_*` in `h/wimp` |

### Wimp_Extend 68: the window switcher

| | |
|---|---|
| SWI | Wimp_Extend (&400FB), R0 = 68 |
| R1 = 0 | Register the calling task as the switcher panel (R2 = 1) or stop (R2 = 0) |
| R1 = 1 | List: R2 block, R3 how many entries fit. Each entry three words: window handle, task handle, 0. Out: R0 total count (may exceed R3). Front first |
| R1 = 2 | Title: R2 window, R3 buffer, R4 size; the title copied, zero terminated, truncated |
| R1 = 3 | Picture: R2 window, R3 buffer of words, R4 width, R5 height (each at most 1024). The window's buffer is scaled to fit inside, keeping its shape, each pixel a 2×2 average. Out: R4, R5 the size used (0, 0 if none) |
| R1 = 4 | Front window R2 with the caret |
| R1 = 5 | Minimise window R2: marked minimised and sent Open_Window_Request behind the back windows (behind = -3), so its task still has it open; listed until fronted |
| Errors | &298 no calling task (R1 = 0); &288 "Wimp: no such window"; &297 bad reason, or a picture with R3 = 0 or a side over 1024 |
| Re-entrancy | Under the Wimp's lock; any thread |
| Source | `Sources/Desktop/Wimp/c/switch`, `wimp_switch_swi`, `picture` |

The picture's pixel format is that of the window's 32 bits a pixel buffer
(`picture`).

## Wimp messages

### Message_WindowSwitch (&400E0)

Sent by the Wimp to the registered panel task for each step of an Alt+Tab,
and to every task for Print Screen (`c/switch`).

| Offset | Contents |
|---|---|
| +20 | 1 show, 2 next, 3 previous, 4 choose, 5 give up, 6 Print Screen |
| +24 | bit 0: the front program's windows only (Alt+\`); bit 1: Shift held (with 6) |

The Task Manager (`Sources/Desktop/Switcher/c/altswitch`) answers 6 by
starting the screenshot program if it is not running.

## * Commands

| Command | Syntax and effect |
|---|---|
| *WimpDesktops | `*WimpDesktops [<n>] [Snap On\|Off] [Keys On\|Off]`: how many desktops, snapping, the Win-key combinations. No arguments: how many and which is showing |
| *WimpDesktop | `*WimpDesktop <n>`: show desktop n |

Configure's Windows page keeps these in `Choices:Boot.PreDesk.WindowSetup`
(`Sources/Desktop/Wimp/cmhg/WimpHdr`).

## Application notes

- Your windows on another desktop are still open: you are not told when
  the desktop changes. Use Wimp_Extend 66,3 if you need to know where a
  window is.
- A snapped window arrives as an ordinary Open_Window_Request; open it
  where asked, as for any other.
- A task that wants to provide its own switcher panel registers with
  Wimp_Extend 68,0 and follows Message_WindowSwitch. Only one is
  registered at a time; the last to register wins.

## Related

- [Chapter 1: the Window Manager](01-Wimp.md)
- [Chapter 9: the Pinboard](09-Pinboard.md) (minimise to the list)
- `Doc/Plans/VirtualDesktops` (design; code wins)
