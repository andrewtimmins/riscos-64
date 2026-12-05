# Volume 2: Translation (26-bit and 32-bit ARM code)

How RiscOS-64, an AArch64-only system, runs software written for 26-bit
and 32-bit RISC OS: applications, BASIC, utilities, absolute files and
the 26-bit and 32-bit modules they load.

Everything in this volume is read from the source of the branch it was
written on (comb34, 05/12/2026). Paths are relative to the root of the
tree. The main component is the Translator module,
`Sources/Programmer/Translator`; the kernel's side is in
`Sources/Kernel` (OS_Module32, the shared 32-bit area, OS_Process 14).

RiscOS-64 is not associated with RISC OS Open Ltd. "RISC OS 5.30" below
means the 32-bit release used as the reference for compatibility; the
"PRM" means the RISC OS Programmer's Reference Manuals as published for
RISC OS 5.

## Chapters

| # | Chapter | What it covers |
|---|---------|----------------|
| 1 | [Overview](01-Overview.md) | One translator for 26-bit and 32-bit code, no AArch32; what runs and how it is started; *Translate and *TranslateTest |
| 2 | [The translation pipeline](02-Pipeline.md) | The interpreter, the JIT, translating ahead, register and flag mapping, conditions, self-modifying code, OS_SynchroniseCodeAreas, performance |
| 3 | [The memory model](03-Memory.md) | A translated task's address space, the shared 32-bit module area, the screen, page zero, pointers through SWIs |
| 4 | [SWIs from translated code](04-SWIs.md) | The SWI bridge, register widening, flags, X-bit errors, error blocks, every SWI the bridge handles specially |
| 5 | [Translated modules](05-Modules.md) | 32-bit and 26-bit modules: loading, entries, services, vectors, tickers, callbacks, filing systems, sound handlers, the 32-bit world's lock; OS_Module32 and Translator_LogWake |
| 6 | [The desktop](06-Desktop.md) | Translated tasks are cooperative; Wimp_Poll and filters; messages; error boxes; command windows; stopping a stuck task |
| 7 | [26-bit specifics](07-26bit.md) | PSR in R15, TEQP and MOVS PC, how a file is judged 26-bit, the 26-bit SharedCLibrary, 26-bit modules, what cannot work |
| 8 | [Compatibility, limitations and debugging](08-Compatibility.md) | Known limitations, discrepancies between code and older notes, trace and statistics variables, self-tests |
| 9 | [Programmer notes](09-ProgrammerNotes.md) | Writing code that runs well translated; when to port to native |

## Status markers

Each SWI or behaviour is marked as one of:

- **Unchanged from RISC OS 5.30**: behaves as the RISC OS 5.30 PRM says;
  listed only.
- **Changed from RISC OS 5.30**: the difference is described.
- **New in RiscOS-64**: documented in full.

## What this volume does not cover

Native AArch64 programs and modules, the kernel's threads and SMP model,
POSIX and Linux binaries, and the Wimp's own interface are documented in
the other volumes (see [the master index](../README.md)) and are referred
to here only where the translator depends on them.
