# 3. Tasks and processes

## Introduction

On RISC OS 5.30 there is one application at a time in the single application slot,
and the Wimp swaps slots between desktop tasks. On RiscOS-64 every program is a
**task**: a program running in a process of its own, with its own address space,
its own threads, its own environment handlers and a numeric id. Any number run at
once, on any CPU.

This chapter describes how tasks start, replace one another, wait for each other,
are grouped, and are stopped. The SWI is OS_Process (&81); its full entry is in
[chapter 11](11-SWIs-New.md#os_process-swi-81).

## Overview

- A task is known by its **id**, as `*Tasks` lists it. The kernel and its own threads
  are task 0.
- A program is started in one of three ways (OS_Process 1, R2; FileSwitch's `*Run`
  goes through OS_Process 0, which takes the way the kernel asked for):

  | How | Name | Behaviour |
  |---|---|---|
  | 0 | As the caller | From the kernel (the `*` prompt, the boot file): waited for, as a shell waits; it has the console until it ends. From a program: the new program **takes the caller's place**: it keeps the caller's id, parent, group, session and interval timers, and the caller ends as the SWI returns. This is RISC OS's "a new application replaces the current one", and POSIX's exec. |
  | 1 | Waited for | A sub-program: the caller waits, and gets its return code in R0. |
  | 2 | In the background | Runs alongside the caller; the caller gets its id at once. |

- Only a task's **parent** may wait for it; a task whose parent has gone has nobody to
  wait for it. Any task may be stopped, subject to the permission rules below.
- Tasks are in **groups**, and groups in **sessions**, as POSIX has them. The kernel and
  the `*` prompt are session 0, group 0. The console's **foreground** is one group of
  session 0: only it reads the keyboard and sees Escape.
- A task's **ABI** is 64 (native), 32 or 26 (translated); the translator sets it as it
  starts a program, and the Wimp reads it to decide cooperative or pre-emptive
  (chapter 6).

```mermaid
stateDiagram-v2
    [*] --> running: OS_Process 0 / 1 / 2, Fork
    running --> waiting: a thread blocks (state 1)
    waiting --> running
    running --> stopped: SIGSTOP, SIGTSTP, SIGTTIN, SIGTTOU, *Stop
    stopped --> running: SIGCONT, *Bg, *Fg
    running --> ended: OS_Exit, last thread exits, unhandled error or fault, *Kill
    stopped --> ended: *Kill (a stopped task is continued so it can act)
    ended --> [*]: told to its parent by OS_Process 2 (Wait), or nobody waits
```

The states are those OS_Process 4 (Enumerate) gives: 0 running, 1 waiting, 2 ended,
3 stopped.

## Technical details

### Starting a program

Source: `Sources/Kernel/c/osprocess`, `Sources/Kernel/c/process` (`process_start_line`
and the code around "In its caller's place").

- **OS_Process 1 (Start)** takes a command line (program name, then arguments, as for
  `*Run`), runs it through FileSwitch, and starts the program it names. R3 may give a
  new environment (strings, each ending with 0, then an empty one); R4 may give a
  24-byte or 40-byte attributes block, modelled on `posix_spawn`:

  | Offset | Field |
  |---|---|
  | +0 | Flags: bit 0 put it in group +4 (or a new group of its own if +4 is 0); bit 1 a new session and group of its own; bit 2 its first thread's signal mask is +8; bit 3 the signals in +16 go back to their defaults; bit 4 nobody will wait for it; bit 5 argv[0] is the string at +24; bit 6 argv is the array at +32; bit 7 (privileged callers only) root's ids rather than the console's |
  | +4 | Group |
  | +8 | Signal mask (64 bits, bit n-1 for signal n) |
  | +16 | Signals to reset to their defaults |
  | +24 | With bit 5: pointer to argv[0] (at most 1023 characters) |
  | +32 | With bit 6: pointer to argv's pointers, ended by a null one (at most 8192 strings, 64 KB in all) |

  The command line is still what OS_GetEnv gives, whatever argv says.
- **OS_Process 0 (RunELF)** is FileSwitch's: it runs an ELF file already found, for
  modules only (&452 from a program). How it starts, and with what environment, are
  what the kernel asked FileSwitch for on the calling thread (OS_Process 6 reads this);
  otherwise it runs as the caller.
- **Translated programs.** A file that is not an AArch64 ELF goes to whatever runs it
  (an Absolute through the translator); see volume 2.

### Chaining: taking the caller's place

When a program started "as the caller" replaces its caller (`c/process`, "chain"):

- the new task keeps the caller's **id**, parent, background and detached flags,
  group, session, interval timers and accumulated children's CPU time;
- the caller's redirection (`{ > file }`) passes to the new program;
- signals the caller ignored stay ignored, handled ones go back to their defaults, and
  signals pending for the task stay pending (`signal_inherit`);
- the caller's children become the successor's, so `wait()` after a chain still finds
  them;
- the ABI starts at 64 again, until the translator sets it.

A program started as the caller *from the kernel* is waited for instead, because the
kernel has no place to give up.

**Obey files.** While an Obey file running on a thread still has a line after the one
being run, a program that line starts "as the caller" is waited for rather than taking
the task's place, so the file goes on when the program ends. The Obey module tells the
kernel through OS_Process 13 (CarryOn): 1 before running a line that is not its last,
0 afterwards. This is RISC OS 5.30's Obey exit handler, in kernel form.

### Fork

OS_Process 11 (Fork) copies the calling task, as POSIX's `fork`. The child has the
same memory (copy-on-write: every page read-only in both until one writes), the same
open files, current directory, signal actions, group and session, and carries on
where the call was made; R0 is the child's id in the parent and 0 in the child. Only
the calling thread is copied. With no kernel stack left for the child, the error is
&466 NoThreads (EAGAIN).

### Waiting

OS_Process 2 (Wait) waits for news of a task this one started: R1 a task, 0 any, or a
negative value for any in group -R1. Flag bits in R2 say whether to wait at all
(bit 0), whether stops (bit 1) and continuations (bit 2) are news, whether to leave
the task to be told again (bit 3), and whether to return status only (bit 4).
It returns the task's id, return code, POSIX status (Linux's encoding) and CPU time.
The error a task ended with is returned unless bit 4 is set. Wait is a cancellation
point (chapter 4).

### Groups, sessions and the foreground

- OS_Process 7 (SetGroup) and 8 (ReadGroup) are `setpgid` and `getpgid`/`getsid`.
- OS_Process 9 (NewSession) is `setsid`.
- OS_Process 10 (Foreground) reads or sets the console's foreground group
  (`tcgetpgrp`/`tcsetpgrp`); group 0 is the `*` prompt.
- A task outside the foreground group that reads the keyboard (OS_ReadC, OS_ReadLine)
  is sent SIGTTIN, which stops it until `*Fg` brings it forward; if it blocks or
  ignores SIGTTIN it gets error &46C NotForeground (`Sources/Kernel/SWIs`, &04).

### Users and permissions

Every task has real, effective and saved user and group ids and up to 32
supplementary groups (OS_Process 20 to 23). Tasks the kernel starts are root (0).
Start, Fork and chain keep the caller's ids. One task may signal another
(OS_Process 3, OS_Signal 3) if it is root, if its real or effective user id is the
other's real or saved id, or for SIGCONT within one session.

### Resource limits and accounting

- OS_Process 17 (Limits) is `getrlimit`/`setrlimit`, numbered as Linux's. The kernel
  enforces RLIMIT_NOFILE (soft 1024, hard 4096 to start; at most 1048576), RLIMIT_AS
  against what OS_VM has reserved, and RLIMIT_RTPRIO (0 to start) for non-root tasks
  setting real-time scheduling; the rest are kept for the task to read.
- OS_Process 16 (Usage) gives where every CPU's time has gone and each task's time,
  threads and memory, measured with the generic timer at each switch.
- OS_Process 24 (Describe) gives what Linux's `/proc/<pid>` shows (records in
  `Sources/Lib/KernelLib/h/procdesc`).

### Ending

A task ends whole, every thread, on OS_Exit, an error or fault it does not handle,
the last thread's OS_Thread 1, or `*Kill`. A task that is ending is visible to module
code through OS_Signal 9 (Stopping), so that long work done on its behalf can give up
with "Interrupted" (chapter 7). When every thread is out of every SWI and module the
kernel issues Service_ProcessEnded.

### Escape

Escape is RISC OS's escape condition unless the task has asked for it as SIGINT
(OS_Signal 8, which CLib does) or has a SIGINT handler of its own. In that case, on
the way out of any SWI, a pending escape on the task's terminal is taken and SIGINT is
sent to the task's group, if that group is the terminal's foreground
(`Sources/Kernel/c/process`, near `signal_escape_is_sigint`). See chapter 7.

## Service calls

| Service | When |
|---|---|
| Service_ProcessEnded (&81C42) | A task has ended and all its threads have left the kernel: R2 the task's id, R3 its error or 0 (`Sources/Kernel/c/process`; number in `Sources/Lib/KernelLib/h/services`). RiscOS-64's own |
| Service_NewApplication (&2A) | As RISC OS 5.30, before a new application takes over (`Sources/Kernel/c/process`, `c/environment`) |

## SWI calls

| SWI | Reasons | Notes |
|---|---|---|
| OS_Process (&81) | 0 RunELF, 1 Start, 2 Wait, 3 Kill, 4 Enumerate, 5 Identify, 6 ReadLaunch, 7 SetGroup, 8 ReadGroup, 9 NewSession, 10 Foreground, 11 Fork, 12 CopyBetween, 13 CarryOn, 14 ABI, 15 MayWait, 16 Usage, 17 Limits, 18 Holding, 20 ReadIds, 21 SetIds, 22 SetGroups, 23 SetTaskIds, 24 Describe | All SAFE, interrupts on. [Full entry](11-SWIs-New.md#os_process-swi-81) |
| OS_Exit (&11), OS_ExitAndDie (&50) | | End the calling task |
| OS_GetEnv (&10), OS_ChangeEnvironment (&40) | | Per task |

Reason 12 (CopyBetween) is for modules: it moves bytes between two tasks' memory, and
is what Wimp_TransferBlock is made of. Reason 15 (MayWait) tells a module whether the
calling thread may wait (0 on the timer threads, the legacy interrupt threads and a
thread holding a lock another task may want); reason 18 (Holding) is how a module
declares such a lock (chapter 5).

## * Commands

All are the kernel's (`Sources/Kernel/c/commands`, `c/taskcommands`).

| Command | Syntax | Effect |
|---|---|---|
| `*Tasks` | `*Tasks` | Lists every task: id, name, state, CPU, memory, group, parent |
| `*Spawn` | `*Spawn <program> [<parameters>]` | Runs a program in the background and says its number. The same as `<program> { & }` |
| `<command> { & }` | | At the end of any command line, runs the line in the background: a task whose first thread runs the line and ends; a program the line runs chains over that task. `{ & }` was not valid redirection, so no existing command line changes meaning (`Sources/Kernel/c/cli`, `without_background`) |
| `*Kill` | `*Kill [-Force \| -<signal>] <task>` | Without an option: SIGTERM, which a task with its own error handler receives as error &454 "Stopped by *Kill" (it may tidy up). `-Force`: SIGKILL, ending it at once. `-<signal>`: that signal, by name or number. A stopped task is continued so that it can act |
| `*Stop` | `*Stop <task>` | SIGSTOP |
| `*Bg` | `*Bg <task>` | SIGCONT: the task carries on in the background |
| `*Fg` | `*Fg <task>` | Brings the task to the foreground (it reads the keyboard and sees Escape), continues it, and waits for it |
| `*Wait` | `*Wait [<task>]` | Waits for one task started from here, or all of them, and says how each ended; Sys$ReturnCode is the last one's |

RISC OS's `*Continue` remains the Debugger's (carrying on after a breakpoint), which
is why continuing a stopped task is `*Bg` or `*Fg`.

## Programmer notes

- A desktop task started with Wimp_StartTask is started through `Spawn <command>`, a
  background task; the boot sequence's tasks use attribute bit 4 so that `*Wait` at
  the prompt does not wait for tasks that never end.
- A module doing a task's work must not assume the task stays alive: check OS_Signal 9
  between pieces of long work.
- A module that reads another task's memory uses OS_Process 12, never a pointer
  across address spaces: application space is per task. The shared space (module
  area, RMA, dynamic areas) is the same in every task.

## Related

- [Chapter 4: threads](04-Threads.md), [chapter 7: signals](07-Signals.md),
  [chapter 8: memory](08-Memory.md).
- `Doc/Interface/Programs` (design), `Sources/Kernel/h/process`.
