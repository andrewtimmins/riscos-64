# 2. The translation pipeline

## Introduction

Translated code is run by two engines that share one CPU state:

- the **interpreter** (`Sources/Programmer/Translator/c/arm`, `h/arm`),
  the reference, which runs every instruction it knows one at a time;
- the **JIT** (`c/jit`, `c/jitgen`, `h/jit`, `h/jitint`, `h/jitgen`,
  `h/a64`), which translates ARM code to AArch64 a basic block at a time
  and hands anything it does not translate to the interpreter.

A third part, **translating ahead** (`c/ahead`), makes blocks on spare
CPUs before the program reaches them. Nothing the JIT does is allowed to
give a different result from the interpreter: an instruction, or a case
of one, that the JIT does not translate ends the block before it and the
interpreter runs it.

## Overview

```mermaid
flowchart TD
    S["arm_run(cpu)"] -->|cpu->runner set| D
    S -->|no JIT| INT["arm_interpret: fetch, decode table[bits 27:20,7:4], execute"]
    D["JIT dispatcher run() (c/jit)"] --> L{"lookup(pc, r26)<br/>hash table"}
    L -->|"made ahead"| V{"ahead_verify:<br/>words unchanged?"}
    V -->|yes| AD["adopt: code map, link exits, ISB"]
    V -->|no| K["kill_block; translate again"]
    L -->|miss| T["translate(): batch of up to 16 blocks<br/>from the same 4 KB page"]
    T --> G["jitgen_block: ARM words to AArch64<br/>in a staging area"]
    G --> P["OS_VM: page RW, copy, page RX<br/>(kernel cleans D-cache, invalidates I-cache)"]
    P --> LK["link exit slots (mode 'on')<br/>queue exit targets for ahead workers"]
    AD --> E
    LK --> E
    L -->|hit| E["enter stub: guest regs into W1-W15,<br/>NZCV, run block"]
    K --> T
    E --> X{"exit reason"}
    X -->|"SLOT: direct branch not linked"| LINK["link slot to target block"] --> L
    X -->|"INDIRECT: jump cache miss"| JC["fill jump cache"] --> L
    X -->|"INTERP: instruction for the interpreter"| ST["arm_step(cpu)"] --> L
    X -->|"CODE: store hit translated code"| CW["code_written: kill overlapping blocks"] --> L
    E -.->|"SVC inline"| SW["swi stub: swi_from_jit -> bridge"] -.-> E
    E -.->|"VFP/FPA inline"| CP["cop stub: cop_from_jit -> arm_step"] -.-> E
```

## Technical details

### The CPU state

Both engines work on one `arm_cpu_t` (`h/arm`):

- `r[0..14]`, the registers of the current mode; R15 is not stored, the
  instruction's address is `pc` and the next one `next`;
- `cpsr`, kept in the **32-bit layout** at all times, even for 26-bit
  code; the 26-bit modes are stored as User, FIQ, IRQ and SVC;
- the banked registers of the other modes (`usr`, `fiq`, `svc`, `irq`,
  `abt`, `und`) and each mode's SPSR;
- `r26` (the 26-bit configuration), `data26` (the 26-bit data
  configuration, address exceptions; never enabled for tasks), `pc_mask`
  (`ARM_R15_PC` = &03FFFFFC for 26-bit, `~3` otherwise);
- `memory`, the host address of guest address 0: **0 in a task**, so a
  guest address is the same address in the task's own AArch64 space;
- the exclusive monitor, `steps` (instructions run), a 16-entry history
  of changes of flow (with `-trace`), the hooks, and the JIT's `runner`
  and `store_watch`;
- VFP state: D0 to D31, the parts of the FPSCR the host's FPCR and FPSR
  do not hold, and `vfp_enabled`.

The interpreter calls five **hooks** (`arm_hooks_t`), all implemented in
`c/bridge` (`bridge_hooks`): `swi` (an SVC), `undefined` (an instruction
it will not run, with a reason), `trap` (a `UDF #imm16` the translator
planted), `address` (26-bit address exception) and `fault` (a data abort
in translated code).

### The interpreter

What it runs: the A32 instruction set of ARMv7-A in User and the
privileged modes, plus ARMv7VE's SDIV and UDIV, without Thumb, Jazelle,
the coprocessors (other than the VFP and FPA paths in chapter 2,
"Floating point") or the Security and Virtualization Extensions
(`h/arm`). Each instruction is cited in the source to ARM DDI 0406C;
where ARMv5 behaviour is relied on, DDI 0100I or DDI 0100E is cited
(for example LDR of an unaligned word returns the aligned word rotated,
`load32_rotated`, v5 A4.1.23).

Decoding (`c/arm`, `arm_init`, `classify`, `execute`):

- one table of 4096 entries indexed by bits 27:20 and 7:4 of the
  instruction, built once at module initialisation and shared by every
  task;
- `cond_ok[16]`, a 16-bit mask per condition, bit *n* set when the
  condition passes with NZCV = *n* (ARM ARM table A8-1); the condition
  check is one shift and mask of the CPSR's top nibble;
- condition 1111 goes to `unconditional` (PLD, PLI, CLREX, DSB/DMB/ISB,
  SETEND LE, the coprocessor forms; BLX immediate is a Thumb entry and is
  undefined); in the 26-bit configuration NV means **never** and the
  instruction is skipped (`execute`).

The run loop (`arm_interpret`) fetches the aligned word at `pc`, sets
`next = (pc + 4) & pc_mask`, executes, records a change of flow if
tracing, sets `pc = next` and counts the step, until a hook sets `stop`.

MRC p15 reads of MIDR (opc2 0) and CTR (opc2 1) are answered in
privileged modes with values describing the interpreter, not the chip:
MIDR &000F0000 (implementer 0, "software use", ARMv7 CPUID scheme) and
CTR &8000C000 (ARMv7 layout, PIPT, no line sizes) (`c/arm`,
`cp15_read`). Other CP15 accesses are undefined.

Undefined-instruction reasons (`arm_why_t`): `ARM_UNDEFINED`, `ARM_FPA`
(coprocessor 1 or 2), `ARM_VFP` (10 or 11), `ARM_COPROCESSOR`,
`ARM_THUMB` (a BX to an odd address, BLX immediate), `ARM_BREAKPOINT`,
`ARM_UNSUPPORTED` (SETEND BE, SRS, RFE and similar).

### Register and flag mapping in translated code

While a block runs (`h/jitgen`; `ReadMe`, "The JIT"):

| Host register | Holds |
|---------------|-------|
| W1 to W15 | guest R0 to R14 (`JIT_HREG(n)` = n + 1) |
| NZCV | guest N, Z, C, V |
| X19 | the `arm_cpu_t` |
| X20 | `memory`, the guest's address 0 (0 in a task) |
| X21 | the `jit_t` |
| X22 | the code map |
| X23 | the jump cache |
| X24 | `steps`, the instruction count |
| X25, X26, X27, X28 | at an exit: reason, guest PC to go on at, extra (slot or address written), bytes written |

Flags map directly: AArch64's ADDS, SUBS, ADCS and SBCS set NZCV as ARM
does (C is NOT borrow on both), and AArch64 condition codes 0 to 14 are
ARM's, so a conditional instruction is skipped with one `B.cond`. ARM's
logical instructions with S set N and Z from the result and C from the
shifter and leave V; the JIT builds those with MRS/MSR NZCV. Guest
addresses are 32 bits zero-extended into X20 (`LDR Wt, [X20, Wn, UXTW]`),
so translated loads and stores see exactly the addresses the interpreter
does. The mode, banked registers and SPSRs stay in `arm_cpu_t`; any
instruction that reads or writes them is left to the interpreter.

### Blocks

A block (`c/jitgen`, `jitgen_block`; `h/jitint`, `block_t`):

- starts at a guest address and runs to the first instruction that may
  change the PC, at most **64 instructions** (`JITGEN_MAX`), and never
  past the end of the 4 KB page it starts on, so it belongs to one page;
- records the configuration it was made for (`r26`); a lookup finds a
  block only for the configuration the CPU is in;
- ends early before an instruction that would need more exit stubs than
  remain (`STUBS_MAX`, 3 per instruction), which starts the next block;
- adds its instruction count to X24 at every exit, so `steps` counts as
  the interpreter's would.

Blocks are made in **batches** (`c/jit`, `translate`): the block asked
for and up to 15 more reached by its direct exits on the same page
(`BATCH` = 16), made in a staging area and copied into the code area
under one pair of OS_VM protection changes. A block the JIT cannot
translate at all is recorded as an "interpreter block" (`n == 0`) that
hands its one instruction to `arm_step`.

What is translated (`c/jitgen`; `ReadMe`): the data-processing
instructions with immediate, immediate-shifted and register-shifted
operands (all sixteen, with and without S, R15 as an operand), MOVW,
MOVT, CLZ, MUL, MLA, MLS, UMULL, UMLAL, SMULL, SMLAL (without S), LDR,
STR, LDRB, STRB (immediate and scaled register, pre- and post-indexed,
with writeback), LDRH, STRH, LDRSB, LDRSH, LDRD, STRD, LDM and STM
without `^`, B, BL, BX, BLX (register), SXTB, UXTB, SXTH, UXTH and
their add forms, REV, REV16, RBIT, UBFX, SBFX, BFI, BFC; an
unconditional SVC, and VFP and FPA instructions, through inline stubs
(below).

What exits to the interpreter (each ends the block before it): a
conditional SVC, UDF and the other coprocessors, MRS and MSR, LDM and STM
with `^` (except the 26-bit User-mode case below), a data-processing
write to the PC with S (except the 26-bit User-mode case), the
exclusives and SWP, media instructions not listed above, R15 as an
operand of a register-shifted form, exception returns from privileged
modes, a computed branch to an odd address (Thumb), and halfword,
doubleword, LDM, STM, LDRD or STRD accesses that the JIT cannot make in
one go or that would wrap past 4 GB. The interpreter then does them.

The reasons are counted per task (`c/jit`, `cause_of`): swi, ldm/stm^,
ldm{pc}, pc=dp, ldr pc, r15 operand, bx, msr/mrs, copro, swp/excl, media,
nv, other.

### Exits, chaining and computed branches

- A branch to a known address leaves through its own **exit slot**: an
  ADRP, ADD, LDR, BR through a data word that first holds the slot stub's
  address. On the first exit the dispatcher translates the target and
  writes its address into the slot (`jit_link_slot`). Code is never
  patched; a slot is data. Linking happens only in mode `on`.
- A **computed branch** (BX, MOV PC, LDR PC, LDM with PC, ADD PC) looks
  its target up inline in the **jump cache** (4096 entries, `JIT_JC_BITS`
  12, indexed by `(pc >> 2) & 4095`) and branches straight there, or exits
  to the dispatcher on a miss, which fills the entry.
- An unconditional **SVC** stays in its block (`c/jitgen`,
  `swi_inline`): the block calls the SWI stub, which stores the guest
  state and calls `swi_from_jit` (`c/jit`). That runs the SWI exactly as
  `arm_step` would, through the bridge, and lets the block continue only
  if the SWI returned to the next instruction, the task is not stopping,
  the mode and configuration are unchanged, nothing translated was thrown
  away, the shared area's code generation did not change, and the mode
  is `on`. Otherwise the block leaves for the dispatcher at the new PC.
  Every 65,536 inline SWIs the statistics are published, since a Wimp
  task's poll loop may then never return to the dispatcher.
- A **VFP or FPA instruction** (conditional or not) stays in its block
  through the cop stub (`cop_inline`, `cop_from_jit`), which runs it
  through `arm_step` under the same continuation rules.

### Memory used by the JIT

Each task's JIT lives at a fixed address in the task's private range
(`h/jitint`): `JIT_BASE` = &0000_0040_0000_0000, `JIT_SIZE` = &1500_0000,
reserved and committed with OS_VM (`c/jit`, `make`):

| Offset | Contents |
|--------|----------|
| 0 | the `jit_t` |
| &0010_0000 | hash table (2^16 chains) from guest address to block |
| &0020_0000 | jump cache |
| &0040_0000 | page table: for each 4 KB guest page, the first block made from it |
| &0080_0000 | block records |
| &0100_0000 | exit slots |
| &0180_0000 | staging area for a batch |
| &0200_0000 | code area, 32 MB; the first 4 KB holds the entry, exit, slot, indirect, SWI, cop, log and probe stubs |
| &0400_0000 | code map: one byte per 16 guest bytes of the 4 GB |
| &1400_0000 | source words of blocks made ahead |

Code pages are written while read-write and then made read-execute, never
both (OS_VM 4; the kernel cleans the data cache and invalidates the
instruction cache as it makes a page executable, `Sources/Kernel/c/mmu`,
`mmu_space_protect`). When the code area, block table or slot table is
full, everything is thrown away (`flush`) and translation starts again.

Translated code is executable at EL0 only. When the kernel calls 32-bit
code in a translated task's context at EL1 (a vector claimant or service
run in a native caller's thread, chapter 5), the dispatcher sees a kernel
stack and runs the code with the interpreter instead (`c/jit`, `run`).

### Self-modifying code and code written as data

Every guest store, by translated code or the interpreter (`c/arm` calls
`store_watch` before each store), looks up the 16-byte granules it
covers in the **code map**. Only if code was translated from those
granules does anything happen: the blocks on that page whose words the
store covers are thrown away (their exit slots unlinked, hash and jump
cache entries removed, `kill_block`), and translated code leaves at the
next instruction, so a block that writes into itself is not run on
(`code_written`, exit reason `JIT_EXIT_CODE`). A store to data within 16
bytes of translated code therefore costs a trip through the dispatcher.

Instructions run by the interpreter are not in the code map: the
interpreter reads the word each time.

Writes not made by guest instructions are covered where RISC OS 5.30
requires a program to say so:

| Event | Effect | Source |
|-------|--------|--------|
| `OS_SynchroniseCodeAreas` from translated code, R0 bit 0 set | blocks from R1 to R2 inclusive thrown away | `c/bridge`, `swi`; `c/jit`, `jit_code_changed` |
| `OS_SynchroniseCodeAreas`, R0 bit 0 clear | everything thrown away | same |
| `OS_File` 12, 14, 16 or 255 with R3 bit 31 set ("code", FileSwitch `codeflag`) | the loaded range (R2, R4 bytes) thrown away | `c/bridge`, `swi` |
| a program or Utility loaded by the Translator | the loaded range thrown away | `c/loader`, `load` |
| a module loaded, inserted or killed in the shared area | that range thrown away in every task | `c/mod32`; `jit_area_changed` |

The shared area has a generation counter (`area_t code_gen`, `h/area`).
`jit_code_changed` over any part of &0200_0000 to &0300_0000, and every
`jit_area_changed`, increments it; each task's dispatcher compares it on
every pass and throws away all blocks translated from the area when it
has changed (`c/jit`, `area_check`). So a module reloaded by one task is
never run stale by another.

Page protection of guest code is deliberately not used: application
space is not OS_VM's to protect, and AArch64 has no permission that lets
the kernel write a page that User mode may only read (`ReadMe`, "Code
written as data").

### Translating ahead

When a batch is made in mode `on`, the targets of its exit slots are
queued for **worker threads** of the task (`c/ahead`,
`ahead_after_batch`). Workers make the blocks the program is likely to
reach next, following exits up to `DEPTH_MAX` (4) deep, newest first,
with at most `QUEUE_LEN` (256) waiting. Each worker takes 256 KB pieces of
the code area (`CHUNK_BYTES`) and its own pool of slots.

A block made ahead is in the hash table and its page's list but in no
exit slot, jump cache entry or the code map. When the dispatcher first
reaches it, `ahead_verify` compares the guest words now in memory (and
the rest of the page the generator was given) with the words it was made
from. If they match, the block is adopted exactly as if the dispatcher had
made it (code map, exits linked, ISB since another CPU wrote it); if not,
or if it was made for another configuration, it is thrown away and made
again. So results never depend on the workers.

Workers run at the lowest time-shared priority, are named "Translator
ahead" in `*Threads`, are created the first time there is work, run no
guest code and call only OS_VM, OS_Futex and OS_Thread. Translated tasks
stay cooperative (chapter 6).

`Translator$JITAhead`, read when a task's JIT is attached
(`workers_from_variable`):

| Value | Workers |
|-------|---------|
| unset or `on` | one per online CPU less one, at most 7 (`AHEAD_MAX`) |
| `off` | none |
| `check` | the default number, and each adopted block is regenerated by the dispatcher and compared word for word |
| a digit 0 to 9 | that many, at most 7 |

### Choosing the engine

`Translator$JIT`, read as each task starts (`c/jit`,
`jit_mode_from_variable`; `c/module`, `main`):

| Value | Mode |
|-------|------|
| unset (default) | `on` (`JIT_DEFAULT` is `JIT_ON` in `h/jit`) |
| `on` | translate and chain blocks |
| `off` | interpret everything |
| `check` | translate, and run every block twice: translated first logging each store, then restored and run by the interpreter; registers, flags, PC, instruction count and every byte written must agree, and the interpreter's result is kept |

If the JIT cannot be made (no private range), the task interprets and
`Translator$JITFailed` says why. `Translator$JITLast` records what the
last program started was given ("task N: on, made").

### Faults in translated code

The JIT installs SIGSEGV and SIGBUS handlers for its task (OS_Signal). A
fault inside a block is mapped back to the guest instruction through the
block's table of host offsets (`block_t off[]`); the guest registers and
flags come from the signal context, `cpu->pc` is set to that instruction,
and the bridge raises "Internal error: abort on data transfer at &..."
(&80000002) as for a fault in the interpreter (`c/jit`, `on_fault`;
`c/bridge`, `hook_fault`, `machine_exception`). A store or load not yet
done has written nothing; an LDM that faults part way may have loaded
some registers (ARMv7 allows it), the base being written back last. A
fault anywhere else puts the default action back so the kernel reports it
as before.

### Floating point

Both of 32-bit RISC OS's floating point systems run on the host
(`c/vfp`, `c/fpa`, `c/vfpswi`; `ReadMe`, "Floating point"):

- **VFP** (coprocessors 10 and 11): VFPv3-D32 with VFPv4's fused
  multiply-adds, half-precision conversions and the FPSCR's short vectors
  (in software). Each operation is the AArch64 instruction that matches
  the ARM ARM's AArch32 pseudocode. The rounding mode, FZ, DN and AHP live
  in the host's FPCR and the cumulative flags in its FPSR while the task
  runs, so the kernel saves them with the thread. No trapped exceptions.
  VFP instructions run only while a VFPSupport context is active, as on
  RISC OS 5.30; VFPSupport's SWIs are answered by the bridge (chapter 4).
- **FPA** (coprocessors 1 and 2): the registers are the task's FPEmulator
  context itself. Common, exactly representable cases (the arithmetic,
  LDF/STF, LFM/SFM, FLT, FIX, WFS, RFS, CMF and friends) are done on the
  host; everything else (NaNs, infinities, denormals, other exceptions,
  rounding extended results, packed decimal, transcendentals, trap
  enables) goes to RISC OS 5.30's FPEmulator unchanged, so every result is
  FPEmulator's bit for bit. The first FPA instruction of a task goes to
  FPEmulator, which makes its context. `Translator$FPA` set to
  `FPEmulator` gives every FPA instruction to FPEmulator.

FPEmulator is a 32-bit module in the shared area that claims the 32-bit
world's undefined instruction vector (chapter 4,
`OS_ClaimProcessorVector`). The bridge takes the undefined instruction
exception for it as an ARM would (ARM ARM B1.8.4: R14_und the address +4,
SPSR_und the CPSR, Undefined mode, IRQs off) after making this task's FP
context FPEmulator's current one (`c/bridge`, `fpa_enter`,
`fp_context_current`).

### Performance model

- **Interpreter**: one table dispatch per instruction, a condition check
  by mask, and a `store_watch` call per store when a JIT is attached.
- **JIT**: a block of up to 64 instructions is entered once; condition
  codes, flags and direct branches cost what they cost natively; linked
  direct branches never return to the dispatcher; computed branches cost a
  jump cache probe. SWIs and floating point stay in the block.
- **Costs to know about**: a store within 16 bytes of translated code
  (BASIC's variables next to its SYS code, for instance) leaves the block;
  OS_SynchroniseCodeAreas with no range throws everything away; a SWI is
  a full trip through the bridge and the native kernel; any 32-bit module
  call takes the 32-bit world's lock (chapter 5).
- **Start-up**: the program's thread stalls only for blocks the workers
  have not made. `Translator$JITStats_<task>` reports the stalls and the
  time to the first Wimp_Poll ("first poll").

## Related

- Chapter 8 for `Translator$JITStats_<task>`, `Translator$JITCheck`,
  `Translator$JITLog` and `Translator$JITAbort`.
- `Sources/Programmer/Translator/test/jitemu.c`: a host program that runs
  `c/arm` and `c/jitgen` side by side on random instructions and whole
  programs.
