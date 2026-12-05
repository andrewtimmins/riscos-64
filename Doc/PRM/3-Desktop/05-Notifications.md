# 5. Notifications

## Introduction

RISC OS 5.30 has no notification service. RiscOS-64 adds the **Notify**
module (SWI chunk &82800) and the **Notifications task** (`!Notify`), which
together give the desktop pop-up notifications, a list of past
notifications opened from the clock, quick settings and an on-screen
display for volume and brightness. Everything in this chapter is **new**.

Sources: `Sources/Desktop/Notify/c/module` (the module),
`Sources/Desktop/Notify/c/store` and `h/notify` (the list, plain C,
host-tested by `test/store`), `Sources/Desktop/Notify/App/c/notify` (the
task). Numbers: `Doc/Plans/Allocations`.

## Overview

```mermaid
flowchart LR
  N[Native program] -->|Notify_Send| M[Notify module<br/>list + settings<br/>one mutex]
  T[26/32-bit program] -->|Notify_Send via translator| M
  W[Any task] -->|Message_Notify| A
  L[Linux program] -->|libnotify / notify-send| M
  M -->|poll word set,<br/>worker posts event 13| A[!Notify task]
  A -->|pop-ups, list, quick settings, OSD| S[screen]
  A -->|Message_NotifyAction broadcast| W
  K[Volume/brightness keys, sliders] -->|Notify_OSD| M
```

- The module keeps up to 64 notifications (the oldest go) and settings for
  up to 32 programs (`NT_KEPT`, `NT_APPS` in `h/notify`).
- The task shows **pop-ups** (at most three, newest on top, top right by
  default), in both styles; Classic shows them as plain 5.30 windows.
- **Modern only**: the clock on the icon bar panel is the task's status item
  (Wimp_Extend 67, place 100); Select opens the list; while anything is
  unread the task selects the icon so the Wimp draws a dot by the time.
  The quick settings symbol is a status item at place 5. The on-screen
  display appears over the panel for 1.5 s on each Notify_OSD.
- The module is SMP-safe: one mutex round the store. No SWI waits for the
  Wimp: the task is woken by a module worker thread (OS_Worker) that posts
  event 13 to it, so Notify_OSD may be called from contexts that must not
  take the Wimp's lock, such as the USB consumer-keys callback
  (`c/module`, comment above `notify_work`).

## Technical details

### The record (Notify_Read)

`notify_record_t`, version 0 (`h/notify`):

| Offset | Size | Field |
|---|---|---|
| +0 | 4 | id |
| +4 | 4 | flags: bits 0-1 urgency, bit 4 seen, bits 8-9 state |
| +8 | 4 | timeout, centiseconds (0 never) |
| +12 | 4 | time sent, seconds since 1970 UTC |
| +16 | 32 | program name |
| +48 | 64 | title |
| +112 | 256 | body |
| +368 | 16 | icon sprite name |
| +384 | 3 × 24 | action ids |
| +456 | 3 × 24 | action labels |
| +528 | 24 | chosen action id |
| +552 | 4 | sequence number (new for each send, including a replacement) |

Strings are zero-terminated and cut to fit. State: 0 open, 1 closed (by its
program, the person or Clear), 2 an action was chosen.

### Flags and settings

Notify_Send R0 (`NF_*`): bits 0-1 urgency (0 low, 1 normal, 2 critical);
bit 2 replace (R7 is the id to replace); bit 3 transient (pop-up only, not
kept); bit 4 silent (kept, no pop-up). A normal notification's default
pop-up time is 600 cs; critical ones stay.

Notify_Config flags (`NC_*`): bit 0 do not disturb (only critical pop-ups);
bits 1-2 position (0 top right, 1 bottom right, 2 top left); bit 3 no pop-ups
at all.

Notify_Changes bits (`NCH_*`): bit 0 notifications, bit 1 settings, bit 2 the
on-screen display.

Notify_OSD kinds: 0 volume, 1 brightness; R3 bit 0 muted.

## SWI calls

All Notify SWIs: SMP-safe, take the module's mutex, never wait for the Wimp
or a printer, callable from any thread, task or module, native or
translated (every argument is a register or a string). Errors common to
all: &82800 "Not enough memory for Notify" (store missing), &82802
"Unknown Notify operation".

### Notify_Send (&82800)

| | |
|---|---|
| On entry | R0 flags; R1 program name; R2 title; R3 body; R4 icon sprite name in the Wimp's pool, or 0; R5 timeout in cs (-1 default, 0 never); R6 actions `"id\0label\0id\0label\0\0"` (at most three) or 0; R7 id to replace (with bit 2) |
| On exit | R0 the id; 0 if that program's notifications are turned off (nothing is kept) |
| Source | `c/module`, `notify_swi`; `c/store`, `notify_store_send` |

With R4 = 0 the task shows the program's own `!name` sprite if the pool has
it, else a bell (`h/notify`, Message_Notify comment).

### Notify_Close (&82801)

R0 the id: taken off the screen and out of the list. Unknown ids are
ignored.

### Notify_Read (&82802)

| | |
|---|---|
| On entry | R0 index from the newest (0); R1 buffer or 0; R2 its size |
| On exit | R0 the id (-1 if none at that index); R1 how many are kept; R2 how many are unread. Up to R2 bytes of the record are copied |

### Notify_Clear (&82803)

R0 = 0 remove all; R0 = 1 mark all read.

### Notify_Config (&82804)

| R0 | Action |
|---|---|
| 0 | read: out R1 flags, R2 address of the module's poll word |
| 1 | write: R1 new flags, R2 mask of the flags to change; out as 0 |
| 2 | register the Notifications task: R1 its handle (0 none); out as 0 |

### Notify_App (&82805)

| R0 | Action |
|---|---|
| 0 | enumerate: R1 index; out R1 next index (-1 at the end), R2 pointer to the name, R3 1 on / 0 off |
| 1 | set: R1 name, R2 1 on / 0 off |

A program never seen is enabled.

### Notify_Invoke (&82806)

R0 id, R1 action id (0 for "default"). Records the action chosen (state 2).
Error &82801 "No such notification". The task calls this and then
broadcasts Message_NotifyAction.

### Notify_OSD (&82807)

| R0 | Action |
|---|---|
| 0 | show: R1 kind, R2 level 0-100 (-1: the task reads the mixer or backlight itself), R3 flags |
| 1 | read: out R1 kind, R2 level, R3 flags, R4 count of displays so far |

### Notify_Changes (&82808)

Out R0 the change bits since the last call; clears the poll word. Meant for
the Notifications task.

### Notify_State (&82809)

| | |
|---|---|
| On entry | R0 id; R1 buffer for the chosen action id, or 0; R2 its size |
| On exit | R0 state (0 open, 1 closed, 2 action chosen); 1 for an id no longer kept |

A program can poll this instead of listening for Message_NotifyAction.

## Wimp messages

### Message_Notify (&82800)

For a program that would rather not call the SWI: sent to the Notifications
task or broadcast. The task calls Notify_Send with it
(`App/c/notify`, `message_notify`).

| Offset | Contents |
|---|---|
| +20 | flags, as Notify_Send R0 |
| +24 | timeout in cs (-1 default) |
| +28 | four zero-terminated strings one after another: program name, title, body, icon sprite name (empty for the default) |

Actions and replacement are not available through the message.

### Message_NotifyAction (&82801)

Broadcast by the Notifications task when an action is chosen
(`App/c/notify`, `invoke`).

| Offset | Contents |
|---|---|
| +20 | the notification's id |
| +24 | the action id, zero-terminated, in a 24-byte field; `default` when the notification itself was clicked |
| +48 | the program name, zero-terminated |

## Service calls

The module answers Service_StartWimp to start the Notifications task at
every desktop (`*Desktop_Notify`), and carries `Apps.!Notify` in ResourceFS
(`c/module`, `notify_service`; `cmhg/NotifyHdr`).

## * Commands

| Command | Syntax |
|---|---|
| *Notify | `*Notify [-app <name>] [-icon <sprite>] [-urgency low\|normal\|critical] [-timeout <seconds>] <title> [<body>]`, or `*Notify -osd volume\|brightness`. The program name defaults to "Command line" |
| *NotifyConfig | `*NotifyConfig [-dnd on\|off] [-position tr\|br\|tl] [-toasts on\|off] [-app <name> on\|off] ...`; with nothing, shows the settings. Configure's Desktops page saves these in `Choices:Boot.PreDesk.DeskSetup` |
| *Notifications | lists those kept, newest first; `*` marks unread |
| *Desktop_Notify | starts the task (use *Desktop) |

## Quick settings and the on-screen display

Quick settings (Modern only) is a window of tiles for Wi-Fi, Bluetooth,
Dark mode, Do not disturb and Battery saver, sliders for volume and (with a
backlight) brightness, and Settings... It talks to the other modules
directly: SoundCtrl (&50000-&50002), WiFi_Status/On/Off (&81CC8, &81CCD,
&81CD1), Bluetooth_State/Devices/Power (&81DC0, &81DC2, &81DC8), and HAL
entry 139 for the backlight; Dark mode rewrites the Theme page's choices
file `Choices:Boot.PreDesk.ThemeSetup` (`App/c/notify`, constants at the top).

The on-screen display is shown by the task whenever Notify_OSD 0 is called,
for 150 cs (`OSD_CS`).

## Application notes

See [chapter 11](11-ProgrammerNotes.md), "Sending notifications". Linux
programs reach the same module through `!Unix`'s libnotify and notify-send
(`Sources/Ports/recipes/libnotify`).

## Related

- [Chapter 2: the status area](02-Themes.md)
- `Doc/Plans/Notifications` (design)
