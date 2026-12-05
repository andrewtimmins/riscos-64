# 3. The memory model

## Introduction

A translated program sees a 32-bit address space shaped like RISC OS
5.30's: its application space from &8000, an RMA shared with every other
task, the screen at a fixed address, and a page zero. All of it is inside
the low 4 GB of the task's own AArch64 address space, and **a 32-bit
address is the same address in the task**: guest address *a* is host
address *a*, zero-extended (`h/arm`, `arm_cpu_t memory` = 0 in a task;
`h/translator`, `ptr32` and `addr32`). This is what lets a pointer pass
through a SWI unchanged.

## Overview

```
&0000_0000  page zero: RISC OS 5.30's read-only compatibility page
            (26-bit task: its own RAM, &0 to &7FFF)
&0000_8000  the program's application space (load address, slot)
   ...      up to "limit" (OS_GetEnv R1 at start)
limit       the translator's native stack, 256 KB, at the top of
            application space
&0200_0000  the shared 32-bit module area (16 MB): the 32-bit world's
            RMA, the same pages in every task
&0300_0000  the translator's area (8 MB): trap page, privileged-mode
            stacks, command line, error blocks, the task's own heap
&0380_0000  (26-bit task) the 26-bit SharedCLibrary at &03AB5774
&0400_0000  the screen: the displayed bank, 32 MB range
&0600_0000  ...
&40_0000_0000  the task's JIT (private range, not visible as guest memory
            below 4 GB)
```

Sources: `h/translator` (layout comment and sizes), `c/module` (`main`),
`c/bridge` (`bridge_init`), `h/area` (`AREA_BASE`, `SCREEN32_BASE`),
`Sources/Kernel/h/memmap` (`AREA32_BASE` &0200_0000, `AREA32_SIZE`
&0100_0000, `SCREEN32_BASE` &0400_0000, `SCREEN32_SIZE` &0200_0000),
`Sources/Kernel/h/process` (`APP_UPPER_BASE` = &0300_0000,
`APP_UPPER_END_TRANSLATED` = `SCREEN32_BASE`).

## Technical details

### The task's application space

The kernel gives every task an application space from &8000 up to the
shared area at &0200_0000 (`Sources/Kernel/h/process`,
`APP_DEFAULT_SIZE`). The Translator's `main` reads OS_GetEnv: the top
(R1) must be at most &0200_0000 and leave at least 1 MB plus the native
stack, else "The translator's task has the wrong application space"
(&1E5). It sets:

- `limit` = (top - 256 KB) rounded down to a page: the program's memory
  limit; the translator's own C stack (`NATIVE_STACK_SIZE`, 256 KB) is
  above it;
- `area` = &0300_0000, `area_top` = &0380_0000 (`TRANSLATOR_AREA_SIZE`,
  8 MB): the part of application space above the shared area, which the
  kernel gives a task only after it has asked for the shared area
  (OS_Module32 0, `Sources/Kernel/h/process`).

The translator's area is laid out by `bridge_init` (`c/bridge`):

| Offset from &0300_0000 | Size | Contents |
|------------------------|------|----------|
| 0 | 4 KB | the **trap page**: 37 `UDF #imm16` words (&7A00 to &7A24), a two-instruction routine (CLREX; MOV PC, LR) at +&DF8 for OS_PlatformFeatures 35, and the default error buffer in its last 512 bytes |
| &1000 | 64 KB | SVC stack (RISC OS's is 8 KB) |
| &11000 | 4 KB each | IRQ, ABT and UND stacks |
| &14000 | 1 KB | the program's command line |
| | 8 | its start time (5 bytes) |
| | 256 each | three error blocks: the translator's own, the copy of an error from above 4 GB, the translator's messages |
| | 64 | OS_ReadSysInfo 6 words that are per-task (IRQsema, DomainId, ESC_Status) |
| | 128 | a copy of a mode specifier for 32-bit code |
| (16-aligned) to &0380_0000 | rest | the task's own heap (OS_Heap, 5.30's heap manager): Utility files and the translator's own blocks |

The traps (`h/translator`):

| UDF immediate | Meaning |
|---------------|---------|
| &7A00 + n (n 0 to 16) | the default handler for environment handler *n* |
| &7A20 | a 32-bit module's SWI handler returned |
| &7A21 | a call from native code into 32-bit code returned |
| &7A22 | an Absolute program returned with MOV PC, LR (OS_Exit) |
| &7A23 | a Utility returned (V set: error) |
| &7A24 | a vector claimant claimed (LDMFD R13!, {PC}) |
| &7A30 | the end of the 32-bit undefined instruction vector (in the shared area, `und_pass`) |

A UDF with one of these immediates that is not at its trap address is
treated as the program's own undefined instruction.

### How a program is loaded

`c/loader`, `loader_run`, following RISC OS 5.30 FileSwitch
(`s.FSControl`):

- **Absolute (&FF8)**: loaded at &8000 and entered there in User mode
  with R0 the command line, R1 its tail, R2 and R8 the entry, R4 the load
  address, R12 and R13 &80000000 ("address extinction"), R14 the
  program-return trap.
- **Load-and-execute file**: loaded at its load address (at least
  &8000), entered at its execution address (which must be inside it),
  registers as above.
- **Utility (&FFC)**: a block of the task's heap, the code after a
  24-byte save area and 1 KB of workspace after it; entered with R0 the
  command line, R1 the tail, R12 the workspace, R13 its top, R14 the
  utility-return trap.

Interrupts (the interpreted I and F bits) are enabled at entry. The file
is found through `Run$Path` (OS_FSControl 37).

### The slot (memory limit)

`c/loader`, `loader_slot`; `c/bridge`, `slot_size`:

- Outside the desktop the slot is the whole space up to `limit`.
- Under the desktop (Wimp_ReadSysInfo 0 non-zero) it is the slot the task
  set with `*WimpSlot` before running the program (read with native
  Wimp_SlotSize, R0 = -1), never less than the image; with none set, the
  image plus 1 MB.
- **Wimp_SlotSize** and **Wimp_Extend 15** from 32-bit code are answered
  by the bridge: the slot grows and shrinks within &8000 to `limit` in
  whole pages, never below the loaded image; the memory limit
  (environment handler 0) follows the application space end (handler 14)
  when the two were equal, as the 32-bit Wimp does. R2, the free pool, is
  OS_ReadDynamicArea 6's free RAM capped at &FFFFF000.
- **OS_ReadDynamicArea -1** (application space) answers &8000, the slot
  size and the maximum (`limit` - &8000).

Pages in application space are given as touched, so a large slot costs
nothing until used.

### The shared 32-bit module area

`h/area`, `c/area`; kernel side `Sources/Kernel/h/area32`,
`Sources/Kernel/c/area32`.

- &0200_0000 to &0300_0000, below 64 MB so that 26-bit code can reach
  it. One set of pages mapped at the same addresses in every address space
  (the kernel's level 3 tables are shared), so a pointer into it means the
  same in every task. Pages are given as first touched and last as long as
  the machine.
- The pages are data: read-write at EL0 and EL1 and **never executable**.
  No code in the area runs on the CPU; the translator interprets or
  translates it inside a task.
- Layout: a header (`area_t`) in the first 64 KB, then an OS_Heap heap
  (5.30's heap manager, `c/heapman`) to the end.

The header holds: a magic word ("RA32") and state; the **lock** (owner
task id, depth, contended flag); the four OS_ReadSysInfo 6 words that
belong to the 32-bit world (CLibCounter, RISCOSLibWord, CLibWord,
FPEAnchor); the table of 64 modules (base, size, private word, SWI chunk,
title, code range, 26-bit flag, listed image); the 32-bit undefined
instruction vector and its pass-on trap; the six Wimp filters; 64 ticker
events; 32 vector claims; 32 transient callbacks; 32 ResourceFS blocks
registered from the area; and the code generation counter.

The first task to attach lays the area out (compare-and-swap on `state`);
others wait on a shared futex until it is ready (`area_attach`).
`*Translate -reset` clears it so the next task lays it out again.

A native task linked over &0200_0000 to &0300_0000 (a non-PIE native
binary) has the area taken out of its space and is refused OS_Module32 0
(`Sources/Kernel/h/process`, `no_area32`); 32-bit code never runs in such
a task.

### The 32-bit world's RMA

From translated code:

- OS_Module 6 (Claim), 7 (Free), 13 (ExtendBlock), 24 (ClaimAligned) and
  5 (RMADesc) work on the shared area's heap (`c/bridge`, `module_swi`).
  Errors: &101 "No room in RMA", &117 "Bad alignment request", &101 "Not
  a heap block".
- OS_ReadDynamicArea 1 (and with bit 7) answers the shared area: base
  &0200_0000, size and maximum &0100_0000.
- The word before a module's base holds its size, as an RMA block's size
  word did on 32-bit RISC OS (the area's heap blocks have their size
  word, `mod32_add_area`).

Every heap of the 32-bit world (the shared area's and each task's) is
5.30's heap manager ported (`c/heapman`): 4-byte granules, blocks with a
header word, as 32-bit code expects, not the native kernel's 16-byte
granules (`Doc/Interface/ABI`, "Heaps").

### The screen

Each translated task has the bank the display shows mapped at
&0400_0000 (`SCREEN32_BASE`), so a 32-bit program that writes to the
screen memory directly writes where the display is (`ReadMe`, "The screen
and the VDU variables"). The bridge reports that address (chapter 4):
OS_ReadVduVariables' ScreenStart and DisplayStart, OS_ReadModeVariable
148 and 149, and OS_ReadDynamicArea 2.

### Page zero

- For 32-bit code the page at &0 is RISC OS 5.30's compatibility page,
  read-only: &FDFDFDFD four times, "!!!!NULL.POINTER.DEREFERENCE!!!!",
  then zeros, so a NULL read gives what it gave on 5.30 rather than an
  abort; writes still fault (`Sources/Kernel/h/area32`).
- A 26-bit program asks for its own RAM there with OS_Module32 4: &0 to
  &7FFF read-write and zeroed (`PAGE_ZERO_26_SIZE`), as 26-bit RISC OS's
  page zero and ScratchSpace were (`Sources/Kernel/c/area32`,
  `area32_page_zero`; `c/bridge`, `bridge_set_abi`). The 26-bit
  SharedCLibrary keeps words at &FEC and &FF0.
- A 26-bit module called from a 26-bit task sees that task's page zero;
  from a 32-bit task or the host, the read-only page.

### Pointers passed to native SWIs

The bridge widens each of R0 to R9 to 64 bits **unsigned** (zero
extension), except that it sign-extends:

- any value from &FFFFF000 to &FFFFFFFF (-4096 to -1), RISC OS's "read
  it", "none" and "default" values;
- OS_ChangeDynamicArea R1 and OS_Heap R3, which the SWI definitions call
  signed 64-bit.

(`c/bridge`, `signed_input`.) Because the last page below 4 GB is never
one a program can use, no real address is mistaken for a negative value.

A 32-bit pointer therefore reaches the native SWI as the same address,
and the native SWI dereferences it in the caller's address space. There
is no separate validation by the bridge: a bad pointer faults in the
native SWI as it would for a native caller, and the error comes back to
the program as a SWI error. Results are cut to their low 32 bits; where a
native SWI returns a pointer above 4 GB that 32-bit code must read, the
bridge copies the data below 4 GB (error blocks, task names, hostents,
MIME extension lists; chapter 4).

Structures whose layout differs between 5.30 (ILP32) and the native
interface (LP64, 8-byte pointers) are converted by the bridge for the
SWIs listed in chapter 4.

### Dynamic areas

Translated code may call OS_DynamicArea; the call goes to the native
kernel unchanged (only R1 of OS_ChangeDynamicArea is sign-extended).
Dynamic areas are placed in the shared window below 4 GB, &B000_0000 to
&1_0000_0000 (`Sources/Kernel/h/dynamicarea`, `DA_BASE`; `SHARED_END`),
unless the creator sets the RiscOS-64 flag `DA_HIGH`, bit 32 of R4,
which no 32-bit caller can set; so every area a translated program
creates is reachable by 32-bit code (`Sources/Kernel/c/dynamicarea`,
`allocate_space`). Native modules that need large areas ask for
`DA_HIGH` to leave the low window to 26-bit and 32-bit programs. The
kernel does not honour some 5.30 flags (doubly mapped, sparse, bound,
cache policy, DMA, abortable, PMP: `DA_REFUSED`); that is the kernel
volume's subject.

The JIT's own memory (chapter 2) and the translate-ahead workers' stacks
are in the task's private range above 4 GB (&40_0000_0000 and
&40_2000_0000), out of reach of guest addresses.

## Related

- Chapter 4 for each SWI whose answer the bridge converts.
- Chapter 5 for what lives in the shared area and its lock.
- `Doc/Interface/ABI`, "Address space" and "Heaps".
