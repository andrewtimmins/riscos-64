# AsmPort: porting ARM assembler source to RiscOS-64

Status: design and first version, 09/12/2026 (branch tasmport). Tool: `Tools/asmport`.
Runtime header: `Sources/Lib/CLib/riscos64/h/asmport` (the SDK's `asmport.h`).

## What it is for

Old RISC OS applications and modules are often 100% ARM assembler: ObjAsm or AAsm
source, or the BBC BASIC assembler inside a BASIC program. There are two routes to
RiscOS-64:

1. **Binaries, unchanged.** The translator already runs 26- and 32-bit applications
   and modules. Nothing to do. This stays the zero-effort route.
2. **Source, ported.** `asmport` reads the ARM32 source and writes C that builds with
   the SDK as a native AArch64 program. This is for developers who want to keep
   developing the program: native speed, native debugging, and a base they can
   rewrite a routine at a time.

## Decision: lift to C, not to AArch64 assembler

Confirmed: (a) lift to C.

- **AArch64 is not a wider ARM32.** No conditional execution, no PC as a general
  register, no LDM/STM, a different flag-setting model, no shifted-register-by-register
  operand 2, a 16-byte aligned stack pointer. A translation to A64 assembler is an
  expansion of every instruction into several, with invented temporaries: less
  readable than the original and no easier to maintain. C at least names what each
  line computes.
- **The 32-bit world has to be modelled anyway.** Registers are 32 bits, pointers in
  blocks are 32-bit words, stacks hold 4-byte slots. In C that is `uint32_t`, one
  helper for a load and one for a store. In A64 assembler it is W registers and a
  zero-extension discipline nobody will keep by hand afterwards.
- **The compiler removes most of the emulation.** Flags are only materialised where a
  later instruction can read them; a compare followed by a branch becomes one C
  comparison. GCC does the rest (the register file is a struct of words).
- **Debugging and the next step.** The output steps in GDB line by line with the
  original instruction beside each line as a comment. A routine can then be rewritten
  as ordinary C at leisure, because the routines are already C functions.
- **Portable.** The same output runs on the host with a stub SWI layer, which is how
  the tool's own tests run without a board.

What (b) would have had: exact control of code size and no dependence on the
compiler. Neither matters to someone porting an application.

The cost of (a), accepted: the program keeps the ARM calling convention inside (a
global register file, an emulated full-descending stack in a static array), so
converted routines are `void f(void)`. A routine becomes "real" C only when someone
gives it parameters. The tool makes the mechanical first step, not the last one.

## The model

- `asm_cpu.r[0..14]` as `r0`..`r12`, `sp`, `lr`; flags `fN fZ fC fV`. All `uint32_t`.
- Memory: an address is a 32-bit number. `ld32/ld16/ld8`, `st32/st16/st8` take one. A
  static SDK program is linked at &8000 and its data is below 4 GB, so every label's
  address fits (this is the same rule the SDK's `appspace.h` exists for). Memory from
  `malloc` (above 4 GB) does not; memory from `OS_Module`/`OS_Heap` in application
  space and `appspace_malloc` does.
- The stack: `asm_stack[]`, a static array; `sp` starts at its top. Pushed words are 4
  bytes, as the code expects.
- Routines: each BL target, exported label, ENTRY, or label whose address is taken
  becomes a C function. Code two routines share becomes a function of its own, tail
  called. Labels inside a routine are C labels and branches are `goto`.
- BL is `ASM_CALL(f)`: it sets `lr` to a tag, and calls. A return (`MOV PC,R14`,
  `LDMFD R13!,{...,PC}`, `LDR PC,[R13],#4`, `BX LR`) is `ASM_RETURN(value)`, which with
  `-DASMPORT_CHECK` verifies the value is the tag: code that altered its return
  address is caught at run time, not silently mis-run.
- Data: each contiguous run of DCD/DCB/DCW/`%`/ALIGN becomes one packed struct, one
  member per label, laid out exactly as assembled, so `label+8` and tables indexed
  from a label still work. A word holding an address (`DCD label`) is patched in a
  constructor, since C cannot initialise a 32-bit word with a 64-bit symbol.

## Flags: lazy

For each conditional instruction the tool finds the instruction that set the flags.
If it is a single unconditional compare (or flag-setting operation) in the same
straight-line stretch and its operands are still intact, the condition is written
from the operands: `CMP R0,#5 / BLT x` is `if ((int32_t)r0 < 5) goto x;`. A liveness
pass over each routine then decides whether the flag variables are needed at all;
where they are (ADC, flags returned to a caller, a condition reached by two paths)
the setter also writes `asm_subs(a, b)` and friends. Flags are treated as live at a
return and at a BL, because assembler routines return results in C, V and Z; `-fl`
says the program does not, and removes most of what is left.

## Input formats

- **ObjAsm/AAsm**: labels in column 1; AREA, ENTRY, END, EXPORT/GLOBAL, IMPORT/EXTERN,
  EQU/`*`, RN, RLIST, DCD/`&`, DCW, DCB/`=`, `%`/SPACE, ALIGN, LTORG, ROUT with local
  labels (`%BT10`, `%FT20`), `^`/MAP and `#`/FIELD (register-relative workspace maps),
  GET/INCLUDE (`-I`), ASSERT; GBLA/L/S, LCLx, SETA/L/S and `$var` substitution; `[ | ]`
  and IF/ELSE/ENDIF, WHILE/WEND; MACRO/MEND with parameters, defaults and MEXIT;
  expressions with `:AND: :OR: :EOR: :NOT: :SHL: :SHR: :ROR: :ROL: :MOD: :LAND: :LOR:
  :LEOR: :LNOT: :LEN: :CHR: :STR: :DEF:`, `&hex`, `2_binary`, `{PC}`, `{TRUE}`.
  Implemented from public knowledge of the syntax; no DDE file or text is used. The
  DDE's own header files (`GET Hdr:SWIs`) are not needed: SWI names resolve against
  the SDK's `swis.h`, and a missing GET is a warning.
- **GNU as** (`-gas`, or detected): `label:`, `.word .byte .hword .ascii .asciz .space
  .align .balign .global .extern .equ .set .text .data .section .ltorg`, `1:`/`1b`/`1f`,
  `push`/`pop`, UAL mnemonics, `@` comments. Normalised to the ObjAsm form and fed
  through the same parser.
- **BBC BASIC** (`-basic`, or detected from a tokenised file): the program is
  detokenised (the tool carries BASIC V's token table; the tree's other detokeniser
  is `Tools/versionscan`, Python, for a different job), the `[` ... `]` sections are
  extracted, `.label`, `:` separators, `EQUB/EQUW/EQUD/EQUS`, `OPT`, `SWI "Name"`,
  `%binary`, `ASC"x"`, `AND/OR/EOR/DIV/MOD` are converted, and simple assignments
  outside the assembler (`size%=256`) become constants. What BASIC computes at
  assembly time by running code (FN macros, loops round the assembler that assemble
  different code each time, `P%`/`O%` arithmetic) is reported, not guessed.

## 26-bit code (`-26`)

- A BL also stores NZCV in the top four bits of `lr`, as a 26-bit BL did.
- `MOVS PC,R14`, `LDMFD R13!,{...,PC}^` restore the flags from it (`ASM_RETURN_S`).
  `ORRS PC,R14,#V_bit` and `BICS PC,R14,#V_bit`, the 26-bit error return, work for
  the same reason: the value's top bits become the flags.
- `TEQP/TSTP/CMPP/CMNP` set NZCV from the result's top bits. One that would change
  mode or the interrupt bits is an error: a native application has no such thing.
- Without `-26` an S-return is a plain return with a warning, and TEQP is an error.
- Reading R15 as data (PC+PSR) is reported.

## Instruction coverage

| Stage | What | State |
|---|---|---|
| 1 | ARMv2-v4 integer: data processing with the full barrel shifter, MUL/MLA, long multiplies, LDR/STR (B, H, SB, SH; all addressing modes), LDM/STM (all four modes, writeback), B/BL, SWI, SWP, ADR/ADRL, `LDR =`; v5 CLZ, BX, UAL shifts, PUSH/POP | built |
| 2 | ARMv5-v7 integer: BLX reg (built), MOVW/MOVT, saturating and DSP multiplies, bitfield (BFI, UBFX), REV, UXT/SXT, LDRD/STRD, LDREX/STREX (as plain loads: one thread), IT-less Thumb never | planned |
| 3 | FPA: F0-F7 as `long double`-free `double` registers (extended precision reported), LDF/STF, the dyadic and monadic operations, FLT/FIX, CMF | planned; recognised and reported now |
| 4 | VFP: D0-D31/S0-S31, VLDR/VSTR, arithmetic, VCVT, VMRS | planned; reported now |
| 5 | A structuring pass (if/else/while from the gotos), and typed parameters for routines whose register use is simple | planned |

## The hard parts: reported, never guessed

Every one of these is a line in the report (`file:line: error|warning|note: ...`), and
an error leaves `ASM_UNCONVERTED("file:line ...")` in the output, which stops the
program there at run time. The output still compiles, so a port can proceed around it.

- **Self-modifying code**: a store to a code label, or an instruction laid down as
  data (DCD in the path of execution, DCI). Error.
- **Computed jumps**: `ADD PC,PC,Rx,LSL #2` followed by a table of branches is
  recognised and becomes a `switch`; an index past the table stops the program
  rather than running into whatever came next. `MOV PC,Rx`, `BX Rx`, `LDR PC,[...]`
  and the `MOV LR,PC` call idiom become calls through a function pointer (a code
  label whose address is taken is a function). Any other arithmetic on PC or the
  return address (`ADD PC,R14,#4`, inline parameters after a BL) is an error.
  `SWI OS_WriteS` with its inline string is recognised.
- **Data in code**: fine while it is only read through its label. Execution reaching
  data, or a load from a code label, is an error.
- **Stack layout**: the emulated stack keeps 4-byte slots and the pushed LR slot, so
  `LDR R0,[R13,#8]` style access to pushed registers works. What cannot work is
  reported: PC stored by STM, the stack used after its routine returned.
- **32-bit pointers**: the runtime widens SWI registers exactly as the translator's
  bridge does (zero-extended; -4096..-1 sign-extended so `-1` means what it meant).
  A SWI result that does not fit 32 bits (an address above 4 GB) is caught at run
  time with `-DASMPORT_CHECK`. The Wimp and friends read 32-bit pointer words in
  blocks as addresses below 4 GB, so blocks need no conversion.
- **Processor state**: MRS/MSR, mode changes, SWIs that enter SVC mode, coprocessor
  instructions: errors.
- **Distances between code labels** (`DCD end-start` over code): error, since C has
  no such distance. Between data labels in one run it is computed.

## SWIs

`SWI Name` becomes `asm_swi(Name)`, `SWI XName` `asm_xswi(Name)`; names come from
the SDK's `swis.h` (swigen's numbers), so an unknown name fails at compile time.
R0-R9 go in and come back; N, Z and C pass through unless the SWI sets them. With
the X bit an error returns V set and R0 pointing at the block (copied below 4 GB if
it was not). Without it the error is raised with OS_GenerateError, which is what the
32-bit kernel did. This is the same path as `_swix`: `riscos_swi_nzcv`, the primitive
under it, because `_swix`'s variadic form cannot carry flags in. A program that wants
typed calls afterwards rewrites the call as `_swix` or the swigen `x<name>()` veneer;
the runtime call is the faithful starting point.

## Modules (planned, stage 6)

A module's header is recognisable: the first words of the image are offsets to
start, init, final, service, title, help, command table, SWI chunk, SWI handler and
decoding table. The tool will read them and write a CMHG description for
`Tools/cmhg` (title-string, help-string, initialisation-code, service-call-handler,
swi-chunk-base-number, swi-handler-code, command-keyword-table from the table's
entries), and a veneer for each entry that loads the register file from the
`_kernel_swi_regs` and the private word, calls the converted routine, and maps
"V set, R0 = error" to the returned `_kernel_oserror *`. Workspace addressed off R12
(`^ 0,R12` maps) already converts. The limit is the 32-bit pointer rule: a module's
workspace from OS_Module is in the module area, above 4 GB, so the veneers must give
converted code a workspace it can address; that needs a decision (a low dynamic
area per converted module is the likely answer) before this stage is built.

## What the output looks like

```c
static void count_set_bits(void)
{
    r1 = 0;                                         /* MOV     R1,#0 */
loop:
    { uint32_t t_ = r0 >> 1; fC = r0 & 1; r0 = t_; asm_nz(r0); } /* MOVS R0,R0,LSR #1 */
    r1 = r1 + 0 + fC;                               /* ADC     R1,R1,#0 */
    if (r0 != 0) goto loop;                         /* BNE     loop */
    ASM_RETURN(lr);                                 /* MOV     PC,R14 */
}
```

One C line per instruction, the source beside it, data as named struct members, a
report on standard error and a summary at the top of the file.

## Tool

`asmport [-26] [-fl] [-gas|-basic] [-I dir] [-D name=value] [-entry label] [-o out.c]
[-r report] input`. One portable C99 source, built on the host with the other tools
(`Tools/GNUmakefile`); it uses only standard C, so it also builds with the SDK and
runs on the machine itself. Exit status 1 if anything was not converted.

Tests (`Tools/test/asmport`, run by `gmake test`): assembler fragments with their
expected output, converted, compiled for the host with a stub SWI layer and run; each
is also compiled for AArch64. The end-to-end proof is `Sources/Programmer/AsmPort`:
a Wimp application written in ARM assembler, converted, built with the SDK and run
on the Pi.
