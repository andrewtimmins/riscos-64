# 1. The Window Manager

## Introduction

The Window Manager (module title `WindowManager`, SWI chunk &400C0) is a
new implementation in C of the RISC OS 5.30 Wimp. Its SWIs are RISC OS
5.30's, at the same numbers and in the same order, and its module title is
the same so that `RMEnsure WindowManager` in existing `!Run` files works
(`Sources/Desktop/Wimp/cmhg/WimpHdr`). The module is SMP-safe
(`module-is-smp-safe`).

What is different is underneath: native tasks are pre-emptive and run at
the same time on several cores; every window has its own pixel buffer and
the Wimp composites them; and there are new reason codes for things RISC OS
5.30 does not have. This chapter covers the Wimp as a whole; chapters 2 to
4 cover themes, desktops and surfaces.

## Overview

```mermaid
flowchart LR
  subgraph Native task, own thread
    A[Wimp_Poll] -->|nothing to do| S[sleeps on its task word<br/>OS_Futex]
    S -->|event posted| A
    A --> R[Wimp_RedrawWindow /<br/>GetRectangle]
    R -->|draws into| B[(window buffer)]
  end
  subgraph Translated 26/32-bit tasks
    C1[task 1] & C2[task 2] -->|one at a time:<br/>the cooperative turn| P[Wimp_Poll]
    P --> RB[(window buffers)]
  end
  B --> CMP[Wimp compositor<br/>c.redraw, c.effects]
  RB --> CMP
  CMP -->|copy at vblank<br/>c.pages| SCR[screen]
```

- A **native AArch64 task is pre-emptive** unless it asks otherwise
  (Wimp_Initialise R0 bit 31). A task run by the translator (26- or 32-bit
  code) is always cooperative. The Wimp decides from the caller's ABI as
  the kernel reports it (`Sources/Desktop/Wimp/c/wimp`, `W_Initialise`,
  `caller_abi`).
- Cooperative tasks share one **turn**: only the task holding it runs
  between its Wimp_Poll calls, as on RISC OS 5.30; pre-emptive tasks are
  not held up by it (`c/task`, "the cooperative half").
- **No task draws on the screen.** Redraw rectangles are rectangles of the
  window's own buffer; the Wimp composites buffers onto the screen and the
  copy to the visible page is made at the vertical blank
  (`c/redraw`, `c/pages`).
- All Wimp SWIs run on the caller's thread under one Wimp lock
  (`wimp_lock`/`wimp_unlock`, `c/task`). The lock is let go while a poll
  sleeps.

## Technical details

### Pre-emption and threads as a task sees them

**Which thread is the task.** The Wimp records the thread that called
Wimp_Initialise. A Wimp SWI from that thread is that task's. A call from
another thread of the same program is also taken as the task's (the Wimp
finds it by the program's OS task), so a worker thread may send a message,
open a window or change an icon for its task. **Only the initialising
thread may call Wimp_Poll or Wimp_PollIdle**; from any other thread they
fail with "Wimp: this task has not initialised" (&1C5)
(`c/task`, `wimp_task_calling`, `wimp_task_polling`).

**Waiting.** Wimp_Poll and Wimp_PollIdle do not spin. A poll that finds
nothing for its task sleeps on a word in the task's block with OS_Futex
(the shared form), and is woken when an event is posted to it or when its
next null event is due (`c/wimp`, `coop_sleep` and the poll loop;
`c/task`, `wimp_task_post`). One sleeping task at a time also waits on the
kernel's input word (given to the kernel with OS_Screen 10) and pumps mouse
and keyboard input for everyone.

**Null events.** Wimp_PollIdle gives a null event once the monotonic time
reaches R2. Wimp_Poll gives null events no more often than one a
centisecond (RISC OS 5.30 gives one on every pass). A task that masks null
events wakes only for real events.

**Poll words.** This Wimp does not watch a task's poll word itself
(Wimp_Poll's Pollword_NonZero flag, R0 bit 22, is accepted but nothing
looks at the word). A module that sets a task's poll word must post event
13 (Pollword_NonZero) to the task with `Wimp_SendMessage 13`; the block is
not carried (0 bytes), so the task reads its own word. The Notify,
PrintSpool, WaylandServer and WindowScroll modules all do this
(`Sources/Desktop/Notify/c/module`, `notify_work`;
`Sources/Desktop/WindowScroll/c/module`). *Not confirmed in code that bit
22 is honoured anywhere: treat event 13 as only ever arriving by
Wimp_SendMessage.*

**The cooperative turn.** A cooperative task takes the turn when Wimp_Poll
gives it an event and keeps it until its next Wimp_Poll. A cooperative task
waiting for the answer to its own error box gives up the turn meanwhile. If
the task holding the turn has not polled for 100 centiseconds (RISC OS
5.30's `hourglass_delay`), a recorded broadcast waiting on other
cooperative tasks is passed by them rather than held up
(`c/task`, `coop_take`, `wimp_message_pass_stuck`).

**Single things.** The caret, the menu tree, the drag and the pointer are
one each, now shared between tasks that really do run at once. A second
task's Wimp_CreateMenu while another task's menu is open closes the first
tree and tells its owner (Message_MenusDeleted), as RISC OS 5.30's
`trymenusdeleted` does (`c/menu`, `wimp_menu_create`).

**Messages between address spaces.** Every task has its own address space.
Message blocks are copied into each receiver's queue when sent. Protocols
that pass an address (RAM transfer) must use Wimp_TransferBlock, which
copies between address spaces (`c/wimp`, `W_TransferBlock`). Any other
pointer in a message is meaningless to the receiver.

**What may be waited for under the lock.** Code running inside a Wimp SWI
(a filter, a redraw in the Wimp's own painting, a vector the Wimp's call
passes through) must not wait for another task's code. The Wimp tells the
kernel it holds its lock (OS_Process 18) so that other components can
avoid waiting; the pre-filter is called without the lock; the other five
filter types are not called (`Doc/Interface/Desktop`, "What may be waited
for under the Wimp's lock"; `c/wimp`, `poll`).

**What the Wimp itself keeps out of its lock.** Measured in October 2026,
every other task's poll stalled behind whatever the lock covered. The rules
the code now follows:

- Slow work is done before the lock is taken or after it is let go: the
  compositor's blits to the screen (`c/redraw`, the screen's own one-at-a-time
  claim), Wimp_OpenTemplate's file read (`c/template`) and sprite file loads.
- The SWIs that only draw in the caller's output with the desktop's colours
  (Wimp_SetColour and its kin) take no lock (`c/wimp`).
- **Lock order:** the Wimp's lock, then the VDU's. A thread holding the VDU's
  lock (inside an OS_RemoveCursors bracket, for example) must not wait for the
  Wimp's (`c/redraw`).
- The thread changing the screen mode is recorded with the lock held, not as
  a flag for the machine, so the service call the change causes knows who
  holds the lock (`c/wimp`).
- A window that is being deleted ends any drag of it first
  (`wimp_drag_forget`, `c/input`). Diagnostics are printed with OS_Write0
  from the prompt's thread, not on a task thread whose output may be off.
- The VDU driver takes the software pointer off the screen only when the
  output is the screen (`VDU c/pointer`). Taking it off for every VDU byte was
  most of the cost of painting window furniture into buffers.

`*TaskInfo` reports the counters (composite and furniture time, lock sleeps)
these measurements came from.

### Old-style tasks

A task that calls Wimp_Initialise without "TASK" in R1 is kept as version 0,
as RISC OS 5.30 does, but it is not run on its own with the back window
over everything: it is one more task among the rest
(`c/wimp`, `W_Initialise`, comment on `checkversion`). **Changed.**

### Window buffers and redraw

Each window has a buffer; Wimp_RedrawWindow and Wimp_GetRectangle switch
output to it and give rectangles in it, so a task's drawing code is
unchanged. The compositor reads the buffers and puts the result on the page
being composed; a vblank worker copies it to the page shown
(`c/redraw`, `c/pages`). The copy is reported in the VDU's changed box with
OS_ChangedBox 3 (below), so screen readers of the box (VNCServer) see it.

### Window flags added

The window block's secondary flags byte (offset 39) has three bits of
RiscOS-64's own. RISC OS 5.30 uses bits 0 to 4 (`h/wimp`, `WF2_*`).

| Bit | Name | Meaning |
|---|---|---|
| 5 | `WF2_POPOVER` | In Modern, a new-format top-level window with no title bar is given a menu's frame from the compositor: rounded corners, shadow and hairline edge (`c/frame`, `wimp_popover`). Ignored in Classic and on a window with a title bar. |
| 6 | `WF2_NOBORDER` | A new-format window with none of the furniture bits 24 to 30 has no one-pixel border: its outline is its work area exactly (Wimp_GetWindowOutline, the composite, Wimp_Extend 11's border words all 0). Ignored if any furniture is present. |
| 7 | `WF2_ADJUSTCORNER` | The adjust-size icon is shown without scroll bars. |

Sources: `Sources/Desktop/Wimp/h/wimp` (lines defining `WF2_POPOVER`,
`WF2_NOBORDER`, `WF2_ADJUSTCORNER`), `c/frame`, `c/window`;
`Doc/Interface/Desktop`, "A window with no border", "A popover window".

### Wimp_DragBox: size drags by any edge (changed)

For a type 2 drag (drag window size) started with the extended call (R2 =
"TASK", R3 flags), R3 bits 4 to 7 choose the edges that follow the pointer:

| R3 bit | Edge |
|---|---|
| 4 | left |
| 5 | right |
| 6 | bottom |
| 7 | top |

None set is the bottom right corner, as before. Left wins over right and
top over bottom. The bits mean nothing for other drag types. A task's type
1 or 2 drag is a dotted outline unless the CMOS asks for solid drags, as on
RISC OS 5.30. Source: `c/window`, `wimp_size_drag`;
`Doc/Interface/Desktop`, "Size drags by any edge".

### Command windows and the keyboard

Wimp_CommandWindow is RISC OS 5.30's (`c/command`):

| R0 | Action |
|---|---|
| pointer to title | open one (pending) |
| 1 | one is open: take it over |
| 0 | close it, asking for a key first if it has been written to |
| -1 | close it without asking |

**Pending and active.** Opening a command window only makes it *pending*
(5.30's `cf_pending`): the Wimp sits on WrchV and nothing appears until the
first character is written. Then it becomes *active*: the "command" template
window is shown and the console writes inside it while the compositor stops.
A command that prints nothing never shows one.

**Changed: programs started from the desktop get a task window.** A program
started by Wimp_StartTask (*WimpTask, Filer_Run, an Obey file, a `!Run`)
whose first output is text is moved, with everything it has started, onto
a terminal of its own and given a task window, so the desktop does not stop
(Andy's ruling of 17/11/2026, `c/command` header). A program that wants the
whole screen (a mode change, screen VDU codes) keeps the 5.30 window.
Programs that call Wimp_CommandWindow themselves, and a task printing after
its Wimp_CloseDown, keep the 5.30 window.

**Owners.** On RISC OS 5.30 there is only ever one program in the command
window. Here several may be (up to 8 owner entries); the window goes when
the last of them ends (`c/command`, `owners`, `OWNERS`).

**The keyboard rule.** The command window holds the console's keyboard when
it is active (or being opened), or when it is pending for an owner that is
not on a terminal of its own, was not started by Wimp_StartTask, and is
not a *cover* (`wimp_command_window_keyboard`). A cover is the pending
window Wimp_CloseDown leaves for a program that leaves the desktop and goes
on running; **a cover never holds the keyboard**, so the desktop keeps
taking typing until the program actually prints
(`c/command`, comment at the cover entry, 05/12/2026).

**Errors while a command window is up.** A Wimp_ReportError goes into the
window as text only if it comes from a program the window is for (or the
thread that opened it); anyone else's error is a box
(`wimp_command_window_callers`). On RISC OS 5.30 every error goes into the
window.

### OS_ChangedBox reason 3 (new)

The VDU driver's OS_ChangedBox gains a reason so that code which writes to
the screen without going through the VDU can add what it wrote to the
changed box.

| | |
|---|---|
| SWI | OS_ChangedBox (&5A), passed to VduV and handled by the VDU driver module |
| On entry | R0 = 3; R1 left, R2 bottom, R3 right, R4 top, in pixels, y upwards, inclusive |
| On exit | R0 the box's previous on/off state; R1 pointer to the five-word block (flag, left, bottom, right, top) |
| Effect | If the box is on and the box given is not empty, it is merged into the changed box; otherwise nothing |
| Errors | as other reasons (no VDU driver ready) |
| Use | The caller should hold the VDU's lock, as the Wimp's page copy does |

Reasons 0, 1, 2 and -1 are unchanged. Source:
`Sources/Video/Render/VDU/c/modes`, `vdu_changed_box`; the caller is
`Sources/Desktop/Wimp/c/pages`, `job_note_changed`. *TaskInfo -counts
reports how many notes were made, refused and empty (`c/wimp`).

## SWI calls

Only the calls whose behaviour differs are listed. All other Wimp SWIs are
**unchanged** in meaning (see the RISC OS 5.30 PRM), subject to the
pre-emption notes above. Every Wimp SWI runs under the Wimp's lock and may
be called from any thread of a task except as stated.

### Wimp_Initialise (&400C0): changed

| | |
|---|---|
| On entry | R0 last Wimp version known × 100, **bit 31 set to ask for cooperative scheduling** (native tasks only); R1 "TASK" (&4B534154) for a new-style task; R2 pointer to the task name; R3 pointer to the message list (version 284 or later), 0 or -1 for all |
| On exit | R0 the Wimp's version (588); R1 the task handle (new-style tasks) |
| Notes | A task whose ABI is not 64 (any translated program) is always cooperative. The version is checked as RISC OS 5.30 does (200 or more with "TASK") and does not choose the scheduling model. |
| Source | `c/wimp`, `W_Initialise`; `WIMP_COOPERATIVE`, `WIMP_VERSION` |

### Wimp_Poll (&400C7), Wimp_PollIdle (&400E1): changed

Behave as RISC OS 5.30's but wait (see "Waiting" above). Callable only from
the thread that called Wimp_Initialise. New reason code 64, Surface_Event,
is never masked and is sent only to a task with a surface or a surface
buffer: see [chapter 4](04-Surfaces.md). Source: `c/wimp`, poll.

### Wimp_ReadSysInfo (&400F2): changed

Reasons implemented: 0, 1, 2, 3, 5, 7, 8, 10, 20, 28 and 64. Any other
reason gives error &1C4 "Wimp: that call is not in this Window Manager
yet". Source: `c/wimp`, `W_ReadSysInfo`.

**Reason 20: the tasks (new).** RISC OS 5.30's task manager reads the
Wimp's workspace; here it cannot, so it asks.

| | |
|---|---|
| On entry | R0 = 20; R1 index (0 first) |
| On exit | R0 = 0 if past the end, else 1; R2 task handle; R3 pointer to its name; R4 its slot size; R5 flags; R6 the control character the name ended with; R7 the OS task id of its program; R8 uid to show, or -1 |
| R5 flags | bit 0 cooperative; bit 1 translated code; bit 2 has called Wimp_Poll; bit 3 26-bit code (with bit 1); bit 4 R8 is valid |
| R8 | set by Wimp_Extend 65,8 (SetTaskUser), for programs that serve other accounts |
| Source | `c/wimp`, `case 20` |

**Reason 64: the theme (new).**

| | |
|---|---|
| On entry | R0 = 64 |
| On exit | R0 flags: bit 0 Modern; bit 1 dark; bit 2 Modern menus and icon bar panel translucent. R1 accent colour, R2 frame colour, both &BBGGRR00 |
| Errors | An older Wimp gives an error: treat that as Classic |
| Source | `c/wimp`, `case 64`; `c/theme` |

Reason 28 returns the 3D flags as *WimpVisualFlags last set them
(`c/tiling`). Reason 10 builds RISC OS 5.30's icon bar chains on demand in
memory below 4 GB so that a 32-bit program can follow them (`c/window`,
`wimp_iconbar_info`).

### Wimp_Extend (&400FB): changed

R0 is the reason. Reasons not in this table give error &1C4.

| R0 | Status | What | Source |
|---|---|---|---|
| 6 to 10 | Unchanged | Window tree: parent, front child, back child, sibling behind, sibling in front. R1 window in, R1 result out | `c/wimp`, `wimp_win_extend_tree` |
| 11 | Changed | Furniture sizes (below) | `c/window`, `wimp_border_info` |
| 13 | Unchanged | Sprite suffix for this mode: R1 buffer (may be 0); out R0 pointer to the suffix ("22" or "") | `c/wimp`, `case 13` |
| 14 | Changed | An icon's validation string: R1 window, R2 icon, R3 buffer, R4 size; out R4 bytes left (negative: more needed; 0: no string), R0 = 14. Another task's string is read from the copy the Wimp keeps | `c/wimp`, `case 14` |
| 64 | New | The lock screen | `c/screenlock` |
| 65 | New | Surfaces: see [chapter 4](04-Surfaces.md) | `c/surface` |
| 66 | New | Desktops and snapping: see [chapter 3](03-Desktops.md) | `c/desks` |
| 67 | New | Icon bar status item: see [chapter 2](02-Themes.md) | `c/window`, `wimp_iconbar_set_status` |
| 68 | New | Window switcher and minimise: see [chapter 3](03-Desktops.md) | `c/switch` |

Every other RISC OS 5.30 reason (those that hand out the Wimp's own
workspace or jump table) is refused by name rather than answered wrongly.

#### Wimp_Extend 11: furniture sizes (changed)

The 25-word block of RISC OS 5.30 (word 0 the window or 0; 1 to 4 the
borders; 5 back; 6 close; 7 and 9 title gaps; 8 title; 10 iconise; 11 and 12
toggle size; 13 to 17 the vertical bar; 18 and 19 adjust size; 20 to 24 the
horizontal bar). Differences:

- Every width is the tool sprite's as this Wimp measures it.
- The scroll bars' gaps (13, 17, 20, 24) are 0: the bars run the whole side.
- The iconise button is counted where this Wimp draws one (a moveable
  window while it is configured, or always in Modern unless
  `*WimpTheme -NoIconise`).
- **Modern, word 0 = 0** (the Filer's question for its title-bar tools): word
  10 is raised so that back + close + iconise + 24 equals what the Modern
  title bar keeps free of the title (`wimp_frame_title_furniture`, `c/frame`),
  since Modern's buttons are not the tool sprites side by side.
- A `WF2_NOBORDER` window's border words are 0.

#### Wimp_Extend 64: the lock screen (new)

| | |
|---|---|
| On entry | R0 = 64; R1 = 0 read, 1 lock, 2 unlock; for R1 = 1, R2 the OS task id of the lock screen program (root callers only), or 0 |
| On exit | R0 bit 0 locked, bit 1 a lock screen task is set; R1 that task's id |
| Errors | R1 > 2: &1C4. Unlock from a caller that is neither the lock screen task nor root: &298 "Illegal task handle" |
| Notes | While locked, only the lock screen's windows are shown and take input |
| Source | `c/screenlock`, `wimp_screenlock_swi` |

## Service calls

The Wimp issues and receives RISC OS 5.30's services. In addition it acts
on these RiscOS-64 services (`cmhg/WimpHdr`, `c/wimp`, `wimp_service`):

| Service | Number | What the Wimp does |
|---|---|---|
| Service_ProcessEnded | &81C42 | Notes that a task's program ended; the task is closed down at the next poll (never under the service, to avoid a lock-order deadlock) |
| Service_DisplayStatus | (5.30 number) | Reasons 2, 3 and 129 with a display: the canvas is read again at the next poll |
| Service_FontsChanged | &6E | If the desktop font was missing, it is looked for again at the next poll |

## * Commands

RISC OS 5.30's commands and *Configure keywords from WimpFlags to
WimpClickSubmenu (WimpFlags, WimpFont, WimpDragDelay, WimpDragMove,
WimpDoubleClickDelay, WimpDoubleClickMove, WimpAutoMenuDelay, WimpMenuDragDelay,
WimpIconBarSpeed, WimpIconBarAcceleration, WimpIconBarLayout, WimpSpritePrecedence,
WimpButtonType, WimpIconiseButton, WimpAutoFrontIconBar, WimpAutoFrontDelay,
WimpAutoScrollDelay, WimpClickSubmenu) are **unchanged**. *IconSprites, *ToolSprites, *WimpTask,
*WimpPalette, *WimpVisualFlags and *WimpMode are as 5.30's (*WimpMode
accepts a mode string through OS_ScreenMode 13). Changed and new:

| Command | Status | Summary |
|---|---|---|
| *WimpSlot | Changed | -min fails only if there is less memory than that; the slot is kept for the program the task runs next, as each program has its own address space (`c/wimp`, `wimp_slot_command`) |
| *TaskInfo [-counts\|-heap\|-heapwatch\|-noheapwatch] | New | Lists tasks and their windows; -counts puts the compositor's counts in Wimp$Composites; -heap checks the buffer heap into Wimp$HeapCheck |
| *WimpDrag [Solid\|Outline] | New | Solid or outline window drags |
| *WimpTheme | New | See [chapter 2](02-Themes.md) |
| *WimpEffects | New | See [chapter 2](02-Themes.md) |
| *WimpCompose [CPU\|Auto] [Check ...] [Windows ...] [Engine Mali\|Default] [Frame ...] [Present ...] [Pace On\|Off] | New | How the desktop is composited: CPU only, or with the GPU's 2D engine where exact. Pace (on at the start): at most one frame each frame interval where no vblank paces them, the first change after a still screen at once. The boot argument `nogpucomp` starts at CPU |
| *WimpPlanes | New | Windows shown as hardware planes by the display's scaler: On, Off, Verify, Probe, Check, Surfaces, Covering, Measure |
| *WimpSurfaces | New | Surface switches: Viewports, Translucent, Check, YUV, YUVPlane |
| *WimpDesktops, *WimpDesktop | New | See [chapter 3](03-Desktops.md) |
| *WimpMotion [Reduce On\|Off] [Corner On\|Off] [Overview] | New | The Modern look's motion (windows growing and shrinking, menus fading, snapped windows sliding, the window overview). Reduce On turns all of it off, with every animation that asks `Wimp$ReduceMotion`; Corner sets whether the top-left corner shows the overview; Overview shows it (Win+Tab does the same). Configure's Theme page sets them |
| *WimpIconBar [-Panel\|-Strip] [-Size Small\|Medium\|Large] [-Wide\|-Fit] [-Frosted\|-Solid] [-Names\|-NoNames] [-AutoHide\|-NoAutoHide] [-Clock ...] [-24Hour\|-12Hour] [-DateShort\|-DateDMY\|-DateYMD\|-DateMDY] [-Status\|-NoStatus] [-Hide\|-Show <task> <sprite>] [-ShowAll] | New | The icon bar's own settings (`Doc/Plans/IconBarPage`); with no arguments lists them and the hidden icons. Configure's Icon bar page sets them; the panel clock's 12- or 24-hour time and its date's form (Thu 17 Dec, 17/12/2026, 2026-12-17, 12/17/2026) are set by the Time and date page |
| *WimpSession [-Show <n>\|-Start <n> <command>] | New | Lists the login sessions the Wimp knows and which is shown. -Show and -Start are root's, for testing: the Users module switches sessions (volume 1, chapter 14) |
| *WimpSeat [-Create <w> <h>\|-Attach <seat> <session>\|-Input ...\|-Click ...\|-Save <seat> <file>\|-Destroy <seat>] | New | Lists the remote seats the Wimp serves (`Doc/Plans/RDPServer` 5.2); the switches, root's for testing, make it a seat driver |

Full syntax and help text: `Sources/Desktop/Wimp/cmhg/WimpHdr`.

## System variables

| Variable | Set by | Meaning | Source |
|---|---|---|---|
| WindowManager$Path | Wimp at initialisation, if unset | `Resources:$.Resources.Wimp.` | `c/wimp`, `wimp_init` |
| Wimp$IconTheme | Wimp at initialisation, if unset | `Raspberry.`, the icon theme directory prefix (5.30's mechanism) | `c/wimp`; `c/sprites` |
| Wimp$Theme | *WimpTheme | `Classic`, `Modern` or `ModernDark` | `c/theme` |
| Wimp$Font, Wimp$FontSize, Wimp$FontWidth | the boot sequence; Desktop module sets defaults | the desktop font, in sixteenths of a point (as 5.30) | `c/tools`; `Sources/Desktop/Desktop/c/module` |
| Wimp$SmoothScaling | *WimpEffects Smooth | `1` or `0` | `c/effects` |
| Wimp$Composites | *TaskInfo -counts | the compositor's counts | `c/wimp` |
| Wimp$HeapCheck | *TaskInfo -heap | the heap check's result | `c/wimp` |

## Application notes

- Call Wimp_Poll only from the thread that called Wimp_Initialise. Other
  threads may make any other Wimp call for the task.
- Do not rely on other tasks being stopped while you run: they are not.
  Shared state between your threads needs your own locking.
- To wake your task from a module or another thread, set your poll word and
  `Wimp_SendMessage 13` to the task; do not rely on Pollword_NonZero being
  generated by the Wimp.
- A native program that really needs RISC OS 5.30's cooperative behaviour
  sets bit 31 of R0 in Wimp_Initialise. Nothing else chooses it.

## Related

- [Themes, the Modern panel and effects](02-Themes.md)
- [Desktops, snapping and the window switcher](03-Desktops.md)
- [Surfaces](04-Surfaces.md)
- `Doc/Interface/Desktop` (design notes; the code above takes precedence)
