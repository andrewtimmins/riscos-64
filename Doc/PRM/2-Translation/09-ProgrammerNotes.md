# 9. Programmer notes

## Introduction

Most 26-bit and 32-bit software runs unchanged. These notes are for
people maintaining such software who want it to run well translated, and
for deciding when to port it to native AArch64 instead. Each note follows
from behaviour described, with sources, in chapters 2 to 8.

## Writing code that runs well translated

### Keep code and data apart

The JIT watches stores in 16-byte granules of translated code (chapter
2). A store within 16 bytes of code that has been translated throws away
the blocks on that page covering it and leaves the current block. Put
writable data in its own area, not interleaved with code (BASIC's SYS
writing its SWI next to its variables is the classic slow case). Code
generated at run time is fine, but generate it in one place and then run
it, rather than patching instructions in a loop.

### Say when you write code by other means

Follow RISC OS 5's rules: after writing code other than by ordinary
stores from the program (loading with a native SWI, decompressing with a
module, copying with DMA), call OS_SynchroniseCodeAreas with **R0 bit 0
set and the range** in R1 and R2. Without a range everything the task has
translated is thrown away. OS_File loads with R3 bit 31 set count as such
a call.

### Prefer plain ARM code

The JIT translates the common A32 integer instructions (chapter 2,
"Blocks"). These run in the interpreter, one at a time: MRS and MSR,
SWP and the exclusives, LDM and STM with `^`, data-processing writes to
the PC with S, R15 in register-shifted forms, most media (SIMD-within-a-
register) instructions, coprocessor instructions other than VFP and FPA,
and in 26-bit code TEQP and friends. Keep them out of inner loops. Thumb
and NEON do not run at all.

### Floating point

VFP is fastest: it runs on the host's floating point unit. Open a
VFPSupport context as RISC OS 5 requires. FPA instructions are done on
the host for common exact cases, and otherwise by FPEmulator through the
undefined instruction path, which is much slower; prefer VFP in new 32-bit
builds.

### SWIs

Every SWI is a trip through the bridge and the native kernel, and, if it
is a 32-bit module's, the 32-bit world's lock. SWIs stay inside
translated blocks (no return to the dispatcher), but:

- call conditional SWIs (`SWINE`) sparingly in hot loops: a conditional
  SVC ends the block and is interpreted;
- do not depend on undocumented flag behaviour: N, Z and C are preserved
  unless the SWI sets them, V reports errors, exactly as on RISC OS 5.30;
- pass values from -4096 to -1 as they are: the bridge sign-extends them
  so "read" and "default" values mean the same to the native SWI.

### Pointers and memory

- Every address a translated program uses is below 4 GB and passes
  through SWIs unchanged. Do not assume anything about addresses above
  the shared area other than the screen at &0400_0000 and dynamic areas
  (which are in &B000_0000 to &FFFF_FFFF).
- Use OS_Heap and OS_Module claims normally; they are 5.30's.
- Do not write to page zero (32-bit code); it is read-only.
- Use Wimp_SlotSize to grow; the slot can reach the top of application
  space (just under 32 MB, less the translator's stack).

### Modules

- A 32-bit module's code runs holding the 32-bit world's lock, which is
  let go of across every native SWI. While it runs its own code, no other
  task can enter any 32-bit module. Keep module entries short; never spin
  waiting for something another task will do without calling a SWI.
- Code called from outside the program (vector claimants, tickers,
  callbacks, filters, sound handlers, filing system entries) must be in a
  **module** in the shared area. A program's own memory is private to its
  task, and the translator refuses routines there.
- Do not claim device vectors or poke hardware; neither works.
- Do not patch the OS or read kernel workspace; only the documented
  OS_ReadSysInfo 6 items are provided.
- A 32-bit module of a title that RiscOS-64 provides natively will not
  load; the native one (reporting RISC OS 5.30's version) is used.
- 32-bit module SWIs cannot be called by native code. If native and
  translated code must share a service, write the module natively.

### Desktop programs

- Poll often. A translated task is cooperative: while it runs between
  Wimp_Poll calls no other translated task runs. After 1 s without
  polling the Wimp treats it as stuck and passes broadcasts by it.
- Close down cleanly with Wimp_CloseDown; the Translator does it for you
  if the program ends without, but your exit handler should not depend on
  running after that.
- Expect the user to be able to end a stuck program with `*Kill -Force`
  or the Task Manager's Stop.

## When to port to native

Port to native AArch64 when any of these is true:

- **Performance matters**: inner loops of computation, graphics or sound.
  Translated code is slower than native, the interpreter much slower.
- **It is a module other code depends on**: native callers cannot call a
  32-bit module's SWIs, and every 32-bit module call takes one global
  lock.
- **It needs to run at interrupt time or claim device vectors**.
- **It wants threads or multiple cores**: the translator runs a program's
  ARM code on one thread (OS_Thread from 32-bit code is not bridged:
  nothing in `c/bridge` handles it), and translated desktop tasks are
  cooperative. Native tasks
  are pre-emptive and can use OS_Thread, OS_Futex and OS_Task.
- **It relies on Thumb, NEON or hardware access**.

Keep it translated when it is an application that works and is not
performance-critical: the translator is designed to run such software
unchanged, and RISC OS 5.30's own SharedCLibrary, BASIC and Toolbox are
run that way.

When porting:

- the SWI interface is RISC OS 5's at the same numbers, with registers
  widened to 64 bits (`_kernel_swi_regs` holds `long r[10]`);
- module entry points take the same registers as X0 to X12, called with
  BLR and returning with RET; CMHG descriptions are reused by the tree's
  `Tools/cmhg`;
- structures with pointers or longs change size (LP64); the ones the
  bridge converts (chapter 4) show which interfaces this matters for;
- mark a native module SMP-safe (`module-is-smp-safe`) so its SWIs run
  without the RISC OS lock.

(`Doc/Interface/ABI`, "Entry points" and "C veneers"; the native
programming volumes.)

## Related

- Chapter 2 for the costs behind these notes.
- Chapter 8 for limitations.
