# 7. Signals, Escape and *Kill

## Introduction

RiscOS-64 gives programs POSIX signals, laid out exactly as Linux lays them out on
AArch64, so that a POSIX C library (musl, in CLib) takes them as they are. It keeps
RISC OS's own behaviour where RISC OS has some: Escape is the escape condition unless a
program asks otherwise, and `*Kill` reaches a program as an error it can catch. The SWI
is OS_Signal (&84); its full entry is in
[chapter 11](11-SWIs-New.md#os_signal-swi-84).

## Overview

- Signals are numbered 1 to 64 as Linux numbers them; 32 to 64 are real-time, queued,
  each with its value. A set is 64 bits, bit n-1 for signal n
  (`Sources/Kernel/h/signal`).
- Each **task** has an action for each signal and the signals pending for the task as a
  whole. Each **thread** has a mask, signals pending for it alone, and an alternate
  stack. Everything is under the task's lock.
- **Actions, `siginfo_t`, `stack_t` and the handler's frame are Linux's**: an action is
  Linux's `k_sigaction` (+0 handler: 0 default, 1 ignore; +8 flags SA_*; +16 restorer;
  +24 mask), and the frame is Linux's `rt_sigframe`.
- OS_Signal is for programs (&475 NotProgram otherwise), except reason 9 (Stopping),
  which modules call from any thread.

## Technical details

### How a signal is acted on

From `Sources/Kernel/h/signal` and `c/signal`:

- A signal is acted on **as it is sent**, where its action allows:
  - SIGKILL, and a signal whose default ends the task, end it at once, unless every
    thread blocks it;
  - a signal whose default stops the task (SIGSTOP, SIGTSTP, SIGTTIN, SIGTTOU) stops
    it; SIGCONT continues it;
  - an ignored signal goes.
- A signal with a **handler** waits for a thread that does not block it. That thread is
  woken from any wait, which returns "Interrupted" (&459) or is started again as the
  handler's SA_RESTART says, or interrupted if it is running.
- **Handlers run as the thread returns to its program** (`signal_deliver`), on a frame
  on its stack (or its alternate stack, with SA_ONSTACK) holding the registers,
  floating point, SIMD and mask to go back to. The handler returns through its
  **restorer**, which calls OS_Signal 7 (Return, `rt_sigreturn`). A handler without
  SA_RESTORER is refused (&47A NoRestorer). An alternate stack must be at least 5120
  bytes (&478).
- SIGKILL and SIGSTOP cannot be caught, blocked or ignored (&47D).

### The frame

`Sources/Kernel/c/sigframe` writes Linux's `rt_sigframe` a field at a time to the
program's stack: `siginfo_t` (128 bytes), then the `ucontext` (at +128) with its
`stack_t`, mask, and `mcontext` (fault address, X0 to X30, SP, PC, PSTATE), then the
records, in this order:

| Record | Magic | Size | Content |
|---|---|---|---|
| FPSIMD | `&46508001` | 528 | FPSR, FPCR, V0 to V31 (Linux's) |
| ESR | `&45535201` | 16 | The fault's ESR_EL1, for a signal a fault raised (Linux's `esr_context`) |
| Error | `&52455252` ("RERR") | 272 | RiscOS-64's own: the error block the interrupted SWI returned, when it is the thread's, so that the handler's own SWIs cannot overwrite the interrupted call's error |
| End | 0 | | |

OS_Signal 7 checks the frame (&47B BadFrame) and puts back the registers, floating
point, mask, alternate stack and the kept error block.

### Faults

A fault in a program (`Sources/Kernel/c/environment`, `process_fault`):

1. A debugger attached to the task (OS_Debug) sees it first and may deal with it.
2. If the program handles the fault's signal (SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP),
   the handler runs, with Linux's `si_code`.
3. Otherwise it is RISC OS's error, to the program's error handler, as it always was.
   The signal is remembered either way, so a task the fault ends reports it in its POSIX
   status.
4. A fault inside a SWI of the program's own (in the kernel, on its behalf) ends the
   task, with the fault's signal as its status.
5. The same fault taken again and again with nothing changed by its handler ends the
   task with that signal.

### Escape

RISC OS's escape condition is kept for every task that has not asked for anything
else. A task has Escape **as SIGINT** if it has asked with OS_Signal 8 (CLib asks for 1)
or has an action of its own for SIGINT. For such a task, on the way out of every SWI,
the kernel looks at its terminal (the console or a pseudo-terminal): if the escape
condition is set and the task's group is that terminal's foreground, the kernel takes
the escape and sends SIGINT to the group (`Sources/Kernel/c/process`, near
`signal_escape_is_sigint`). Ctrl-C in a task window therefore reaches the command in
that window and nothing else.

A task left with SIGINT's default ends through its **error handler** with error &11
"Escape", as Escape does on RISC OS, rather than silently.

The escape character is OS_Byte 220 (normally 27), with escape enabled by OS_Byte 229
= 0; the escape condition is reported by OS_ReadC and OS_ReadLine with C set and
acknowledged by OS_Byte 126 (`Sources/Kernel/h/input`).

### *Kill and SIGTERM

`*Kill <task>` sends SIGTERM. SIGTERM's default, for a task, goes through the task's
**error handler** as error &454 "Stopped by *Kill", which it may catch to tidy up, as
RISC OS's `*Kill` was; SIGKILL (`*Kill -Force`) ends it at once
(`signal_end_error`, `end_task` in `Sources/Kernel/c/signal`). A stopped task is
continued too, so that it can act. `*Kill -<signal> <task>` sends any signal by name or
number. Other signals that end a task give error &47E "Ended by signal n (name)".

### Long work in modules

A SWI that never returns cannot be reached by a kill. Module code doing long work on a
program's behalf calls **OS_Signal 9 (Stopping)** between pieces and gives up with
"Interrupted" (&459) when it returns 1 (the task is ending: SIGKILL, `*Kill`, its
exit), as Linux's `fatal_signal_pending`. A thread with no task is never ending.

### Inheritance

- Start and Fork: ignored signals stay ignored; Fork copies the actions.
- Chain (exec): handled signals go back to their defaults (the handlers are not in
  the new program), ignored ones stay ignored, and signals pending for the task stay
  pending; the Escape-as-SIGINT setting carries over (`signal_inherit`).
- OS_Process 1 attributes can set the first thread's mask and reset signals to their
  defaults (chapter 3).

## Service calls

None.

## SWI calls

| Reason | Name | Linux equivalent |
|---|---|---|
| 0 | Action | `sigaction` |
| 1 | Mask | `pthread_sigmask` |
| 2 | Pending | `sigpending` |
| 3 | Send | `kill`, `killpg`, `tgkill`, `tkill`, `raise`, `sigqueue` |
| 4 | Wait | `sigtimedwait` |
| 5 | Suspend | `sigsuspend` |
| 6 | AltStack | `sigaltstack` |
| 7 | Return | `rt_sigreturn` |
| 8 | Escape | RiscOS-64's own: Escape as SIGINT or as the escape condition |
| 9 | Stopping | RiscOS-64's own: whether the calling thread's task is ending |

[Full entry](11-SWIs-New.md#os_signal-swi-84).

## * Commands

`*Kill`, `*Stop`, `*Bg`, `*Fg`: see [chapter 3](03-Tasks.md#-commands).

## Application notes

- Native RISC OS programs that never call OS_Signal see RISC OS behaviour: Escape is the
  escape condition, `*Kill` is an error to their handler, faults go to their error
  handler.
- Programs linked with CLib get POSIX behaviour, because CLib asks for Escape as SIGINT
  and installs handlers with a restorer.

## Related

- [Chapter 3](03-Tasks.md), [chapter 4](04-Threads.md) (cancellation).
- `Doc/Interface/Programs` ("Signals").
