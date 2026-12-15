# 2. The native ABI

## Introduction

This chapter gives the rules native AArch64 code follows to call the kernel and to
be called by it: how a SWI is issued and returns, how 32-bit values sit in 64-bit
registers, how structures change shape, the 64-bit module format and its entry
points, and the ELF programs the kernel runs. Translated 26-bit and 32-bit code
follows volume 2 instead.

## Overview

| | RISC OS 5.30 | RiscOS-64 |
|---|---|---|
| SWI instruction | `SWI &n` (number in the instruction) | `SVC #0`, number in X10 |
| Parameters | R0 to R9 | X0 to X9 |
| Error | V set, R0 -> error block | V set, X0 -> error block |
| Result flags | N, Z, C, V in the PSR | N, Z, C, V in NZCV (bits 31 to 28, the same positions) |
| Privileged stack | one SVC stack | the calling thread's own kernel stack, 128 KB |
| Module format | 32-bit offsets, ARM code | the same header, AArch64 code, flags table required |
| Module statics | copied into the RMA by the CMHG veneers | the module's own writable segment |
| Programs | Absolute (`&FF8`) at &8000 | AArch64 ELF executables at &8000 |

## Technical details

### Processor state and registers

From `Doc/Interface/ABI` ("Processor state", "Registers and the C calling convention"),
checked against the code cited:

- **Byte order:** little-endian only.
- **Privilege:** programs run at EL0, the kernel and modules at EL1. There are no
  modes to switch between, so privileged code may issue a SWI from any context; a SWI
  that is not safe from an interrupt handler is still not safe, as a property of the
  SWI.
- **Calling standard:** AAPCS64 for all C code, with these additions:
  - **X18** is the current CPU's per-CPU block whenever a CPU is at EL1. Everything is
    compiled with `-ffixed-x18`, and no code outside the kernel may read or write X18.
    It belongs to the CPU, not the thread: a thread with interrupts enabled may move
    to another CPU between any two instructions (`Sources/Kernel/h/cpu`).
  - **TPIDR_EL0** is a program thread's thread-local storage pointer, saved and
    restored with the thread (OS_Thread 0 sets it, R4).
  - **TPIDR_EL1** is the kernel's (the per-CPU block, for the exception vectors).
  - **CONTEXTIDR_EL1** holds the running thread's id, written at every switch. Module
    code reads it without a SWI through KernelLib's `_kernel_thread_handle` (one
    `MRS`); EL0 cannot read it and asks OS_Thread 4 (`Sources/Kernel/h/thread`,
    `thread_handle_set`).
  - **X29**: privileged code keeps the frame chain, in leaf functions too
    (`-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer`), so the debugger,
    `*Threads` and crash reports can walk any stack.
  - **Floating point and SIMD:** privileged code is compiled `-mgeneral-regs-only`
    and may use the V registers only inside an OS_SIMD claim (chapter 13). Programs
    may use them freely; the kernel saves them per thread (`thread_t.fp`).
- **Alignment:** unaligned accesses to normal memory are allowed once the MMU is on.
  Privileged code is compiled `-mstrict-align` because it may run before the MMU is.
- **Data model:** LP64. `int` is 32 bits; `long`, `long long` and pointers 64. `char`
  is unsigned. A "word" in RiscOS-64 documents is 64 bits; where the RISC OS 5.30 PRM
  says "word", read "32-bit value" unless the SWI's definition widens it.

### Issuing a SWI

A SWI is `SVC #0` with the SWI number in X10 and R0 to R9 in X0 to X9:

```asm
        mov     x0, #'A'
        mov     x10, #0x20000          // XOS_WriteC (&00 with the X bit)
        svc     #0
        b.vs    error                  // V set: X0 points to an error block
```

The number cannot travel in the instruction because SVC's immediate is 16 bits and a
RISC OS SWI number is 24, with the X bit at bit 17. X10 was free for it, because
RISC OS SWI parameters have only ever been R0 to R9. Other SVC immediates are the
kernel's; a program must not use them (`Doc/Interface/ABI`, "SWIs").

What the kernel does with the call (`Sources/Kernel/c/swi`, `call()` and
`swi_dispatch()`; `Sources/Kernel/c/exception`, `from_program()`):

1. An `SVC #0` from EL0 or EL1 enters `swi_dispatch`. From a task that has a
   subsystem (a Linux program), an `SVC #0` from the foreign code goes to the
   subsystem instead (volume 5).
2. The low 24 bits of X10 are kept and the X bit (`&20000`) is taken off.
3. Numbers below &200 are the kernel's own, from the table `Tools/swigen` builds
   from `Sources/Kernel/SWIs`; &100 to &1FF are OS_WriteI. A kernel number with no
   definition gives error &1E6, "SWI &n not known".
4. For a kernel SWI, the dispatcher looks up the SWI's (or its reason's) safety level
   and interrupt state. It sets interrupts as the definition says (off, as the
   caller had them, or on), and takes the RISC OS lock for any level below SAFE. The
   handler never does either itself.
5. A number of &200 or more belongs to the module whose SWI chunk contains it. It is
   called with the caller's interrupt state, holding the RISC OS lock unless the
   module is SMP-safe (chapter 5). A chunk no module provides gives "SWI not known".
   A chunk belonging to a 32-bit module gives error &1E6, "SWI &n is <module>'s, a
   32-bit module, which only 32-bit code can call yet".
6. On the way back to a program (EL0), if transient callbacks are waiting and the
   RISC OS lock is free, the kernel takes and releases the lock so that they run
   (chapter 5). On a real-time thread it hands them to the kernel's callback thread
   instead.
7. A kernel error is translated through the kernel's Messages file if the caller had
   interrupts on; a caller with interrupts off keeps the English.
8. As RISC OS 5.30 does, an error pointer below &4000 or not word-aligned is replaced
   by error &116, "SWI &n returned a bad error pointer", except from
   XOS_GenerateError.
9. An error block a program cannot read (the kernel's own memory) is copied into a
   per-thread block in the RMA, so X0 always points at memory the program can read.

### Registers and flags on return

- **In:** X0 to X9 are R0 to R9; X10 is the SWI number.
- **Out:** X0 to X9 as the SWI documents. Every other general register, SP, and all
  floating-point and SIMD state are preserved. The registers a SWI does not list as
  outputs are preserved.
- **NZCV:** V set means X0 points to an error block. C, Z and N are as the SWI
  documents, and otherwise the caller's: a kernel handler sets C explicitly when its
  definition says so; a module's SWI returns all four as its handler left them
  (`call()` in `Sources/Kernel/c/swi`). The flag bits are bits 31 to 28 of NZCV, the
  positions they held in the 32-bit PSR, so `_swix`'s `_OUT(_FLAGS)` and the `_C`,
  `_Z`, `_N` masks keep their values.

### Errors without the X bit

With the X bit clear, an error goes to the calling program's error handler (set by
OS_ChangeEnvironment 6), as on RISC OS 5.30 (`process_error`, `Sources/Kernel/c/process`).
The kernel's own threads have no error handler: a kernel thread or module code that
calls a SWI without the X bit and gets an error stops the CPU, after logging the
SWI, the error and the CPU. **Module code must always use the X form.**

### Interrupted SWIs and restarting

For a program's SWI the kernel keeps the registers it was called with
(`thread_t.swi_in`). If the SWI returns "Interrupted" (&459) and a signal is waiting,
the call may be started again once the signal handler returns, as the handler's
SA_RESTART flag says (`swi_dispatch`, `Sources/Kernel/h/signal`). Some waits are never
restarted (OS_Clock 3 says so). See chapter 7.

### 32-bit values in 64-bit registers

From `Doc/Interface/ABI` ("32-bit values in 64-bit registers"):

- Each SWI parameter is either 64-bit (an address, or a size, length or offset the
  SWI's definition widens) or 32-bit (a handle, file type, reason code, flags word,
  colour, coordinate). The SWI definitions give every register's width (chapter 11).
- A 32-bit parameter uses only the low 32 bits; the upper 32 are undefined on entry,
  matching AAPCS64 for an `int` argument.
- A 32-bit result is zero-extended if unsigned and sign-extended if signed.
- **A 64-bit parameter with a special value must be passed as a 64-bit value.** The
  usual case is -1 for "read the current value": an `int` -1 passed through `_swix`
  arrives as `&00000000FFFFFFFF`. This is the commonest porting bug (chapter 13).

### Error blocks

Unchanged: a 4-byte aligned block of a 32-bit error number followed by a
zero-terminated message, 256 bytes in all.

```c
typedef struct { int errnum; char errmess[252]; } _kernel_oserror;
```

### Blocks and structures in memory

A block passed to a SWI, a Wimp message or any other structure passed between
programs keeps its 32-bit layout except for fields that hold addresses
(`Doc/Interface/ABI`, "Blocks and structures in memory"):

1. A field that holds an address becomes 8 bytes, aligned to 8. The fields after it
   move to make room, and padding is added before it where needed.
2. A size, length or offset stays 32 bits unless the SWI's definition widens it;
   widening is decided SWI by SWI.
3. Every other field (numbers, handles, flags, coordinates, colours, characters,
   times) keeps its width and meaning.
4. A list ended by -1 or 0 that holds addresses becomes a list of 8-byte entries.
5. Structures with a layout fixed outside the machine (disc formats, file formats,
   sprites, fonts, network packets, CMOS) never change.

Examples in the kernel: OS_ReadVduVariables' ScreenStart (148) and DisplayStart (149)
are 8 bytes each, aligned to 8 from the start of the block, and the values after
them move up (`Sources/Kernel/SWIs`, &31).

**Handles are 32 bits for ever.** Window, icon, task, file, font, message, thread and
every other handle stays a 32-bit opaque value, and no implementation may hand out an
address as a handle. Wimp messages stay at most 256 bytes with their 20-byte header.

### The 64-bit module format

A RiscOS-64 module is a RISC OS module with AArch64 code. Source:
`Sources/Kernel/c/module` (header offsets `H_START` to `H_FLAGS`, flags `MF_*`,
`load` checks), `Tools/cmhg/c/cmhg`, `Tools/modlink`.

#### The header

The 13 words at the start keep their RISC OS meanings and remain 32-bit offsets
from the module's start (so a module is under 4 GB). An offset of 0 means "none".

| Offset | Field | Notes |
|---|---|---|
| +0 | Start | Entered at EL0 as an application, for a runnable module |
| +4 | Initialisation | Top bit set means squeezed (handed to the translator) |
| +8 | Finalisation | |
| +12 | Service call handler | Ursula format required for a table (below) |
| +16 | Title string | |
| +20 | Help string | |
| +24 | Help and command keyword table | |
| +28 | SWI chunk base | Chunk of 64 SWIs |
| +32 | SWI handler | |
| +36 | SWI decoding table | Prefix, then names, ended by an empty name |
| +40 | SWI decoding code | |
| +44 | Messages filename | Must be word-aligned, as on RISC OS 5.30 |
| +48 | **Flags table** | **Required** |

#### The flags table

The flags table is required. The kernel refuses a module whose flags table is
missing, too short, or whose first word is not AArch64-and-not-32-bit
(`Sources/Kernel/c/module`, around `flags_at`).

| Offset | Content |
|---|---|
| +0 | Flags word (below) |
| +4 | Offset of the writable segment, 4 KB aligned |
| +8 | Size of the writable segment's initialised data in the file |
| +12 | Size of zero-initialised data after it (not in the file) |
| +16 | Offset of the relocation table, or 0 |
| +20 | Number of relocation entries |

| Bit | Name | Meaning |
|---|---|---|
| 0 | ModuleFlag_32bit | Must be **clear** (so 32-bit RISC OS will not try to run it) |
| 1 | ModuleFlag_AArch64 | Must be **set**. RiscOS-64's own bit |
| 2 | | Reserved, 0 |
| 3 | Multiple instances | Without it, OS_Module 14 refuses a second instance with &109 |
| 4 | ModuleFlag_SMPSafe | Every entry may be called on several CPUs at once; the kernel calls the module's SWIs and vector claims without the RISC OS lock (chapter 5) |

A module whose flags word says 32-bit and not AArch64 is RISC OS 5's, and is handed
to the translator; so is a module with neither bit (a 26-bit one) and a squeezed
one. See volume 2.

`Tools/cmhg` writes the flags table: bit 1 always, bit 4 for the CMHG keyword
`module-is-smp-safe:` and bit 3 for `module-allows-instances:`. `Tools/modlink` fills
in the five words after the flags from GNU ld's output.

#### Layout and relocation

- In the file: header, code, read-only data, relocation table, padding to 4 KB,
  initialised data. In memory: the same, then the zero-initialised data.
- The module is linked to run at address 0 and reaches its data PC-relatively, so code
  needs no fixing. Each relocation entry is a 32-bit offset of a 64-bit word in the
  writable segment to which the load address is added; the kernel applies them when
  it loads the module, before initialisation.
- Every module runs from the module area (&8000_0000, 256 MB), loaded there from the
  ROM, a file or memory. Code and read-only data are mapped read-only and executable
  at EL0 and EL1; the writable segment is read-write and never executable. Nothing
  runs in place: OS_Module 10's RMA block is copied into the module area and freed.
- The page before a module holds its size in its last word, so the RISC OS habit of
  reading a module's size at base - 4 still works. It is read-only.
- There is no copying of static data into the RMA. A module's statics *are* its
  writable segment, which is why a module may have only one instance unless it sets
  bit 3 and keeps per-instance state where its private word points.

#### Entry points

Every entry is called with `BLR` and returns with `RET`, on the calling thread's
kernel stack, 16-byte aligned. X12 holds the private word pointer, as R12 did. An
error is returned with V set and X0 pointing to the error block. The kernel's call
(`module_entry` in `Sources/Kernel/s/modcall`) loads X0 to X12 from a block, calls the
entry, stores X0 to X9 back and returns NZCV; it relies on the entry keeping X19 to
X29 and SP. `Doc/Interface/ABI` asks entries to preserve X0 to X11, X13 to X15 and
X18 to X29 unless the entry's description says otherwise, and allows X12, X16, X17,
X30 and the flags to be corrupted.

| Entry | Registers on entry | Source |
|---|---|---|
| Initialisation | X10 = environment string, X11 = number of instances already started (0 for the first; there are no podules), X12 = private word pointer | `call_init` |
| Finalisation | X10 = 1 (fatal), X11 = the instance's index, X12 = private word pointer. A module may refuse with V set | `call_final` |
| Service call | X1 = service number (set to 0 to claim), X0 and X2 to X9 as the service defines, X12 = private word pointer | `services_add`, `module_service` |
| SWI handler | X0 to X9 = the caller's registers, X10 = the SWI number as called, X11 = offset in the chunk (0 to 63), X12 = private word pointer. The NZCV it leaves is returned to the caller | `call_swi` |
| * Command | X0 = command tail, X1 = parameter count, X12 = private word pointer | `Sources/Kernel/c/cli` |
| Start | Entered at EL0 in a task of its own, like any application | `Sources/Kernel/c/process` |

**Service call table.** The Ursula fast-service format is kept, with `NOP`
(`&D503201F`) in place of `MOV R0,R0`: if the service entry's first instruction is
NOP and the word before the entry is non-zero, that word is the offset of the table
(flags word, offset of the handler, the service numbers, 0). The service entry is
called only once the instance's initialisation has succeeded.

**Initialisation and finalisation run holding the RISC OS lock** for every module,
SMP-safe or not, and so do service calls: the chain, the instances and the service
list are guarded by it (`Sources/Kernel/h/module`). They are also run as the module's
own work, not the calling program's: memory checks during them treat the module's
own memory as reachable (`module_own_call`).

**Finalisation and workers.** After an instance's finalisation the kernel stops every
OS_Worker thread it left running whose routine is in its code and whose R12 is its
private word; with the last instance, every worker in its code (`workers_module_gone`,
`Sources/Kernel/h/worker`).

**Deleting an SMP-safe module** first takes its SWI chunk out of the table, then waits
for every SWI already running in it to return (`swis_unregister`).

#### Handlers registered with the kernel

| Handler | Entry conditions | Source |
|---|---|---|
| Vector claimant (OS_Claim, OS_AddToVector) | X0 to X9 as the vector defines, X12 = the value registered, X30 = where to pass the call on, and the 16 bytes at SP hold where to return if it claims. Pass on: `RET`. Claim: `LDR X30, [SP], #16` then `RET`. V and C are clear on entry. A claimant in an SMP-safe module's code is called without the RISC OS lock; any other with it | `Sources/Kernel/s/modcall` (`vector_entry`), `Sources/Kernel/c/vectors` |
| Device interrupt (OS_ClaimDeviceVector) | At EL1 with interrupts off, X0 = device number, X12 = value registered, on the legacy interrupt thread of the CPU the device interrupted, holding the RISC OS lock. Claims or passes on as a vector claimant, for a shared device (bit 31 of R0 at registration) | `Sources/Kernel/c/devices` |
| Transient callback (OS_AddCallBack), ticker (OS_CallAfter, OS_CallEvery), event | X12 = value registered, X30 = return address. Callbacks run inside the compatibility domain as the last hold on the RISC OS lock is let go (chapter 5); tickers run on a CPU's timer thread (chapter 4) | `Sources/Kernel/h/callback`, `h/timers` |
| Worker routine (OS_Worker) | At EL1, X0 = the worker's handle, X12 = its R12, without the RISC OS lock; may wait | `Sources/Kernel/c/worker` |

#### C modules: CMHG and the veneers

C handlers keep their CMHG prototypes. `_kernel_swi_regs` widens to

```c
typedef struct { long r[10]; } _kernel_swi_regs;
```

(`Sources/Lib/KernelLib/h/kernel`). `Tools/cmhg` reads existing CMHG description
files and writes the header, the veneers and the C header. Keywords RiscOS-64 adds or
reads differently:

| Keyword | Effect |
|---|---|
| `module-is-smp-safe:` | Sets flags bit 4 |
| `module-allows-instances:` | Sets flags bit 3 |
| `module-is-runnable:` | As RISC OS |

Any keyword cmhg does not know is an error ("'x:' is not supported yet"). Modules link
KernelLib (`Sources/Lib/KernelLib`), never CLib.

### ELF programs

A native program is an AArch64 ELF executable, 64-bit and little-endian
(`Sources/Kernel/h/elf`, `c/elf`).

- **Where it runs.** Linked to run in application space at &8000 (`Tools/mk`
  program/ld). A program too big for the lower range may be linked at &0300_0000 with
  CLib's `-appspace-high` (chapter 8). Position-independent executables are placed in
  the private range above 4 GB.
- **Loading.** Each loadable segment is mapped from the file's pages as the program
  touches it, or copied where the filing system cannot lend its pages; mapped as its
  flags say, never both writable and executable; what the file does not fill is
  zeroed.
- **Dynamic linking.** A program that names an interpreter (`PT_INTERP`) has it loaded
  too, into the private range above 4 GB, and the task begins in the interpreter (the
  dynamic loader).
- **The start.** The kernel lays out the AArch64 System V start at the top of the
  stack: argc, argv (split from the command line as the C library splits it, or the
  argv given to OS_Process 1 with attribute bit 6), envp, and the auxiliary vector
  (AT_PHDR, AT_PHENT, AT_PHNUM, AT_PAGESZ, AT_BASE, AT_FLAGS, AT_ENTRY, AT_UID,
  AT_EUID, AT_GID, AT_EGID, AT_PLATFORM, AT_HWCAP, AT_CLKTCK, AT_SECURE, AT_RANDOM),
  with Linux's HWCAP bits. SP starts at argc.
- **The C library.** Programs link CLib (`Sources/Lib/CLib`): musl with the RISC OS
  layer. They do not link KernelLib, and there is no SharedCLibrary module for native
  code. Native applications use OS_Thread, OS_Futex and OS_Process directly for their
  own threads; the POSIX interfaces are for ported software.
- **RISC OS environment.** OS_GetEnv gives the command line, the memory limit and the
  start time as on RISC OS 5.30; the handlers of OS_ChangeEnvironment are the task's.
- **Starting.** FileSwitch's `*Run` of an ELF file calls OS_Process 0 (RunELF); a
  program starts another with OS_Process 1 (chapter 3).

## Service calls

The ABI introduces none. Service_ModulePreInit is issued before a module's first
initialisation with R0 = its base and R2 = its size (`call_init`).

## SWI calls

| SWI | Relevance |
|---|---|
| OS_CallASWIR12 (&71) | Still exists: calls the SWI in X12 with that SWI's own X bit. OS_CallASWI (&6F) is withdrawn, because every SWI number now travels in a register |
| OS_Module (&1E) | Loads, starts and kills modules in the format above |
| OS_GenerateError (&2B) | XOS_GenerateError may be given anything in R0 |
| OS_SynchroniseCodeAreas (&6E) | For code a program makes; memory OS_VM makes executable needs no call |

## * Commands

None specific to the ABI.

## Programmer notes

- Use the X form of every SWI in module code: an error without it stops the CPU.
- Pass 64-bit -1 where a 64-bit register means "read": cast to `long` or use
  `(intptr_t)-1` in `_swix` calls.
- Never hold an address in a 32-bit field, a handle or an `int`.
- A C module that relied on per-instance static data must set
  `module-allows-instances:` only once it keeps that data where its private word
  points.

## Related

- [Chapter 5](05-Multicore-and-SMP.md): which entries run under the RISC OS lock.
- [Chapter 13](13-Programmer-Notes.md): porting a 32-bit module.
- `Doc/Interface/ABI` (design), `Tools/ReadMe` (cmhg, swigen, modlink).
