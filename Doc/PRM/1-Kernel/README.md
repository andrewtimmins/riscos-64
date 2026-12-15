# Volume 1: The kernel

The RiscOS-64 kernel, for programmers writing native AArch64 programs and modules, and
for anyone porting a RISC OS 5.30 module or program to it.

## Chapters

1. [Introduction to RiscOS-64 for programmers](01-Introduction.md): what is compatible
   with RISC OS 5.30 and what is not.
2. [The native ABI](02-Native-ABI.md): issuing SWIs on AArch64, errors and flags, 32-bit
   values in 64-bit registers, structure layout, the 64-bit module format and entry
   points, and ELF programs.
3. [Tasks and processes](03-Tasks.md): OS_Process, starting, chaining, Fork, waiting,
   groups and the foreground; `{ & }`, `*Spawn`, `*Tasks`, `*Kill`.
4. [Threads, futexes, scheduling and time](04-Threads.md): OS_Thread, OS_Futex, the
   scheduler's 36 levels, per-CPU timer threads, deadlines on the monotonic clock,
   OS_Clock and module workers (OS_Worker).
5. [Multicore: CPUs, the RISC OS lock and SMP-safe code](05-Multicore-and-SMP.md): how
   CPUs start, which code runs where, the compatibility domain, interrupts, and the rules
   for SMP-safe modules.
6. [The pre-emptive desktop, as the kernel sees it](06-Preemptive-Desktop.md):
   pre-emptive native tasks, cooperative translated tasks, and what the Wimp guarantees.
7. [Signals, Escape and *Kill](07-Signals.md): OS_Signal with Linux's layouts, and
   RISC OS behaviour kept.
8. [Memory](08-Memory.md): the address map, application space, the shared space, dynamic
   areas, OS_VM, address spaces and ASIDs.
9. [System information, debugging, self-tests and the boot](09-System-Information-Debugging-and-Boot.md):
   OS_ReadSysInfo (86 and 87, the module log queue), OS_Debug, the watchdog,
   `*SelfTest`, `BOOTLOG.TXT`, the boot sequence, and the `*Configure` keywords added
   (boot screen, PCIe speed, module signing, the protections).
10. [SWI summary](10-SWI-Summary.md): every kernel SWI number, new, changed, as RISC OS
    5.30, or withdrawn.
11. [SWI reference: SWIs new in RiscOS-64](11-SWIs-New.md): full entries, &80 to &94.
12. [SWI reference: RISC OS SWIs as RiscOS-64 has them](12-SWIs-Existing.md).
13. [Programmer notes](13-Programmer-Notes.md): porting a 32-bit module, common pitfalls,
    and where the documents and the code disagree.
14. [Users, sessions, keys and the protections](14-Users-and-Security.md): accounts and
    log-in (the Users module), several people signed in, encrypted homes, the Keyring
    module, seats and the protections' switches.

## Sources

`Sources/Kernel` (the kernel, and `Sources/Kernel/SWIs`, the SWI definitions),
`Sources/Arch/AArch64`, `Sources/Lib/KernelLib`, `Tools/cmhg`, `Tools/swigen`,
`Doc/Plans/Allocations`. The entries of chapters 11 and 12, and chapter 10's tables, are generated from
`Sources/Kernel/SWIs` by `Doc/PRM/Tools/swimd.py` and checked by hand; regenerate them
when the definitions change rather than editing the entries (each chapter's
introduction is kept).
