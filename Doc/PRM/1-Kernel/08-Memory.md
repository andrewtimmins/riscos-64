# 8. Memory

## Introduction

RISC OS 5.30 has one application slot at &8000 that the Wimp swaps between tasks, and
one address space shared by everything. RiscOS-64 gives every task an address space of
its own, tagged with an address-space identifier (ASID), and keeps a **shared space**
mapped identically in every one, so that what one program hands another an address in
(module workspace, the RMA, dynamic areas) is still there. This chapter gives the
address map, application space, dynamic areas, OS_VM and how address spaces work.

## Overview

4 KB pages; 48-bit virtual addresses. Each task's own mappings are in its TTBR0_EL1
table, tagged with its ASID; the kernel's half (TTBR1_EL1) is shared by all. Writable
pages are never executable at EL1 (SCTLR_EL1.WXN).

| Range | What | Who sees it | Source |
|---|---|---|---|
| &0000_0000 to &0000_7FFF | Never mapped: a null pointer faults. In translated tasks only, &0000 to &0FFF is RISC OS 5.30's read-only page-zero compatibility page | | `Doc/Interface/ABI`; `Sources/Kernel/c/area32` |
| &0000_8000 to &01FF_FFFF | **Application space, lower range**: OS_GetEnv's limit (32 MB less 32 KB) | The task | `Sources/Kernel/h/process` (`APP_BASE`, `APP_DEFAULT_SIZE`) |
| &0200_0000 to &02FF_FFFF | The shared 32-bit module area (16 MB): the RMA of the 32-bit world, read-write, never executable | Every address space, the kernel's threads included | `h/memmap` (`AREA32_BASE`) |
| &0300_0000 to &7FFF_FFFF | **Application space, upper range**. A native task has only what its ELF segments put there (CLib's `-appspace-high` layout); a touch above that aborts, as beyond the slot on 5.30 | The task | `h/process` (`APP_UPPER_BASE`, `APP_UPPER_END_NATIVE`) |
| &0300_0000 to &03FF_FFFF | The upper range of a translated task, all of it paged in as touched | Translated tasks | `APP_UPPER_END_TRANSLATED` |
| &0400_0000 to &05FF_FFFF | The screen as 32-bit code sees it (the bank on show) | Translated tasks only | `SCREEN32_BASE` |
| &8000_0000 to &8FFF_FFFF | **Module area** (256 MB): modules' code read-only and executable at EL0 and EL1; their writable data, never executable | Shared | `MODULES_BASE` |
| &9000_0000 to &AFFF_FFFF | **RMA** (up to 512 MB): read-write at EL0 and EL1, never executable | Shared | `RMA_BASE`, `RMA_MAX` |
| &B000_0000 to &FFFF_FFFF | **Dynamic areas** | Shared | |
| &1_0000_0000 upwards | **The private range**: OS_VM, mmap, shared libraries, thread stacks, PIE programs, the dynamic loader | The task | `Sources/Kernel/h/vm` |
| &7F00_0000_0000 to &7F7F_FFFF_FFFF | **Dynamic areas for native code** (OS_DynamicArea flag bit 32), carved out of every private range | Shared | `SHARED_HIGH_BASE` |
| &FFFF_0000_0000_0000 | Every RAM page (the linear map), read-write, never executable | EL1 | `LINEAR_BASE` |
| &FFFF_8000_0000_0000 | Devices (RISCOS_MapInIO, OS_Memory 13) | EL1 | `IO_BASE` |
| &FFFF_FC00_0000_0000 | Files' pages mapped for privileged code (OS_VM 8), 1 GB | EL1 | `SHAREDMAP_BASE` |
| &FFFF_FD00_0000_0000 | The screen's framestore, not cached | EL1 | `SCREEN_BASE` |
| &FFFF_FE00_0000_0000 | The system heap (256 MB): the kernel's own structures | EL1 | `SYSHEAP_BASE` |
| &FFFF_FF00_0000_0000 | Kernel stacks: 64 KB each in a 128 KB slot, the lower 64 KB unmapped as a guard | EL1 | `STACKS_BASE` |
| &FFFF_FF80_0000_0000 | The OS image (the HAL, then the kernel) | EL1 | `IMAGE_BASE` |

Everything a 32-bit program may be handed an address in is below 4 GB, so its pointers
can be used without translation; only blocks need converting (volume 2).

## Technical details

### Application space

- Paged in as touched: a fault on a page below the limit that is not mapped yet maps a
  zeroed one, so a program may be given more than it uses
  (`Sources/Kernel/h/process`). The stack starts at the limit and grows down.
- Each task has its own; nothing is swapped between tasks. OS_GetEnv's memory limit
  describes the lower range only, which RISC OS programs take as one contiguous space;
  the upper range is not counted in it (`Sources/Kernel/h/process`).
- A native program too big for the lower range is linked at &0300_0000 with CLib's
  `-appspace-high`; a native task wanting more again uses OS_VM.
- Fork shares every page copy-on-write: each is made read-only in both and counted
  twice, and the first to write gets a copy; a page only one still holds is made
  writable again without copying (OS_Process 11).

### The shared space and the module area

- The module area, the RMA and dynamic areas below 4 GB are mapped at the same
  addresses in every address space through one shared set of translation tables, so a
  page mapped there is mapped for everyone at once.
- **The RMA holds data only.** OS_Module 6 and its relatives return memory that
  applications and modules can read and write, never execute. Privileged code that
  builds code at run time asks OS_VM for memory it can protect executable.
- OS_Heap keeps the 32-bit format with 16-byte granules, so blocks are 16-byte aligned
  when the heap is. A call with bit 31 of R0 set is 32-bit code's (through the
  translator) and gets 5.30's 4-byte granules.

### Dynamic areas

From `Sources/Kernel/SWIs` (&66) and `Sources/Kernel/c/dynamicarea`:

- A dynamic area is a run of the shared space a module asks for by name, which grows as
  it needs to and is seen at the same address by every task. It **reserves address
  space up to its maximum when made**, so growing never moves it.
- **Flag bit 32** (RiscOS-64's own, `DA_HIGH`): the area is for native 64-bit code
  alone and goes in the second shared window above 4 GB, leaving the space below 4 GB
  for 26- and 32-bit programs. RISC OS 5.30's R4 is 32 bits, so no 26- or 32-bit
  caller can set it. tmpfs, RAM discs and the Panfrost GPU pool use it.
- An area is never writable and executable at once. Access 2 ("none at EL0") and the
  flags for uncached, doubly mapped, sparse, specific physical pages, DMA, abortable or
  physical-pool memory are refused; the reasons for physical memory pools (21 to 25),
  sparse areas (9, 10) and renumbering (4) are not answered.
- Dynamic areas have no owning task and are not counted against any task in
  OS_Process 16.

### OS_VM: the private range

Source: `Sources/Kernel/c/osvm`, `c/vm`; full entry
[OS_VM](11-SWIs-New.md#os_vm-swi-86).

The private range, from 4 GB up to the top of the 48-bit user space (less the shared
window at &7F00_0000_0000), is where a POSIX program's `mmap`, `munmap` and `mprotect`
land. Addresses come in two steps:

1. **Reserve** (0) takes addresses and nothing else; a reservation never committed is
   also how a guard is made.
2. **Commit** (2) gives some of them memory. Each page is given memory, zeroed, as it is
   first touched, so committing more than is used costs only the bookkeeping.

Then Release (1), Decommit (3), Protect (4), Query (5), MapFile (6, `mmap` of a file,
private or shared, optionally populated at once), Sync (7, `msync`), and for privileged
code only MapShared (8) and UnmapShared (9), which map a file's page-cache pages
read-write at EL1 in the kernel's half for the Wimp's surfaces.

**Writable and executable.** A RISC OS program may never have memory writable and
executable at once (&4E5); it writes code, then protects it executable, and the kernel
makes the caches agree. A POSIX program (one started through a dynamic loader, or a
subsystem's) **may**, as Linux allows, because JITs need it; it keeps its instruction
cache right itself (`wx_allowed` in `Sources/Kernel/c/vm`). The SWI definitions' note
that W+X is always refused predates this.

RLIMIT_AS (OS_Process 17) limits what OS_VM has reserved for a task.

### Address spaces and ASIDs

Source: `Sources/Kernel/c/mmu`, `h/mmu`.

- Each task's address space is its own TTBR0 table tagged with an ASID; its shared
  space is the same tables as every other's.
- The kernel uses 16-bit ASIDs if the CPU has them (ID_AA64MMFR0_EL1.ASIDBits) and 8-bit
  otherwise; ASID 0 is the shared space alone. An ASID is freed with its space, and its
  TLB entries are invalidated on every CPU.
- A task's own pages are non-global (tagged); shared-space pages are global.
- The kernel's half is reachable only at EL1. Modules see the shared space and the
  calling task's address space; code that needs another task's memory uses
  OS_Process 12 (CopyBetween).

### Withdrawn memory SWIs

OS_ReadMemMapEntries (&52), OS_SetMemMapEntries (&53), OS_FindMemMapEntries (&60) and
AMBControl (&70) are withdrawn: a page may be mapped in several places at once here,
which a CAM entry per page cannot say, and no task's memory is swapped. OS_Memory 0, 64
and 65 convert between page numbers, logical and physical addresses. See chapter 10.

## Service calls

As RISC OS 5.30 for dynamic areas (Service_DynamicAreaCreate and the rest, issued by the
kernel's dynamic area code).

## SWI calls

| SWI | Status |
|---|---|
| [OS_VM (&86)](11-SWIs-New.md#os_vm-swi-86) | New |
| [OS_DynamicArea (&66)](12-SWIs-Existing.md#os_dynamicarea-swi-66) | Changed: flag bit 32, refused flags and reasons |
| [OS_ChangeDynamicArea (&2A)](12-SWIs-Existing.md#os_changedynamicarea-swi-2a) | Changed |
| [OS_Memory (&68)](12-SWIs-Existing.md#os_memory-swi-68) | Changed |
| [OS_Heap (&1D)](12-SWIs-Existing.md#os_heap-swi-1d) | Changed: 16-byte granules |
| [OS_Module (&1E)](12-SWIs-Existing.md#os_module-swi-1e) | Changed: RMA never executable; modules copied into the module area |
| [OS_AbortTrap (&67)](12-SWIs-Existing.md#os_aborttrap-swi-67) | Changed |
| [OS_ValidateAddress (&3A)](12-SWIs-Existing.md#os_validateaddress-swi-3a) | Changed |

## * Commands

| Command | Effect |
|---|---|
| `*ChangeDynamicArea` | As RISC OS |
| `*DropCaches` | Gives back what the kernel keeps of files nothing has open |
| `*Watch` | Sets a hardware watchpoint for every thread, the kernel's and modules' included |

## Programmer notes

- Never assume an application-space address in one task means anything in another.
- Put data you hand to other tasks in the RMA, a dynamic area, or memory shared through
  OS_VM 6, never in application space.
- Use flag bit 32 for a large dynamic area that only native code uses, to keep the
  space below 4 GB free for translated programs.

## Related

- [Chapter 2](02-Native-ABI.md) (module layout), [chapter 3](03-Tasks.md) (Fork).
- `Doc/Interface/ABI` ("Address space"), `Doc/Interface/Programs` ("Memory").
