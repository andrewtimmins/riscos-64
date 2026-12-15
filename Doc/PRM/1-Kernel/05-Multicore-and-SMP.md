# 5. Multicore: CPUs, the RISC OS lock and SMP-safe code

## Introduction

Every RISC OS component before RiscOS-64 was written for one processor and one thread
of control: it keeps global state without locks, uses "interrupts off" to exclude
everything else, and assumes one SVC stack. RiscOS-64 runs on every CPU the machine
has, pre-emptively. This chapter says exactly how the two are reconciled: how CPUs
start, which code runs where, the **RISC OS lock** that serialises legacy code (the
*compatibility domain*), what an **SMP-safe** module promises and gains, how
interrupts reach handlers, and the rules for writing SMP-safe code.

## Overview

- All CPUs run kernel and module code at once. **SMP-safe** code (everything written
  for RiscOS-64, and any module that sets ModuleFlag_SMPSafe) runs on any CPU at
  once, protecting its own data with its own locks.
- **Legacy** code (any module without the flag, and any SWI defined below SAFE) runs
  holding one global, re-entrant lock, the **RISC OS lock**. At most one CPU runs
  legacy code at a time, so legacy code sees the single-processor machine it was
  written for. Linux's "big kernel lock" and FreeBSD's "Giant" made the same move.
- The kernel takes and releases the RISC OS lock. Code inside never does.
- Turning interrupts off affects only the CPU that does it. Inside the domain it still
  excludes everything legacy code cares about, because no other CPU can be in the
  domain and legacy device handlers run only under the lock.

```mermaid
flowchart TD
    SVC["SVC #0 (X10 = number)"] --> D{number}
    D -->|"&lt; &200: kernel SWI"| K{safety of SWI / reason}
    K -->|SAFE| H1["handler runs without the lock, on this CPU, alongside others"]
    K -->|"PRIMARY, UNSAFE, PER-RESOURCE"| L1["take RISC OS lock"] --> H2["handler"] --> R1["release: run waiting callbacks"]
    D -->|">= &200: module chunk"| M{module flags bit 4}
    M -->|SMP-safe| H3["module SWI handler, no lock; counted so deletion waits"]
    M -->|legacy| L2["take RISC OS lock"] --> H4["module SWI handler"] --> R2["release: run waiting callbacks"]
```

## Technical details

### How CPUs start

Source: `Sources/Kernel/c/start`, `c/smp`, `s/secondary`, `h/cpu`.

1. The HAL enters the kernel on the boot CPU (CPU 0) through `RISCOS_InitARM`,
   `RISCOS_AddRAM` and `RISCOS_Start`. CPU 0 alone builds the page tables, turns the
   MMU on, moves to the kernel's virtual address, calls `HAL_Init`, and turns the
   locks on (`spinlocks_start`: before the MMU, exclusive loads cannot work and only
   one CPU runs).
2. CPU 0 starts interrupts and its tick, becomes the boot thread (`sched_start_cpu`),
   starts the IPI, the deadline timer, its timer thread and the callback thread.
3. `smp_start` starts every other CPU the HAL reports, **one at a time**: it gives the
   next CPU a stack, fills in a boot block (what `s.secondary` needs to turn its MMU
   on as CPU 0 did), asks the HAL to start it (`HAL_SMPStartup`) at `s.secondary`'s
   physical address, and waits up to a second for it to say it is online. Each CPU
   turns its MMU on, leaves the identity map, installs the checked vectors with its
   own overflow stack, starts its tick and runs its idle thread. The log says each
   CPU's MPIDR and capacity.
4. Once every CPU is online the identity map is freed, each CPU gets its timer thread
   (`timers_start_cpus`) and its legacy interrupt thread (`devices_start`), and the
   modules are started.

Up to `CPU_MAX` (8) CPUs are supported. `*CPUOffline <n>` and `*CPUOnline <n>`
(administrators) take a CPU out of service and bring it back: its threads move to
the others, its pinned threads are tied to CPU 0 meanwhile, and the firmware powers
it off where it can (PSCI); a Pi's spin-table CPUs are instead parked in WFE
(`Sources/Kernel/c/hotplug`).

### Which code runs where

| Code | Where it runs | RISC OS lock |
|---|---|---|
| A program's threads | Any CPU, or the one OS_Thread 9 ties it to | Not held at EL0 |
| A kernel SWI at SAFE | The caller's thread and CPU | No |
| A kernel SWI below SAFE | The caller's thread and CPU | Yes, for the length of the call |
| An SMP-safe module's SWIs and * commands | The caller's thread and CPU, on several CPUs at once | No |
| A legacy module's SWIs and * commands | The caller's thread and CPU | Yes |
| Every module's initialisation, finalisation and service call entries | The caller's thread | **Yes, SMP-safe or not** |
| Vector claimants (OS_Claim, OS_AddToVector) | The caller's thread | No if the claimant's address is in an SMP-safe module's code; otherwise yes, claimant by claimant |
| Code variables' entries | The caller's thread | No if in SMP-safe code |
| Device handlers (OS_ClaimDeviceVector) | The legacy interrupt thread of the CPU the device interrupted (level 35, pinned) | **Yes, always**, with interrupts off |
| Tickers (OS_CallAfter, OS_CallEvery) | The timer thread of the CPU the module's tickers were placed on (level 35, pinned) | **Yes, always** |
| Transient callbacks (OS_AddCallBack) | Whichever thread next lets go of the last hold on the lock, or the callback thread (level 34) | **Yes, always** |
| Worker routines (OS_Worker) | The worker's own thread, any CPU or the one asked for | No |
| The kernel's own interrupt handlers (tick, IPI, deadline timer) | In the interrupt, on the CPU that took it | Never |

Sources: `Sources/Kernel/c/swi`, `c/module` (`module_swi`, `call_init`, `call_final`),
`c/cli` (`call_module`), `c/vectors` (the `smp_safe` test per claimant),
`c/sysvars` (code variables), `c/devices`, `c/ticker`, `c/callback`, `c/worker`.

Note the three things an SMP-safe module still does under the lock: its device
interrupt handlers, its tickers and its transient callbacks. A module that wants
work done without the lock, or that needs to wait, wakes an OS_Worker from those
routines and does the work there.

### The RISC OS lock

Source: `Sources/Kernel/h/riscoslock`, `c/riscoslock`.

- **Owned by a thread, not a CPU.** With pre-emption, two threads on one CPU must not
  both be inside. Before threads exist at boot, the boot CPU's number stands for the
  owner.
- **Re-entrant.** SWIs call SWIs: the holder may take it again, and it is free when
  every take has been released.
- **Waiting.** A thread that finds it held spins (in WFE, woken by the release's SEV)
  while the holder is running on another CPU, since it will soon let go; otherwise it
  sleeps in a FIFO queue. Letting go wakes the first sleeper to try again rather than
  handing it the lock, because a lock handed to a thread that may not run until its
  CPU's next tick would hold up every other CPU.
- **Held across pre-emption, not across a wait.** A holder that sleeps or blocks lets
  go of it for the wait and takes it back, at the same depth, afterwards
  (`riscos_lock_drop`/`riscos_lock_retake` around every sleep in `Sources/Kernel/c/sched`).
  So legacy code never interleaves with other legacy code while it runs, but a legacy
  command waiting for a key, or for the program it started, blocks no other legacy
  code. Legacy code that waits must therefore expect the world to have moved on, as
  it would after a call that enabled interrupts.
- **Never taken in an interrupt handler, nor while holding a spinlock.** Legacy device
  handlers run in threads for this reason, so an interrupt can never wait on the lock.
- **Callbacks at the last release.** When the last hold is about to be let go, any
  transient callbacks waiting run, still inside the domain, with interrupts on. This
  is the moment RISC OS 5.30 returns to the application. On a thread that must not
  wait (a timer thread, a legacy interrupt thread), a thread holding a lock another
  task's code may want (OS_Process 18), or a module's worker, the callbacks are handed
  to the callback thread instead. On the way back to a program from a SWI that took no
  lock, the kernel takes and releases the lock to run waiting callbacks (on a real-time
  thread it hands them to the callback thread).
- **The callback list is the kernel's, not a thread's.** A callback may run on another
  CPU before the caller of OS_AddCallBack reaches its next instruction. Legacy code is
  not troubled, because it holds the lock for its whole SWI and nothing else can be
  leaving the domain; only code outside the domain must allow for it.
- **Diagnostics.** `*Threads` shows the holder, its depth, where the outermost hold was
  taken and how many wait. The watchdog notices a lock held too long and the boot log
  is written at once (chapter 9).

### Interrupt handling

Source: `Sources/Kernel/h/irq`, `c/irq`, `c/devices`.

1. An IRQ asks the HAL which device it is (`HAL_IRQSource`), calls the handler claimed
   for that device, clears it (`HAL_IRQClear`) unless the handler masked it, and asks
   again until none is pending. A device nobody has claimed is logged and disabled.
2. A device claimed with **OS_ClaimDeviceVector** has the kernel's `legacy_irq` as its
   handler: in the interrupt it masks the device (`HAL_IRQDisable`), marks it pending
   for this CPU, and wakes this CPU's **legacy interrupt thread**.
3. The legacy interrupt thread (level 35, pinned to its CPU, one per CPU) waits for the
   RISC OS lock **with interrupts on**, then masks interrupts and calls the device's
   handlers, newest first, with X0 the device number, until one claims it (or the
   first, for an unshared device). It then unmasks the device. If no handler dealt
   with it, the device stays masked and the log says so.
4. On the way out of every interrupt, if the tick or a wake asked for it, the
   scheduler runs: this is where threads are pre-empted.

So a legacy handler runs a little later than on RISC OS 5.30, but always as written:
on the CPU the device interrupted, with interrupts off, and with nothing else of
RISC OS's running. The device stays masked meanwhile, so nothing is lost. The driver
enables its device itself (`HAL_IRQEnable` through OS_Hardware).

Interrupt handlers inside the kernel (the tick, the IPI, the deadline timer) run in
the interrupt and take only spinlocks. A module has no way to run its own handler in
the interrupt itself; an SMP-safe module's device handler also runs on the legacy
interrupt thread, under the lock. If it shares data with its threads or workers, it
protects it with a spinlock that masks interrupts on the holding CPU, so that the
holder cannot be pre-empted under it by the thread that would then spin for it (the
Bluetooth module's `bt_lock_irq`, its UART's `irq_lock`,
`Sources/HWSupport/Bluetooth/h/bt`).

### The single-thread compatibility layer, step by step

For a module without ModuleFlag_SMPSafe, called by several programs on several CPUs:

1. Each caller's SWI reaches `module_swi` on its own thread and CPU.
2. The kernel takes the RISC OS lock (waiting in turn) and only then looks the chunk up
   again, so the module cannot go meanwhile.
3. The module's SWI handler runs on the caller's kernel stack with the caller's
   interrupt state. No other legacy code runs on any CPU until it returns or waits.
4. If the handler calls OS_IntOff, only this CPU's interrupts go off, which is enough:
   its device handlers are themselves under the lock, on threads.
5. If the handler waits (a SWI that sleeps), the lock is let go for the wait and taken
   back after, and another caller's legacy code may run in between.
6. On the last release, waiting callbacks run (possibly ones another CPU added).
7. The handler's tickers and device handlers run on the timer and legacy interrupt
   threads, also under the lock, so they never run alongside its SWIs either.

The kernel's own SWIs that are not yet safe to run concurrently are marked below SAFE
in their definitions and go through the same lock.

### SWI safety levels

Each SWI, and each reason of a SWI with reasons, has a level (`Sources/Kernel/h/swi`):

| Level | Meaning in the definitions | What the dispatcher does |
|---|---|---|
| SAFE | May run on several CPUs at once, always | Calls it without the lock |
| PER-RESOURCE | At once, on different resources (two heaps, two handles) | Takes the RISC OS lock |
| UNSAFE | Never on two CPUs at once | Takes the RISC OS lock |
| PRIMARY | Only on the boot CPU, in the design | Takes the RISC OS lock; the dispatcher does **not** move the call to CPU 0 |

The levels are part of every entry in chapters 11 and 12, and the boot log's
"SWIs:" lines give each SWI's level, or the count of each among its reasons
(`swi_describe`).

### SMP-safe modules

Setting ModuleFlag_SMPSafe (CMHG `module-is-smp-safe:`) promises that **every entry
point may be called on several CPUs at once**. In return:

- its SWIs and `*` commands run without the RISC OS lock, on any number of CPUs at
  once;
- its vector claims and code variables are called without the lock (judged by the
  claimant's address, so a claim made during the module's own initialisation, before
  it is in the chain, is still judged by its flags);
- it may use OS_Worker, and its workers run without the lock.

Its initialisation, finalisation, service calls, tickers, callbacks and device
handlers still run under the lock, and it must be correct when they do.

### Rules for writing SMP-safe code

Gathered from the kernel's headers and the incidents recorded in its comments:

1. **Lock your own data.** Use a futex-based mutex in workspace (KernelLib `mtx_t`) for
   anything that may wait, and an interrupt-masking spinlock only for short sections
   shared with an interrupt handler. Never use OS_IntOff as a lock.
2. **Never wait while holding a spinlock** or with interrupts off, and never take the
   RISC OS lock (you cannot: only the kernel does) or call a SWI below SAFE while
   holding a spinlock: the SWI would take the RISC OS lock.
3. **Do not hold your own lock across a call that can reach other modules** (a service
   call, a vector, a Wimp SWI) unless you tell the kernel with OS_Process 18 (Holding).
   While a thread holds such a lock, OS_Process 15 says it may not wait, so modules that
   would wait for other tasks' code on its behalf (the translator's host task) defer
   instead, and callbacks are run elsewhere. The desktop stopped once because the
   Wimp's thread waited for the translator while the translator waited for the Wimp's
   lock (`Sources/Kernel/h/thread`, `holds`).
4. **Tickers and callbacks must not wait.** Every ticker on its CPU waits behind one
   that does. Wake a worker instead. OS_Process 15 (MayWait) tells code whether its
   thread may wait.
5. **Never hold the console's lock into the display driver.** The console's lock masks
   interrupts and is the *inner* lock: a VDU driver's `put_run` is called with it held,
   must be SMP-safe, must not write to the console itself, and must never wait, for its
   own lock or anything else; a driver whose lock is busy queues the run for its
   holder to draw (`Sources/Kernel/h/screen`, `h/console`).
6. **Read per-CPU state only with interrupts masked.** X18 is the CPU's, and a thread
   may move CPU between any two instructions once interrupts are on.
7. **Do not keep floating point or SIMD state** outside an OS_SIMD claim, and keep
   nothing in the V registers across a SWI or a call into another module even inside
   one.
8. **Keep stack use modest.** A kernel stack is 128 KB and is shared by every nested
   SWI, command and handler on the thread; nested `*` commands run on the caller's
   stack.
9. **Allow for your SWI being called while you are being finalised.** The kernel waits
   for SWIs in progress before finalising an SMP-safe module, but your workers,
   tickers and callbacks must be removed in finalisation (workers are stopped for you
   after it).
10. **Long work for a program must be interruptible.** Check OS_Signal 9 (Stopping)
    between pieces and return "Interrupted" (&459) when the task is ending.

### Silent interrupts

Source: `Sources/Kernel/c/irq` (`irq_device_work`), `Sources/Lib/KernelLib/h/irqwork`.

A driver that polls as well as taking its interrupt keeps working when the interrupt
never arrives, and nothing shows it. On the Pi 5, EtherGEM and the RP1 xHCIs took no
interrupts for months while the network and USB ran on their pollers (audit,
15/12/2026). So the kernel checks:

- A driver with a polling fallback calls **OS_Interrupts 0** (Work), through
  `irq_work(device, transfers, name)` in KernelLib `h.irqwork`, with the work it
  finished that its interrupt should have announced: transfers, received frames,
  periods, decodes or commands, found by its poll or its timed-out sleep. Calls may be
  batched, and a call with no work only names the device.
- While a claimed device has had **no interrupt at all**, once its driver has reported
  32 transfers the kernel logs, once:
  `<driver>: interrupt N never came after M transfers: polling`.
- The answer is the device's interrupts so far, so a driver can stay quick until its
  interrupt has come. Each driver also stops reporting once its own handler has run.

Wired in: USB (DWC, EHCI, OHCI and xHCI, each controller by its own interrupt),
EtherGEM, RP1Sound, RP1Camera, SDCard (Pi 5 SDHCI), WiFi, VDecHantro, VDecRKVDEC,
VDecRPIVID and RGA.

Each device's **owner** is the part of the kernel that claimed it (the tick, the
deadline timer, the IPI, the console UART: `irq_name`), or the title of the module
whose handler claimed it with OS_ClaimDeviceVector (looked up at the claim and at
each release), and beside it the driver's own name given with Work. **`*Interrupts`**
lists every device that is claimed or has interrupted: number, interrupts since the
start, reported transfers, owner and driver, marked "never interrupted: polled" where
the line above was logged, or "unclaimed" for a device that interrupted with no
handler (it was disabled). OS_Interrupts 1 (Read) gives the same for one device.

USB also keeps its frame ticker at every centisecond until each claimed controller's
interrupt has come once: before 15/12/2026 a claim was enough to slow it to 25 cs
once the bus had been quiet for a second, so on the Pi 5 a key or a mouse movement
after a pause could wait up to 250 ms. `*USBInfo` gives each controller's own
interrupts, ticker runs and transfers on a line of their own, and the ticker's
period now.

## Service calls

None are specific to SMP. Every service call runs holding the RISC OS lock.

## SWI calls

| SWI | Relevance |
|---|---|
| OS_IntOn (&13), OS_IntOff (&14) | Modules only (&4E9 "Only a module may turn interrupts off" from a program); affect the calling CPU only |
| OS_ClaimDeviceVector (&4B), OS_ReleaseDeviceVector (&4C) | Handlers run on legacy interrupt threads under the lock |
| OS_Interrupts (&95) | Work a device's interrupt should have announced (drivers); each device's interrupts, owner and reported work |
| OS_AddCallBack (&54), OS_RemoveCallBack (&5F) | Callbacks run at the last release of the lock |
| OS_Process 15 (MayWait), 18 (Holding) | Whether a thread may wait; declaring a lock other tasks' code may want |
| OS_Worker (&8D) | Threads for SMP-safe modules |
| OS_SIMD (&90) | Floating point and SIMD for module code |

## * Commands

| Command | Effect |
|---|---|
| `*CPUs` | Each CPU: what it has done and the thread it runs |
| `*Interrupts` | Each claimed or interrupting device: its interrupts, reported transfers, owner (module or kernel part) and driver; devices whose interrupt never came are marked |
| `*Threads` | Every thread, and the RISC OS lock's holder and waiters |
| `*CPUOffline <n> \| All`, `*CPUOnline <n> \| All`, `*CPUTest <n>` | Take CPUs out of service and back; test it (administrators) |

## Application notes

Programs never see the RISC OS lock. A program's SWI to a legacy module may wait for
it; a program on several threads calling a legacy module is serialised there.

## Related

- [Chapter 4: threads and scheduling](04-Threads.md),
  [chapter 13: programmer notes](13-Programmer-Notes.md).
- `Doc/Kernel/Architecture` ("The compatibility domain").
