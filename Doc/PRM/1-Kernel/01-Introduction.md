# 1. Introduction to RiscOS-64 for programmers

## Introduction

RiscOS-64 is RISC OS rewritten in C for 64-bit Arm (AArch64) processors. It keeps
the RISC OS programming interface (SWIs and their numbers, modules, vectors, service
calls, Wimp messages, file formats) and changes what lies underneath: the kernel is
multicore and pre-emptively multithreaded, every program runs in an address space of
its own, and old 26-bit and 32-bit software runs through a translator rather than on
the processor.

This volume describes the kernel: how code calls it, how it runs tasks and threads
on several CPUs, how legacy code is kept safe, and every kernel SWI that is new or
has changed since RISC OS 5.30. Comparisons are always with RISC OS 5.30, whose PRM
remains the reference for anything this manual describes as unchanged. RiscOS-64 is
an independent project and is not associated with RISC OS Open Ltd.

## Overview

### What RiscOS-64 is

| Area | RiscOS-64 | Source |
|---|---|---|
| Processor | AArch64 only, little-endian. No AArch32 build and no AArch32 at EL0, even where the CPU has it. | `Doc/Interface/ABI`, "What does not carry over" |
| Privilege | Programs at EL0 (USR mode's place); the kernel and every module at EL1 (SVC, IRQ, abort and undefined modes' place). EL2 is left at once; EL2 and EL3 are unused. | `Doc/Interface/ABI`, "Processor state" |
| Language | C, with assembler only where C cannot do the job; built with stock GNU tools and the tree's own tools (`Tools/cmhg`, `Tools/swigen`, `Tools/modlink`, `Tools/romlink`). | `Tools/ReadMe` |
| CPUs | Every CPU the HAL reports is started (`Sources/Kernel/c/smp`); up to `CPU_MAX` = 8 (`Sources/Kernel/h/cpu`). | |
| Scheduling | Pre-emptive, 36 priority levels, a run queue per CPU with work stealing, a 100 Hz tick per CPU. | `Sources/Kernel/h/sched`, `h/thread`, `h/tick` |
| Legacy code | Runs holding one global lock, the RISC OS lock, so at most one CPU runs it at a time. | `Sources/Kernel/h/riscoslock` |
| Programs | Static or dynamically linked AArch64 ELF executables, linked at &8000, each a *task* in a process of its own. | `Sources/Kernel/h/elf`, `h/process` |
| Old software | 26-bit and 32-bit programs and modules run in the translator (volume 2). The kernel runs no 32-bit code itself. | `Sources/Kernel/SWIs`, OS_Module32 |
| Version | The OS reports itself as RISC OS 8.00 (UtilityModule 8.00, `&00080000`); the kernel's own version, in the boot log, is separate. | `Sources/Kernel/h/version` |

### What is compatible

- **Source compatibility for modules and programs.** SWI numbers and meanings, the
  module header, the command table, SWI decoding tables, service calls, vectors,
  error blocks and Wimp messages keep their RISC OS forms. Existing CMHG description
  files are read by the tree's own `cmhg`, and C handlers keep their CMHG prototypes
  (chapter 2).
- **Behaviour.** Where RiscOS-64 implements a RISC OS SWI it follows RISC OS 5.30's
  behaviour, and the kernel's sources cite the 32-bit kernel file they follow
  (for example "Kernel s.ModHand:2145 to 2169").
- **Binary compatibility for old code** comes only through the translator: a 32-bit
  module or application is never run on the processor. See volume 2.

### What is not compatible

From `Doc/Interface/ABI` ("What does not carry over") and the code:

- 26-bit modes, R15 holding the PC and PSR, and mode switching (except inside the
  translator's 26-bit configuration).
- The SWI number in the instruction: the number now travels in X10 (chapter 2).
- One SVC stack at a fixed address. Each thread has its own 128 KB kernel stack.
- "Interrupts off" as a lock outside the compatibility domain. Turning interrupts off
  affects only the CPU that does it.
- Code in the RMA. The RMA is never executable; modules run from a separate module
  area; OS_EnterOS cannot run application code at EL1.
- Flags in the top bits of an address (OS_ReadLine takes a whole address; its flags
  are OS_ReadLine32's).
- The FPA and FPEmulator. Floating point is AArch64's.
- Thirteen SWIs are withdrawn, each with its reason (chapter 10).
- The Shared C Library module, for native code. Programs link CLib, which is musl
  with a RISC OS layer; modules and the kernel link KernelLib
  (`Sources/Lib/KernelLib/ReadMe`).
- Handles are 32 bits for ever, and no handle may be an address (chapter 2).

### What is new

- **Tasks and threads** for programs: OS_Process, OS_Thread, OS_Futex, OS_Signal and
  OS_Clock give programs what a POSIX C library needs, with Linux's layouts where a
  layout is involved, so that musl needs no translation.
- **Address spaces.** Each task has its own application space at &8000 and a private
  range above 4 GB (OS_VM) for mmap-style memory.
- **SMP-safe modules.** A module that sets the SMP-safe flag runs its SWIs on any CPU
  at once without the RISC OS lock, can start worker threads (OS_Worker) and can use
  floating point inside a claim (OS_SIMD).
- **A pre-emptive desktop.** Native desktop tasks are pre-emptive; translated tasks
  are cooperative among themselves (chapter 6).
- **Diagnostics built in.** Every boot step is logged; the kernel checks itself at
  every boot and again on `*SelfTest`; `*Threads`, `*Tasks` and `*CPUs` show the
  machine's state (chapter 9).

## Technical details

### The volumes of this manual

| Volume | Subject |
|---|---|
| 1 | The kernel (this volume) |
| 2 | Translation: 26-bit and 32-bit programs and modules |
| 3 | The desktop |
| 4 | Filing systems and devices (OS_VFS, OS_Descriptor and OS_Path in prose) |
| 5 | Networking, and the Linux and Windows subsystems |

### Conventions

- Numbers written `&1F` are hexadecimal, as in the RISC OS PRMs.
- A register written "R1 (X1)" is RISC OS's R1, which a native caller passes in X1.
  All registers are 64 bits wide; chapter 2 gives the rules for 32-bit values in them.
- "Source:" lines name the file the behaviour was read from, relative to the tree's
  root. Kernel source files follow the RISC OS layout: `Sources/Kernel/c/swi` is the
  C file `swi`, `Sources/Kernel/h/swi` its header.
- A "task" is a program running in a process of its own. A "thread" is the unit the
  scheduler runs; a task has one or more. A "module" runs at EL1 and is entered on
  the thread of whoever called it.
- "Legacy" code is code not declared SMP-safe: it runs holding the RISC OS lock
  (chapter 5).

## Related

- [Chapter 2: the native ABI](02-Native-ABI.md)
- [Chapter 5: multicore and the compatibility domain](05-Multicore-and-SMP.md)
- [Chapter 10: SWI summary](10-SWI-Summary.md)
- `Doc/Interface/ABI` and `Doc/Kernel/Architecture`: the design documents these
  chapters were checked against. Where they and the code disagree, this manual
  follows the code and says so.
