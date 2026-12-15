# 4. Threads, futexes, scheduling and time

## Introduction

The thread is the unit the RiscOS-64 scheduler runs. Every task has at least one;
the kernel has its own (the supervisor that runs the `*` prompt, each CPU's timer and
legacy interrupt threads, the callback thread, and others); and SMP-safe modules may
start worker threads. This chapter describes threads as programs and modules see
them, the futexes that synchronisation is built on, how the scheduler chooses what
runs, and the kernel's time model.

## Overview

| Facility | SWI | For |
|---|---|---|
| A program's threads | OS_Thread (&82) | Programs (EL0) only: &460 NotProgram otherwise |
| Waiting on a word of memory | OS_Futex (&83) | Programs; a thread with no task may only Wake a shared futex in the shared space |
| Clocks, sleeping and timers | OS_Clock (&85) | Programs (timers); reading and sleeping from anyone |
| A module's own threads | OS_Worker (&8D) | SMP-safe modules only (&4B8 otherwise) |
| RISC OS tickers | OS_CallAfter (&3B), OS_CallEvery (&3C), OS_RemoveTickerEvent (&3D) | Modules, as on RISC OS 5.30 |

```mermaid
stateDiagram-v2
    [*] --> READY: thread_create / OS_Thread 0
    READY --> RUNNING: chosen by schedule()
    RUNNING --> READY: tick (time slice), preempted, OS_Thread 5 Yield
    RUNNING --> SLEEPING: sched_sleep (until wake_at)
    RUNNING --> BLOCKED: sched_block (futex, mutex, RISC OS lock, task wait)
    SLEEPING --> READY: deadline passes (timer interrupt or tick)
    BLOCKED --> READY: sched_wake
    RUNNING --> DEAD: exit
    DEAD --> [*]: reaped by the next thread on its CPU
```

The states are `thread_state_t` in `Sources/Kernel/h/thread`. A futex wait with a time
limit is on the sleep list and a wait queue at once, and whichever comes first wakes it.

## Technical details

### Kernel threads

Source: `Sources/Kernel/h/thread`, `c/thread`, `h/stacks`, `h/memmap`.

- Each thread has its own **kernel stack of 128 KB**, at the start of a 256 KB slot in
  the stacks region (&FFFF_FF00_0000_0000); the 128 KB below each is never mapped, so an
  overflow faults at once. The checked vectors see the SP in the guard (bit 17 set),
  move to the CPU's overflow stack, report it and stop the CPU. (128 KB because nested
  boot `*` commands with NFS, Users and FatFS ran off the end of 64 KB on the boards;
  RISC OS 5.30's own `!Boot`, which runs Obey files six deep, had already outgrown
  32 KB.)
- A thread switch saves only what a C call preserves (X19 to X29, SP, X30), plus the
  floating-point and SIMD registers of a program thread (`thread_t.fp`, Q0 to Q31,
  FPCR, FPSR) and of a module's OS_SIMD claim.
- Privileged code runs on the stack of the thread that entered it: a module's SWI,
  command or service handler runs on its caller's kernel stack. Module commands run
  on the caller's stack too.
- A dead thread is reaped by the next thread its CPU runs.

### A program's threads (OS_Thread)

Source: `Sources/Kernel/c/osthread`; full entry
[OS_Thread](11-SWIs-New.md#os_thread-swi-82).

A thread runs at EL0 in its task. **OS_Thread 0 (Create)** takes the entry point (R1),
its X0 (R2), the top of a stack the caller has made, 16-byte aligned (R3), its TLS
pointer for TPIDR_EL0 (R4), flags (R5: bit 0 detached, bit 1 R8 is its signal mask),
its priority (R6: 0 to 2, or -1 for the caller's), its CPU (R7, -1 for any) and
optionally its signal mask (R8). It returns the thread's id. The highest priority a
program may give a time-shared thread is 2 (`PROGRAM_PRIORITY`); a task's first
thread runs at 1.

| Reason | Name | Equivalent |
|---|---|---|
| 0 | Create | `pthread_create` (the C library makes the stack) |
| 1 | Exit | `pthread_exit`; the last thread's exit ends the task with 0 |
| 2 | Join | `pthread_join`; a cancellation point |
| 3 | Detach | `pthread_detach` |
| 4 | Self | the calling thread's id (the same as CONTEXTIDR_EL1) |
| 5 | Yield | `sched_yield` |
| 6 | Cancel | `pthread_cancel` |
| 7 | SetCancelState | `pthread_setcancelstate`/`setcanceltype` |
| 8 | TestCancel | `pthread_testcancel` |
| 9 | SetScheduling | `pthread_setschedparam` plus CPU affinity |
| 10 | ReadScheduling | `pthread_getschedparam`, the CPU it last ran on, and its current level |
| 11 | SetName | `pthread_setname_np` (23 characters kept) |
| 12 | SetCancelEntry | where an asynchronously cancelled thread goes |
| 13 | TaskScheduling | `sched_setscheduler`/`sched_getscheduler` for a task |

**Cancellation.** Cancel marks the thread. A thread that allows it is cancelled at
the next cancellation point: OS_Thread 2 and 8, OS_Futex 0 and 3, OS_Clock 3,
OS_Process 2, OS_Debug 2 and the waits that say so, which return error &465
"Cancelled". Asynchronous cancellation (SetCancelState bit 1) acts as the thread next
returns to its program: it enters the task's cancellation entry (reason 12) with X0
where the thread was, on its own stack, or ends with the value -1 (PTHREAD_CANCELED)
if there is none.

### Futexes (OS_Futex)

Source: `Sources/Kernel/h/futex`, `c/futex`; full entry
[OS_Futex](11-SWIs-New.md#os_futex-swi-83).

A futex is a 32-bit word on a 4-byte boundary. Wait (0) sleeps while the word holds a
value, for at most a time in nanoseconds; Wake (1) wakes up to n waiters; Requeue (2)
wakes some and moves the rest to another word. These are what CLib's mutexes,
condition variables, semaphores and `pthread_once` are made of, and what KernelLib's
C11 `mtx_t` and `cnd_t` use for modules (`Sources/Lib/KernelLib/c/mtx`: the
three-state mutex, so an uncontended unlock makes no call).

- **Private** by default: keyed on the task and the word's address, so two tasks can
  use the same address for different futexes.
- **Shared** with &100 added to the reason: keyed on where the word is in memory. In the
  shared space (&8000_0000 to &1_0000_0000: module workspace, the RMA, dynamic areas)
  it is keyed on the address, the same in every task; elsewhere on the physical page,
  so two tasks mapping one shared page at different addresses meet. A shared futex
  belongs in memory that is never copied on a write.
- A **thread with no task** (a ticker routine, a module worker) may only Wake a shared
  futex in the shared space (&101); anything else is &45A NotProgram. Kernel code uses
  `futex_wake_shared`, which takes only a spinlock and never sleeps, so it may be
  called with interrupts on or off and with or without the RISC OS lock.
- **Priority inheritance** (3 LockPI, 4 UnlockPI): the word holds its owner's thread id,
  with bit 31 set while others wait. The program takes and releases it with a
  compare-and-swap while nobody waits, and calls the kernel when someone does. While a
  thread waits, the owner, and each owner it waits for in turn, runs at the waiter's
  level if that is higher (OS_Thread 10's R6 shows the boosted level).
- A wait ends when woken, when its time is up, or when its task is stopped or ended,
  or its thread cancelled ("Interrupted" or "Cancelled").

### Scheduling

Source: `Sources/Kernel/h/sched`, `c/sched`, `h/thread`, `h/tick`.

The scheduler is pre-emptive and priority-based with **36 levels**:

| Level | Who |
|---|---|
| 0 to 2 | Time-shared (SCHED_OTHER): programs' threads (0 to 2, default 1), and most kernel threads (the supervisor, the boot log writer, the module log, the reclaimer, `*SelfTest`'s run thread), at 1 |
| 3 to 34 | Real-time: SCHED_FIFO and SCHED_RR priorities 1 to 32 (level = priority + 2). A worker started with OS_Worker 3 may run at up to level 33 |
| 34 | The kernel's callback thread (`THREAD_PRIORITIES - 2`, `Sources/Kernel/c/callback`) |
| 35 | Each CPU's timer thread and legacy interrupt thread (`THREAD_PRIORITIES - 1`), above every program |

- **Run queues.** One per CPU. Every CPU's tick (100 a second, `TICKS_PER_SECOND`)
  asks for a reschedule, so equals take turns; threads are pre-empted on the way out of
  an interrupt. A woken thread free to run anywhere goes on the waking CPU's queue; a
  pinned one on its CPU's. A CPU with nothing to run takes an unpinned thread from
  another CPU's queue. A thread still being switched away from is never taken.
- **Policies.** SCHED_OTHER takes turns at every tick. SCHED_FIFO runs until it blocks,
  yields or is outranked, and goes back to the front of its level when outranked.
  SCHED_RR takes turns at each tick with its equals.
- **The real-time limit.** Real-time threads have at most 95 of each CPU's 100 ticks in
  a second while a time-shared thread is ready to run there (`REALTIME_LIMIT`), as
  Linux's default; one that never blocks cannot shut out the rest of the system.
- **Who may set real-time.** A non-root task is limited by RLIMIT_RTPRIO (0 by default)
  for OS_Thread 9 and 13; root may set any.
- **Big and little cores.** On a machine whose CPUs differ (the Pinebook Pro's
  Cortex-A72 and A53), each CPU's capacity is 2 for a big core and 1 otherwise; the
  scheduler prefers the bigger of two idle CPUs and moves a thread that runs on and on
  from a little CPU to an idle big one (`sched_capacity`, the "misfit" move). On a Pi,
  where all are the same, this does nothing.
- **The RISC OS lock and sleeping.** A thread that sleeps or blocks while holding the
  RISC OS lock lets go of it for the length of the wait and takes it back after
  (`Sources/Kernel/c/sched`, `riscos_lock_drop`/`retake`). So a legacy command waiting
  for a key or for a program blocks no other legacy code (chapter 5).

### Time: the monotonic clock and deadlines

Source: `Sources/Kernel/h/deadline`, `c/deadline`, `h/timers`, `c/timers`, `h/clock`.

- **Every deadline is nanoseconds on the monotonic clock**: a sleeping thread's wake
  time, a timer's expiry, a futex wait's limit. The monotonic clock counts from the
  machine's start and does not stop (clocks 1 and 7 are the same).
- **The soonest deadline is set in hardware**: CPU 0's own virtual timer (HAL timer
  CPUs + 0: timer 4 on a Pi, 6 on an RK3399), one-shot. Another CPU with a sooner
  deadline asks CPU 0 to reset it by an IPI. So a sleep is met to within microseconds
  rather than at the next tick. The 100 Hz ticks still look as a backstop, and are all
  there is on a HAL without a spare timer (`deadline_precise`).
- **Timers run in timer threads, never at interrupt time.** Each CPU has a timer
  thread pinned to it, at level 35, with its own queue. The deadline interrupt hands
  each queue its due timers and wakes the threads. A timer stays on the queue it was
  first placed on, so one queue's timers go off in the order they came due, as RISC OS
  5.30's one ticker chain does.
- **Tickers (OS_CallAfter, OS_CallEvery).** The routine is called at EL1 with X12 its
  R12, on a timer thread, **holding the RISC OS lock** whatever the module's flags
  (`Sources/Kernel/c/ticker`). All of one module's tickers go to one CPU, so their order
  is kept; a module with none yet is given the CPU whose tickers are called least
  often. A ticker must not wait: every other ticker on its CPU waits behind it. A
  routine that does wait is noted in the log with its module and offset, and one that
  runs for 2 s or more is reported on the port every 2 s (`TIMERS_REPORT_S`); a timer
  thread stuck for long ends the watchdog's pats.
- **Clocks for programs** (OS_Clock): 0 the date and time (nanoseconds since 1970,
  UTC), 1 and 7 monotonic, 2 the task's CPU time, 3 the thread's, and negative clocks
  for another task's or thread's CPU time as Linux makes them. OS_Clock 9 gives the
  **clock page**, read-only at EL0 and the same in every task, from which a program
  reads clocks 0, 1 and 7 with no SWI: `CNTPCT_EL0` scaled by `ns_q` and `ns_r`, plus
  `realtime_offset` for clock 0. POSIX timers (OS_Clock 4 to 7) and interval timers
  (8) are per task, 32 at most; CPU-time timers are counted at each tick.

### Module worker threads (OS_Worker)

Source: `Sources/Kernel/h/worker`, `c/worker`; full entry
[OS_Worker](11-SWIs-New.md#os_worker-swi-8d).

A worker is a kernel thread an SMP-safe module starts for work too long for a ticker.
Each time it is woken, the kernel calls its routine once, at EL1, with X0 its handle
and X12 its R12, **without the RISC OS lock**; it may wait (for a socket, a file, a
lock or a sleep). Wakes while the routine runs make one more call after it.

| Reason | Name | Registers |
|---|---|---|
| 0 | Start | R1 the routine (must be in an SMP-safe module's code), R2 its R12, R3 its name (23 characters kept), R4 its CPU or -1; R0 out the handle. Runs at level 1, the level programs run at |
| 1 | Wake | R1 the handle. From any module code at EL1, a ticker or interrupt handler too: it never waits. Never from EL0 |
| 2 | Stop | R1 the handle. Waits, without the RISC OS lock, for the routine to return if it is running. A worker cannot stop itself (&4BC) |
| 3 | Start at a level | As 0, with R5 the scheduler level, 1 to 33 (`WORKER_LEVEL_MOST`), for work with a deadline (the splash's copy at a VSync, `Sources/Video/Render/VDU`) |

Reason 3 is in the code (`swi_worker`) but not in `Sources/Kernel/SWIs`, so it does
not appear in the generated reference (chapter 13 lists such gaps). A worker the
module has not stopped is stopped after the module's finalisation, before its code
goes. Callbacks due as a worker lets go of the RISC OS lock are run by the callback
thread, not on the worker.

### Kernel synchronisation primitives (for kernel code)

| Primitive | Behaviour | Source |
|---|---|---|
| Spinlock | Held briefly with interrupts masked on the holding CPU. A waiter that spins 2 s reports the holder's CPU and caller on the port, and again every 2 s | `Sources/Kernel/h/spinlock` |
| Kernel mutex | A sleeping lock passed to waiters in order; not re-entrant; never at interrupt time | `Sources/Kernel/h/mutex` |
| RISC OS lock | Re-entrant, owned by a thread; chapter 5 | `Sources/Kernel/h/riscoslock` |
| Kernel futex wait | `futex_wait_kernel` on a kernel word; ends early for *Kill, a signal or cancellation | `Sources/Kernel/h/futex` |

Modules use OS_Futex in their workspace (through KernelLib's `mtx_t`/`cnd_t`), and for
locks shared with an interrupt handler a spinlock that masks interrupts on the holding
CPU (as the Bluetooth module's `bt_lock_irq` does, `Sources/HWSupport/Bluetooth/h/bt`).

## Service calls

None.

## SWI calls

| SWI | Notes |
|---|---|
| [OS_Thread (&82)](11-SWIs-New.md#os_thread-swi-82) | New |
| [OS_Futex (&83)](11-SWIs-New.md#os_futex-swi-83) | New |
| [OS_Clock (&85)](11-SWIs-New.md#os_clock-swi-85) | New |
| [OS_Worker (&8D)](11-SWIs-New.md#os_worker-swi-8d) | New |
| [OS_CallAfter (&3B)](12-SWIs-Existing.md#os_callafter-swi-3b), [OS_CallEvery (&3C)](12-SWIs-Existing.md#os_callevery-swi-3c) | Run on the timer threads, holding the RISC OS lock |
| [OS_ReadMonotonicTime (&42)](12-SWIs-Existing.md#os_readmonotonictime-swi-42) | Centiseconds, as RISC OS |

## * Commands

| Command | Effect |
|---|---|
| `*Threads` | Lists every thread: state, CPU, priority, what each waiting thread waits for and where (return addresses from its saved X29 and X30), where a running thread is (its CPU interrupted to see), and who holds the RISC OS lock, how deep, where it was taken and how many wait |
| `*CPUs` | Lists the CPUs, what each has done and the thread each runs |
| `*Profile Start [<rate>] \| Stop \| Report [-Raw]` | Samples every CPU (1000 times a second by default, a multiple of 100 up to 10000) and reports where time went by CPU, task, image and place |
| `*LockStats [-Reset]` | The RISC OS lock since the start or the last `-Reset`: how much of the time it was held, every outermost hold and every wait counted into bands of length (under 10 us up to 1 s and over), and the 16 longest holds and 16 longest waits, each with its thread, where the lock was taken (image+offset, for `Tools/pi/profsym`) and what for (a SWI, a service call, a ticker's routine, a vector, a command, a code variable, callbacks), the time spent in callbacks inside a hold, and for a wait the holder when it began. Always on; kept by the holder as it lets go, so it costs a counter read and a few compares a hold. `-Reset` clears the counts after listing them |

## Programmer notes

- Native applications use OS_Thread, OS_Futex and OS_Process directly for their own
  threads; pthreads in CLib is for ported software.
- A program's thread stack is the program's to make (OS_Thread 0's R3); reserve a guard
  below it with OS_VM 0 and never commit it.
- A module needing to wait for work must use a worker, never a ticker or callback.
- Give a module's time-critical worker a level with OS_Worker 3 only when it has a real
  deadline; level 1 shares the CPU fairly with programs.

## Related

- [Chapter 5: multicore](05-Multicore-and-SMP.md),
  [chapter 7: signals](07-Signals.md).
- `Doc/Interface/Programs` ("Threads", "Synchronisation", "Time", "Module workers").
