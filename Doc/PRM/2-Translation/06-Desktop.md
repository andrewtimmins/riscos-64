# 6. The desktop

## Introduction

The Window Manager of RiscOS-64 is pre-emptive: a native task's
Wimp_Poll waits for that task's own events and does not hand the machine
to anyone (`Sources/Desktop/Wimp/c/wimp`). 26-bit and 32-bit desktop
programs were written for a desktop where nothing else runs between one
Wimp_Poll and the next, so **every translated task is cooperative**, and
nothing else decides it (`Doc/Interface/Desktop`, rule 1).

## Overview

- The Translator sets the task's ABI to 32 (or 26) with OS_Process 14 as
  the program starts (chapter 4).
- At Wimp_Initialise the Wimp reads the caller's ABI; any ABI other than
  64 makes the task cooperative (`c/wimp`, `caller_abi`; the
  Wimp_Initialise handler: `translated = abi != 64`,
  `cooperative = flag || translated`). Nothing is added to the program's
  registers; the version number in R0 keeps its RISC OS 5.30 meaning
  (rule 2).
- Cooperative is a mode of the one Wimp (rule 3): one window stack, one
  icon bar, one pointer. Cooperative tasks share a **turn**: a token held
  from the moment Wimp_Poll gives a cooperative task an event until it
  calls Wimp_Poll again (`c/wimp`, `coop_holder`, `coop_hold`,
  `coop_release`). Pre-emptive tasks never look at it and keep running
  meanwhile.
- The Task Manager shows "[32]" or "[26]" from the same ABI;
  Wimp_ReadSysInfo 20's R5 bit 1 marks a translated task and bit 3 a
  26-bit one; TaskManager_EnumerateTasks' flags bits 3 and 4 the same
  (`Doc/Interface/Desktop`, rule 1). (These flag bits are as stated in
  the interface document; the 16-byte entries the bridge gives 32-bit
  callers carry only flags bits 0 and 1, chapter 4.)

### Why cooperative

A task that holds the turn runs outside every lock of the Wimp's for as
long as it likes. What 32-bit code assumes and what the turn preserves
(`c/wimp`, "the cooperative half"):

- no other cooperative task runs between its Wimp_Poll calls, so its
  globals, its view of the screen, the caret and the message protocol
  behave as on 5.30;
- redraws, drags and message exchanges between cooperative tasks are
  serialised as they were.

Translating the Wimp itself would have fixed that model for everyone;
instead the Wimp is native C and only translated tasks pay for the
cooperative model (rule 6).

## Technical details

### Wimp_Poll bridging and filters

`Sources/Programmer/Translator/c/bridge`, `wimp_poll`, `call_filter`:

1. The block address in R1 is remembered for the filters.
2. The **pre-poll filter** (filter 0), if a 32-bit module registered one
   with Wimp_RegisterFilter, is called with R0 the mask and R1 the block;
   it may change the mask (5.30's `s.Wimp03`:340-342).
3. The native Wimp_Poll or Wimp_PollIdle is issued (the lock let go of).
4. The **post-poll filter** (filter 1) is called with R0 the reason and R1
   the block; it may change the reason or claim the event with -1, in
   which case the bridge polls again with the original registers (5.30's
   `s.Wimp07`:1270-1278, repollwimp).
5. After Wimp_StartTask returns, the post-poll filter is told with a null
   event whose claim is ignored, so a filter watching the current task
   sees the parent come back (`s.Wimp07`:1236-1265).

Filters are called as 5.30's CallFilter calls them: SVC mode, R2 the
task's handle, R12 the filter's workspace, holding the 32-bit world's
lock. Wimp_RegisterFilter from 32-bit code is kept in the shared area,
never given to the native Wimp (which would run the routine as AArch64
code); R1 = 0 restores the default; R0 6 or above gives &29E "Bad
parameter passed to Wimp in R0". Filters 2 to 5 (copy and rectangle
filters) are kept but **not called**. The Toolbox depends on filters 0 and
1 to track the current task.

### Messages

Messages go through the native Wimp unchanged: the message block is
32-bit words in the program's memory and the native Wimp reads and writes
it in place. 5.30's message protocol holds between cooperative tasks.
With pre-emptive tasks alongside, the Wimp does one thing 5.30 never
needed: while the task holding the turn has not polled for 5.30's
hourglass delay (100 cs) or a cooperative task has waited that long for
its error box's answer, cooperative tasks that cannot poll and have not
yet taken a broadcast are passed by, as 5.30 passes by a task that masks
the message, so a broadcast from a pre-emptive task (a Filer
double-click's DataOpen) is not held up behind a busy 32-bit program
(`Sources/Desktop/Wimp/c/task`, comment above line 1180;
`c/wimp`, `wimp_coop_stuck`, `wimp_coop_cannot_poll`).

### Wimp_Initialise and closing down

- The bridge lets go of the 32-bit world's lock for Wimp_Initialise: the
  Wimp holds a cooperative task there until it has the turn, and
  Toolbox_Initialise calls it from 32-bit module code holding the lock
  (`swi`, case Wimp_Initialise).
- The task handle returned in R1 is kept. If the program ends without
  Wimp_CloseDown (any exit, error, `*Kill`), the Translator issues
  Wimp_CloseDown with that handle and "TASK", as 32-bit RISC OS's Wimp
  exit handler did (`end_wimp_task`). Service_WimpCloseDown then reaches
  the 32-bit modules in that task's thread (the Toolbox frees the task's
  objects).

### Error boxes: Wimp_ReportError

Wimp_ReportError from 32-bit code goes to the native Wimp unchanged
(`Sources/Desktop/Wimp/c/errorbox`). When Quit is chosen in a "may have
gone wrong" box, the Wimp issues OS_Exit in the task's thread, as 5.30
does (`s.Wimp07`:2119-2121). That OS_Exit reaches the task's native exit
handler, which is the Translator's (`bridge_catch_faults`), and goes on to
the program's own 32-bit exit handler, as on 5.30 (`native_exit_entry`).

A cooperative task waiting in an error box gives up the turn as if it had
polled, so the other cooperative tasks run meanwhile (`c/wimp`,
`wimp_coop_pass`); on 5.30 the box is modal and nothing else runs.

### Command windows and task windows

A translated program started from the desktop that writes text is handled
by the native Wimp's Wimp_CommandWindow (`Sources/Desktop/Wimp/c/command`):

- 5.30's behaviour is kept for a program that wants the whole screen: a
  pending command window that appears at the first character, with the
  VDU text window inside it.
- **Changed from RISC OS 5.30** (Andy's ruling, 17/11/2026): a program the
  desktop started (Wimp_StartTask, `*WimpTask`, Filer_Run, an Obey file, a
  `!Run`) whose first output is text is moved, with everything it started,
  onto a terminal of its own and given a **task window**, so the desktop
  never goes. This applies to translated and native programs alike.

A 32-bit module's * command run by the host for a caller in a task window
prints in that task window (OS_Process 19, chapter 5).

### Drag boxes

Wimp_DragBox types 8 to 11 take user routines that the native Wimp
cannot call; the bridge passes the drag without them and the Wimp draws
its own dotted box (chapter 4).

### Screen access

A translated program sees the displayed bank at &0400_0000 (chapter 3).
A program that changes mode itself (VDU 22, OS_ScreenMode 0) stops the
compositor until the Wimp sets its mode back (`c/wimp`, `foreign`); this
is the native Wimp's behaviour for any task.

### A stuck translated task

A translated task in a tight loop never polls, so it keeps the turn from
every other cooperative task (pre-emptive tasks carry on). Ways to end
one (`ReadMe`, "Ending a stuck task"):

| Action | Effect | Source |
|--------|--------|--------|
| `*Kill <task>` | asks it, through its program's error handler, with "Stopped by *Kill" (&454); a program whose handler carries on, carries on | `c/bridge`, `killed`, `native_error_entry` |
| `*Kill -Force <task>` (OS_Process 3, bit 0) | ends it at once, wherever it is: spinning, waiting, or holding the area's lock (taken back by whoever wants it next); its Wimp task is closed down and its turn passed on | Kernel; `c/area`, `area_lock` |
| Task Manager: Task > Quit | RISC OS 5.30's Message_PreQuit then Message_Quit, which a stuck task never reads | `Sources/Desktop/Switcher` |
| Task Manager: Task > Stop | **New in RiscOS-64**: Wimp_CloseDown of that task by another, which for a cooperative task ends its program first (OS_Process 3, as `*Kill -Force`), since on 5.30 such a task would never be paged in again | `Sources/Desktop/Switcher/c/menus`; `Sources/Desktop/Wimp/c/wimp` (line 1686) |
| Task Manager: Restart 26/32-bit, or `*Translate -reset` | ends every translated task, then the host, each within 5 s; releases 32-bit vector claims and ResourceFS blocks; removes the modules without finalisation; empties the area; runs `*Translate -boot` | `c/host`, `host_reset`; `Switcher/c/menus`, `M_RESET32` |

A `*Kill` that reaches a task as it hands over to its successor (FileSwitch
running `*Translate`) is passed on to the successor (Kernel `c/process`,
`launch`). On `*Kill`, the Translator gives the task an empty SVC stack
before closing its Wimp task, since the kill may arrive in the middle of
32-bit code running in SVC mode (`killed`).

## Related

- `Doc/Interface/Desktop`: the rules, and "What pre-emption costs".
- The desktop volume, for the Wimp's interface.
