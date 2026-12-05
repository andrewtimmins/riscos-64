# 13. Programmer notes

## Introduction

This chapter is practical: how to port a 32-bit RISC OS module to a native 64-bit
RiscOS-64 module, the mistakes the kernel's own history shows are easy to make, and the
places where design documents (or a SWI definition's prose) and the code disagree. The
rules are drawn from the source comments cited.

## Porting a 32-bit module to native 64-bit

The alternative to porting is not porting: a 32-bit module can be `*RMLoad`ed as it is
and runs in the translator (volume 2). Port a module when native callers need its SWIs
(a 32-bit module's SWIs can be called only by 32-bit code; a native caller gets &1E6),
when it must handle interrupts or run on several CPUs, or for speed.

### Step by step

1. **Build with the tree's tools.** Compile with GCC for AArch64 using the options in
   `Tools/mk` (privileged code: `-mgeneral-regs-only -mstrict-align -ffixed-x18`, frame
   pointers kept), link with KernelLib, and run your CMHG file through `Tools/cmhg`
   and the result through `Tools/modlink` (`Tools/ReadMe`).
2. **Check the CMHG file.** Keywords `Tools/cmhg` does not support are errors. Add
   `module-is-smp-safe:` only when step 6 is done. Add `module-allows-instances:` only if
   you keep every instance's state where its private word points (statics belong to the
   module, not the instance).
3. **Widen.** `_kernel_swi_regs` is `long r[10]`. Anything that held an address in an
   `int` or `unsigned` must become a pointer, `intptr_t`, `uintptr_t` or `size_t`.
4. **Re-lay structures** that hold addresses: each address field is 8 bytes, aligned to 8,
   and later fields move (chapter 2). Fixed external formats (files, discs, CMOS,
   packets) do not change: declare them with exact-width types and check their offsets
   with `static_assert` and `offsetof`.
5. **Check every special value passed in a 64-bit register.** A `-1` meaning "read" must
   be a 64-bit -1: `(long)-1`, not an `int` through `_swix`. The definitions in chapter 11
   and 12 give every register's width.
6. **Decide SMP-safety.** Leave the flag clear and the module runs as before, under the
   RISC OS lock. To set it, every entry must be safe on several CPUs at once: put a lock
   (KernelLib `mtx_t`, a futex in workspace) around shared state, replace OS_IntOff used
   as a lock, and follow the rules in [chapter 5](05-Multicore-and-SMP.md#rules-for-writing-smp-safe-code).
7. **Move waiting out of tickers and callbacks** into an OS_Worker (SMP-safe modules
   only). Tickers, callbacks and device handlers still run under the RISC OS lock.
8. **Use the X form of every SWI.** An error from a non-X SWI in module code stops the
   CPU (`Sources/Kernel/c/swi`).
9. **Stop running code from data.** The RMA is never executable. Code generated at run
   time goes in memory obtained through OS_VM and protected executable once written.
   OS_EnterOS from an application returns an error.
10. **Floating point.** Module code may not touch the V registers outside an OS_SIMD
    claim (`_kernel_simd_begin`/`_kernel_simd_end`), and must keep a plain C fallback for
    when the claim is refused. Keep vector code in its own files built with
    `SIMD_CFLAGS` or `CRYPTO_CFLAGS`, and keep nothing in V registers across a SWI.
11. **Interrupts.** Claim the device with OS_ClaimDeviceVector as before; the handler runs
    on the legacy interrupt thread of the CPU that took the interrupt, with interrupts
    off, holding the RISC OS lock. Enable the device yourself through OS_Hardware.
12. **Service calls.** Use the Ursula table with `NOP` (`&D503201F`) as the entry's first
    instruction and the table offset in the word before it; cmhg does this.
13. **Log, don't print.** Use KernelLib's `h/modlog` (OS_ReadSysInfo &57) so lines go to
    the kernel's log, or to the VDU only inside a `*` command.
14. **Test** on the real machine, and add an idempotent self-test if the module is part of
    the OS.

### What does not need changing

- SWI numbers, names, chunk, decoding tables, command tables, help strings, Messages
  files, service numbers and vector numbers.
- C handler prototypes (CMHG's).
- Reading a module's size from base - 4.
- OS_AddCallBack semantics within a SWI: adding a callback and removing it again within
  one call is as safe as it was.
- Handles: 32 bits, as before.

## Common pitfalls

Each is drawn from the kernel source's own record of a problem met.

| Pitfall | Why | Source |
|---|---|---|
| An `int` -1 for a 64-bit "read" register | Arrives as &00000000FFFFFFFF | `Doc/Interface/ABI` |
| Non-X SWI in module or kernel code | No error handler at EL1: the CPU is stopped | `Sources/Kernel/c/swi` |
| Holding the console's lock into the display driver | The console's lock masks interrupts and is the inner lock. A VDU driver's `put_run` is called with it held and must never wait or write to the console; a busy driver queues the run | `Sources/Kernel/h/screen`, `h/console` |
| Taking the RISC OS lock in an interrupt or under a spinlock | Forbidden: an interrupt must never wait on it. Calling a SWI below SAFE under a spinlock does exactly that | `Sources/Kernel/h/riscoslock` |
| Holding your own lock across a call that reaches other modules | Another task's code may want it while you wait for that code: the desktop stopped this way. Declare it with OS_Process 18 | `Sources/Kernel/h/thread` (`holds`) |
| Waiting in a ticker | Every ticker on that CPU waits behind it; a ticker stuck 2 s is reported, and long enough ends the watchdog's pats | `Sources/Kernel/h/timers` |
| Calling `timers_remove`/OS_Worker 2 holding a lock the routine takes | Both wait for the routine to finish: deadlock | `Sources/Kernel/h/timers`, `h/worker` |
| Deep recursion or large arrays on the stack | A kernel stack is 64 KB, shared by every nested SWI, `*` command and handler on the thread; RISC OS 5.30's `!Boot` runs Obey files six deep | `Sources/Kernel/h/stacks` |
| Keeping per-CPU data across enabled interrupts | The thread may now be on another CPU (X18 is the CPU's) | `Doc/Interface/ABI`, `Sources/Kernel/h/cpu` |
| Using interrupts off as a lock in SMP-safe code | It excludes nothing on other CPUs | `Doc/Interface/ABI` |
| Assuming a callback runs on your thread | It runs on whichever thread next lets go of the lock, possibly before your next instruction | `Sources/Kernel/h/callback` |
| A long module operation on a program's behalf that ignores kills | A SWI that never returns cannot be reached by `*Kill`. Check OS_Signal 9 between pieces | `Sources/Kernel/SWIs` (&84 reason 9) |
| Worrying about where an error block lives | Any error block a program cannot read is copied by the dispatcher into a per-thread block in the RMA before the program sees it, so a module may return one from its own memory | `Sources/Kernel/c/swi` |
| Expecting a legacy module to keep the lock across a wait | The RISC OS lock is let go during every sleep and retaken after, so other legacy code may run in between | `Sources/Kernel/c/sched` |
| Calling a 32-bit module's SWI from native code | Refused with &1E6 until blocks are converted from the definitions | `Sources/Kernel/c/module` |
| Expecting a tick-accurate sleep only | Deadlines are met to within microseconds by CPU 0's one-shot timer; code that assumed 10 ms granularity may run faster | `Sources/Kernel/h/deadline` |
| Assuming the module chain or service list may change under an SMP-safe SWI | They change only under the RISC OS lock, which SMP-safe SWIs do not hold: read module state only through SWIs | `Sources/Kernel/c/module` |

## Where the definitions and the code disagree

This manual follows the code. These differences were found while writing it:

| Topic | The document says | The code does |
|---|---|---|
| Kernel stack size | 16 KB in a 32 KB slot (`Doc/Interface/ABI`, "Processor state" and "Address space"; `Doc/Kernel/Architecture`, "The core"; `Sources/Kernel/ReadMe`) | 64 KB in a 128 KB slot, the guard detected by bit 16 (`Sources/Kernel/h/stacks`, `h/memmap` `STACK_SIZE`, `STACK_SLOT`) |
| OS_VM writable and executable | Refused always (&4E5) (`Sources/Kernel/SWIs`, &86 reason 4) | Refused for RISC OS programs; allowed for POSIX programs (started through a dynamic loader, or a subsystem's) (`Sources/Kernel/c/vm`, `wx_allowed`) |
| OS_Worker reasons | 0 Start, 1 Wake, 2 Stop (`Sources/Kernel/SWIs`, &8D) | Also 3: Start at the scheduler level in R5, 1 to 33 (`Sources/Kernel/c/worker`, `swi_worker`) |
| SWI safety PRIMARY | "Only on the boot CPU" (`Sources/Kernel/h/swi`, `Doc/Kernel/Architecture`) | Treated as every level below SAFE: run under the RISC OS lock on the calling CPU (`Sources/Kernel/c/swi`, `call`) |
| ELF loader | "Not yet: position-independent programs, and those with an interpreter" (`Sources/Kernel/h/elf`, header) | Programs naming an interpreter are loaded with it in the private range (the comment on the loading function in the same header; `Sources/Kernel/c/elf`, the `PT_INTERP` path) |
| SMP-safe interrupt handlers | "An SMP-safe handler runs in the interrupt, as the kernel's own do" (`Doc/Kernel/Architecture`) | True of the kernel's own handlers only; OS_ClaimDeviceVector always installs the legacy path, so a module's handler runs on the legacy interrupt thread under the RISC OS lock (`Sources/Kernel/c/devices`) |
| Tickers of SMP-safe modules | Not distinguished in the design | Always called holding the RISC OS lock (`Sources/Kernel/c/ticker`) |
| Module entry preservation | Entries preserve X0 to X11, X13 to X15, X18 to X29 (`Doc/Interface/ABI`, "Entry points") | The kernel's caller relies only on X19 to X29 and SP being kept, and reloads what it needs (`Sources/Kernel/s/modcall`). Follow the stricter rule |
| Initialisation X11 | "instance or podule base" (`Doc/Interface/ABI`) | The number of instances already started (0 for the first) (`Sources/Kernel/c/module`, `call_init`) |
| Registering numbers | Several SWI definitions say a number "needs registering with RISC OS Open" | RiscOS-64 allocates its own numbers; `Doc/Plans/Allocations` is the register. These remarks are left out of chapters 11 and 12 |

## Related

- [Chapter 2](02-Native-ABI.md), [chapter 5](05-Multicore-and-SMP.md).
- `Tools/ReadMe` (cmhg, modlink, swigen), `Sources/Lib/KernelLib/ReadMe`.
