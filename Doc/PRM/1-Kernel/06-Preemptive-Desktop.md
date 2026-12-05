# 6. The pre-emptive desktop, as the kernel sees it

## Introduction

On RISC OS 5.30 the desktop is cooperative: a task runs until it calls Wimp_Poll, and
nothing else runs meanwhile. On RiscOS-64 native desktop tasks are **pre-emptive**:
each runs on its own threads in its own task, on any CPU, and Wimp_Poll waits for
something to happen to the calling task without handing the machine to anyone.
Translated 26-bit and 32-bit tasks are **cooperative** among themselves, as they
were written to expect. This chapter gives the kernel's part and what the Window
Manager guarantees; volume 3 describes the Wimp itself.

## Overview

| Task | Model | Decided by |
|---|---|---|
| Native AArch64 task (ABI 64) | Pre-emptive | Its ABI, read at Wimp_Initialise |
| Native task that sets bit 31 of Wimp_Initialise's R0 | Cooperative | Its own request (`WIMP_COOPERATIVE`) |
| Translated 32-bit task (ABI 32) | Cooperative | Its ABI, which the translator sets as the program starts |
| Translated 26-bit task (ABI 26) | Cooperative | Likewise |

The ABI is OS_Process 14's (Linux's "personality"): 64, 32 or 26. Wimp_Initialise's
version number keeps its RISC OS meaning (which features the task understands) and
does **not** select the model, so a 32-bit source rebuilt for AArch64 gets the
pre-emptive model without asking (`Doc/Interface/Desktop`, rules 1 and 2;
`Sources/Desktop/Wimp/c/wimp`, `caller_abi` and Wimp_Initialise).

## Technical details

### What makes pre-emption possible

- **No task draws on the screen.** A task draws into its window's own buffer and the
  Wimp composites (`Doc/Interface/Desktop`, rule 4). Two tasks redrawing at once on two
  CPUs therefore cannot corrupt each other's output.
- **The Wimp is SMP-safe.** It takes one lock of its own for the length of each SWI,
  and lets go of it while Wimp_Poll waits, "because a wait that held it would be a
  cooperative desktop with extra steps" (`Sources/Desktop/Wimp/c/wimp`, header).
- **One Wimp, two modes.** Cooperative is a mode of the one Window Manager: one window
  stack, one icon bar, one pointer. A cooperative task is one whose polls and redraws
  the Wimp serialises.

### What the Wimp guarantees

To a **pre-emptive** task:

- Wimp_Poll returns when the task has something to be given (an event queued, a window
  to redraw, a null event due), and other tasks run on regardless of how long this one
  thinks between polls.
- The task's SWIs to the Wimp are atomic with respect to other tasks' (the Wimp's
  lock).
- Being stopped from the task manager or the Escape-Break watchdog is Wimp_CloseDown
  of the task; a pre-emptive task holds nobody up, and finds it has gone at its next
  call to the Wimp (`Sources/Desktop/Wimp/c/watchdog`).

To **cooperative** tasks:

- **One turn.** At most one cooperative task runs its own code between polls at a time;
  the others wait in a queue for the turn. A cooperative task takes the turn only when
  it has something to be given (`coop_take`, `wimp_coop_*` in
  `Sources/Desktop/Wimp/c/wimp`). Pre-emptive tasks are not part of the turn and run
  throughout.
- **The order of messages and redraws** among cooperative tasks is what RISC OS 5.30
  gives, because the turn passes only at a poll.
- **A stuck task is noticed.** The holder of the turn is taken as stuck once it has run
  its own code without polling for 5.30's hourglass delay (`HOURGLASS_DELAY`, 100
  centiseconds); a cooperative task waiting for its error box's answer gives up the
  turn so the others run, and is taken as stuck after the same delay. The Escape-Break
  watchdog's "current task" is the cooperative task holding the turn.
- **Ending.** Stopping a cooperative task ends the program at once (OS_Process 3), as
  RISC OS 5.30's OS_Exit of the current task does.

To **everyone**:

- Error boxes are the Wimp's own window, drawn by the compositor, so a task that is
  stuck or holds the cooperative turn cannot stop one appearing or being answered.
- The keyboard belongs to the console's foreground group (chapter 3); the Wimp reads it
  only on behalf of a task that holds the foreground, so a desktop task started in the
  background is not stopped with SIGTTIN the first time somebody polls
  (`Sources/Desktop/Wimp/c/wimp`, "the desktop's process group").

### The kernel's part

- **OS_Process 14 (ABI)** is how the translator says a task's code is 32-bit or 26-bit,
  and how the Wimp and the task manager read it.
- **OS_Process 15 (MayWait)** tells the Wimp a caller may not wait for a person: on the
  callback thread or a timer thread it shows the error box and does not wait for the
  answer.
- **OS_Process 18 (Holding)** is how the Wimp declares it holds its own lock across
  calls that reach other modules, so that the translator's host defers rather than
  deadlocks (chapter 5, rule 3).
- **OS_Process 12 (CopyBetween)** is Wimp_TransferBlock: every task has its own
  application space, so the Wimp copies between them through the kernel.
- **Futexes in the shared space** let kernel code end a Wimp_Poll wait from a ticker
  (`futex_wake_shared`, chapter 4).

## Service calls

None from the kernel; see volume 3 for the Wimp's.

## SWI calls

| SWI | Relevance |
|---|---|
| OS_Process 12, 14, 15, 18 | As above |
| Wimp_Initialise | R0 bit 31: a native task asks for the cooperative model (volume 3) |

## Programmer notes

- Do not rely on nothing else running between your polls. Shared state between tasks
  (files, system variables, dynamic areas) may change at any time.
- Do not set Wimp_Initialise R0 bit 31 to make a port work; fix the shared-state
  assumption instead. It exists for programs that genuinely need the old model.
- A native task may use threads of its own (OS_Thread) beside its Wimp_Poll loop.

## Related

- Volume 3, the desktop. `Doc/Interface/Desktop` ("The rules").
- Volume 2, for how the translator sets the ABI.
