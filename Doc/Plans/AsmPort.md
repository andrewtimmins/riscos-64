# AsmPort: porting ARM32 assembler source to RiscOS-64

Status: first version built and tested, 09/12/2026 (branch tasmport).
Tool: `Tools/asmport/c/asmport` (host and board, one portable C99 file).
Runtime header: `Sources/Lib/CLib/riscos64/h/asmport` (the SDK's `asmport.h`).
Tests: `Tools/test/asmport` (`gmake test` in Tools).
End-to-end proof: `Sources/Programmer/AsmPort` (a Wimp application in ARM assembler).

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

Confirmed (09/12/2026): C. The draft's choice stands after re-checking.

- **AArch64 is not a wider ARM32.** No conditional execution, no PC as a general
  register, no LDM/STM, a different flag-setting model, no shifted-register-by-register
  operand 2, a 16-byte aligned stack pointer. A translation to A64 assembler is an
  expansion of every instruction into several, with invented temporaries: less
  readable than the original and no easier to maintain. C at least names what each
  line computes.
- **The 32-bit world has to be modelled anyway.** Registers are 32 bits, pointers in
  blocks are 32-bit words, stacks hold 4-byte slots. In C that is `uint32_t`, one
  helper for a load and one for a store.
- **The compiler removes much of the emulation.** Flags are written only where a later
  instruction can read them; a compare followed by a branch is one C comparison.
- **Debugging and the next step.** The output steps in GDB line by line with the
  original instruction beside each line as a comment. A routine can then be rewritten
  as ordinary C at leisure, because the routines are already C functions.
- **Portable.** The same output runs on the host with a stub SWI layer, which is how
  the tool's own tests run without a board.

The cost, accepted: the program keeps the ARM calling convention inside (a global
register file, an emulated full-descending stack in a static array), so converted
routines are `void f(void)`. A routine becomes "real" C only when someone gives it
parameters. The tool makes the mechanical first step, not the last one.

## The model (as built)

- `asm_cpu.r[0..14]` as `r0`..`r12`, `sp`, `lr`; flags `fN fZ fC fV`. All `uint32_t`.
  They are macros over one global struct, defined once by `ASM_DEFINE`.
- Memory: an address is a 32-bit number. `ld32/ld16/ld8/ld16s/ld8s` and `st32/st16/st8`
  take one (an unaligned `LDR` rotates, as ARMv4 did). A static SDK program is linked at
  &8000, so every label's address fits (the same rule `appspace.h` exists for). Memory
  from `malloc` (above 4 GB) does not; memory from `appspace_malloc` and `OS_Module`
  does. With `-DASMPORT_CHECK` an address that does not fit stops the program.
- The stack: `asm_stack[]`, 32 KB, in the program; `sp` starts at its top. Words are
  4 bytes, as the code expects.
- Routines: each BL target, exported label, ENTRY, label whose address is used, and
  label branched to from another routine becomes a C function (`f_<label>`). Labels
  inside a routine are C labels (`l_<label>`) and branches are `goto`. A branch to
  another routine's start, or running on into the next routine, is a tail call.
  The unreferenced label after code that does not fall through (BASIC's `CALL`
  targets, addresses stored elsewhere) is made an entry as well.
- BL is `ASM_CALL(f)`: it sets `lr` to a tag (0x0FFE0000 + counter; with `-26` plus the
  flags in the top bits, as a 26-bit BL did) and calls. A return (`MOV PC,R14`,
  `LDMFD R13!,{...,PC}`, `LDR PC,[R13],#4`, `BX LR`) is `ASM_RETURN(value)`; with
  `-DASMPORT_CHECK` it verifies the value is the tag of the call, so code that altered
  its return address is caught at run time, not silently mis-run. A jump through a
  register (`MOV PC,Rx`, `BX Rx`, `LDR PC,...`) is `ASM_JUMP`: a return if the value
  is a tag, else a call to the routine at that address. `MOV LR,PC` before such a jump
  (the call idiom) becomes `ASM_CALLR`.
- Data: each contiguous run of DCD/DCB/DCW/`%`/ALIGN is one byte array `asm_dN`,
  laid out exactly as assembled, so `label+8` and tables indexed from a label work.
  Each data label is a macro `d_<label>` for its address. A word holding an address
  (`DCD label`, a routine's address in a table) is patched in `asm_setup()`, since C
  cannot initialise a 32-bit word with a 64-bit symbol. `label2-label1` within one run
  is a constant. `asm_setup()` also sets `sp`.
- Start-up: with `ENTRY` (or `-entry label`) the output has a `main` that calls
  `asm_setup()` and the entry routine. Without it the routines are for a driver, which
  is how the tests use them.

## Flags: direct where it can, lazy where it must

Per routine the tool does two things. (1) Walking forward it tracks one pending
compare: after `CMP a,b` (or CMN, TST, TEQ, or the result of a flag-setting data
operation) a conditional instruction whose operands are still intact is written from
the operands: `CMP R0,#5 / BLT x` is `if (ASM_LT(r0, 5u)) goto l_x;`, `SUBS R4,R4,#1 /
BNE` is `if (r4 != 0u)`. Labels, calls, SWIs and writes to the compared registers end it.
(2) A liveness pass over each routine's instructions decides, per setter, which flags a
later reader (ADC/SBC/RSC/RRX, a condition the first step could not write directly, a
26-bit BL or `TEQP PC`, or the caller after a return) can still see. A setter whose
flags are dead is written as plain arithmetic; one whose flags are live calls
`asm_adds/asm_subs/asm_nz/asm_lslc...` (the whole barrel shifter, with carry out, as the
ARM defined it, for shifts by 0, 1 to 31, 32 and over). Flags are treated as live at a
return and at a BL, because assembler routines return results in C, V and Z; `-fl` says
the program does not, and removes most of what is left.

## Input

- **ObjAsm/AAsm syntax**: labels in column 1; AREA, ENTRY, END, EXPORT/GLOBAL,
  IMPORT/EXTERN, EQU/`*`, RN, RLIST, DCD/`&`, DCDU, DCW, DCB/`=`, DCFS, `%`/SPACE,
  ALIGN, LTORG, KEEP, ROUT with numeric local labels (`%BT10`, `%F20`), `^`/`#` maps
  (register-relative workspace offsets, which become constants), GET/INCLUDE (`-I`),
  ASSERT, OPT/TTL/SUBT ignored; GBLA/L/S, LCLx, SETA/L/S and `$var` substitution;
  `[ | ]` and IF/ELSE/ENDIF, WHILE/WEND; MACRO/MEND with `$label`, parameters, defaults
  and MEXIT; expressions with `:AND: :OR: :EOR: :NOT: :SHL: :SHR: :ROR: :ROL: :MOD:
  :LAND: :LOR: :LEOR: :LNOT: :LEN: :CHR: :STR: :DEF:`, comparisons, `&hex`, `2_binary`,
  `'c'`, `{TRUE}`, `{CONFIG}`. Written from the public syntax of the assemblers; no DDE
  or ObjAsm file or text is used. The DDE's own headers (`GET Hdr:SWIs`) are not needed:
  SWI names resolve in the C compiler against the SDK's `swis.h`, and a missing GET is
  a warning.
- **BBC BASIC** (`-basic`, or detected from a tokenised file): the program is
  detokenised with BASIC V's token table (generated from 5.30's `hdr.Tokens` and
  `s.Lexical`, which are Apache 2.0, in the same way `Tools/versionscan` reads them for
  its own job; the tool carries the table so it needs no BASIC source at run time).
  A text listing (with or without line numbers) is read as well. The `[` ... `]`
  sections are extracted; `.label`, `:` separators, `\` and `;` comments, `EQUB/EQUW/
  EQUD/EQUS`, `OPT`, `%binary`, `ASC"x"`, `AND/OR/EOR/DIV/MOD`, `<<`, `>>`,
  `size%` variables are converted, and simple `name%=expression` assignments outside the
  assembler become assembler variables. BASIC outside the assembler is listed as a note
  with its line number, not converted; `P%`/`O%`/`L%` arithmetic is an error. Diagnostics
  name the BASIC line number.
- GNU `as` syntax: not built (it is already assembled by GNU as; there is nothing to
  port from it).

## 26-bit code (`-26`)

- A BL also stores NZCV in the top four bits of `lr`, as a 26-bit BL did (the runtime is
  told by `#define ASMPORT_26`, which the output carries).
- `MOVS PC,R14` and `LDMFD R13!,{...,PC}^` restore the flags from it (`ASM_RETURN_S`).
  `ORRS PC,R14,#V_bit` and `BICS PC,R14,#V_bit`, the 26-bit error return, work for the
  same reason: the value's top bits become the flags.
- `TEQP/TSTP/CMPP/CMNP` with an immediate that only touches NZCV set the flags from
  the result's top bits (`TEQP PC,#&60000000` toggles Z and C). One that would change
  mode or the interrupt bits is an error: a native application has no such thing.
- Without `-26` an S-return is a plain return with a warning, and TEQP is an error.
- Reading R15 as data (PC+PSR) is reported.

## Instruction coverage

| Stage | What | State |
|---|---|---|
| 1 | ARMv2-v4 integer: data processing with the full barrel shifter, MUL/MLA, long multiplies (UMULL, UMLAL, SMULL, SMLAL, with S), LDR/STR (B, T, H, SB, SH; all addressing modes, `LDR =`, PC-relative labels), LDM/STM (all four modes, FD/ED/FA/EA, writeback, base in list), B/BL, SWI, SWP, ADR/ADRL, NOP; v5 CLZ, BX, BLX register, UAL shifts (LSL, LSR, ASR, ROR, RRX as instructions), PUSH/POP | built |
| 2 | ARMv5-v7 integer: MOVW/MOVT, saturating and DSP multiplies, bitfield (BFI, UBFX), REV, UXT/SXT, LDRD/STRD, LDREX/STREX | planned |
| 3 | FPA: F0-F7 as `double`, LDF/STF, the dyadic and monadic operations, FLT/FIX, CMF | planned; recognised and reported now |
| 4 | VFP: D0-D31/S0-S31, VLDR/VSTR, arithmetic, VCVT, VMRS | planned; reported now |
| 5 | A structuring pass (if/else/while from the gotos), and typed parameters for routines whose register use is simple | planned |
| 6 | Modules: header read, CMHG description and veneers (below) | planned |

## The hard parts: reported, never guessed

Every one of these is a line in the report (`file:line: error|warning|note: ...`), and
an error leaves `ASM_UNCONVERTED("file:line ...")` in the output, which stops the
program there at run time. The output still compiles, so a port can proceed around it.
The tool exits 1 if anything was not converted. `Tools/test/asmport/errors.s` is the
test.

- **Self-modifying code**: a store to a code label (any access to one: data in code), or
  an instruction laid down as data (DCI). Error.
- **Computed jumps**: `ADD PC,PC,Rx,LSL #2` followed by a no-op and a table of
  unlabelled `B` instructions is recognised and becomes a `switch`; an index past the
  table stops the program rather than running into whatever came next. `MOV PC,Rx`,
  `BX Rx`, `LDR PC,[...]` and the `MOV LR,PC` call idiom become calls or jumps through a
  routine address. Any other arithmetic on the PC or the return address
  (`ADD PC,R14,#4`, `MOV PC,#n`, inline parameters after a BL) is an error.
  `SWI OS_WriteS` with its inline string is recognised.
- **Data in code**: fine while it is only read through its label. Execution running on
  into data is an error.
- **Stack layout**: the emulated stack keeps 4-byte slots and the pushed LR slot, so
  `LDR R0,[R13,#8]` style access to pushed registers works. What cannot work is
  reported: PC stored by STM, the stack used after its routine returned, a changed
  return address (at run time, with `-DASMPORT_CHECK`).
- **32-bit pointers**: the runtime widens SWI registers as the translator's bridge
  does (zero-extended; -4096..-1 sign-extended so `-1` means what it meant). A SWI result
  that does not fit 32 bits (an address above 4 GB) is caught at run time with
  `-DASMPORT_CHECK`. The Wimp and friends read 32-bit pointer words in blocks as
  addresses below 4 GB, so blocks need no conversion if they are in the program's data.
- **Processor state**: MRS/MSR, mode changes, coprocessor instructions: errors.
- **Distances between code labels** (`DCD end-start` over code): error, since C has
  no such distance. Between data labels in one run it is computed.
- **Calls the OS makes into the program** (an error or event handler registered with
  a routine's address, a Wimp filter): the routine is a `void f(void)` working on the
  register file, not a C-ABI function, so the OS cannot call it directly. Not handled
  in the first version: the address is passed through unchanged and will fail. A
  veneer (as the module veneers of stage 6) is the answer.
- **Where BASIC computes at assembly time** (loops that assemble different code each
  pass, FN macros, `P%`/`O%` arithmetic): reported, not guessed.

## SWIs

`SWI Name` becomes `ASM_SWI(Name)`, `SWI XName` `ASM_XSWI(Name)`; names are the SDK's
`swis.h` (swigen's numbers), so an unknown name fails at compile time. `OS_WriteI+"c"`
and numeric SWIs (`SWI &400C7`, the X bit taken from the number) work. R0-R9 go in and
come back; N, Z, C and V pass through unless the SWI sets them (`riscos_swi_nzcv`, the
primitive under `_swix`, which cannot carry flags in). With the X bit an error returns
V set and R0 pointing at a copy of the error block below 4 GB. Without it the error is
raised with `OS_GenerateError`, which is what the 32-bit kernel did. A program that wants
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
void f_count(void)
{
    r1 = 0u;                                                /* MOV R1,#0 */
l_cloop:
    if (r0 == 0u) r0 = r1;                                  /* MOVEQ R0,R1 */
    if (r0 == 0u) ASM_RETURN(lr);                           /* MOVEQ PC,R14 */
    r2 = r0 & 1u;                                           /* AND R2,R0,#1 */
    r1 = r1 + r2;                                           /* ADD R1,R1,R2 */
    r0 = (r0 >> 1);                                         /* MOV R0,R0,LSR #1 */
    goto l_cloop;                                           /* B cloop */
}
```

One C line per instruction, the source beside it, data as byte arrays with named
address macros, a report on standard error (or `-r file`) and a summary at the top of
the file. The Wimp demonstration's output is in `Sources/Programmer/AsmPort`.

## Tool

`asmport [-26] [-fl] [-basic] [-I dir] [-D name=value] [-entry label] [-o out.c]
[-r report] input`. One portable C99 source built with the other host tools
(`Tools/GNUmakefile`); it uses only standard C, so it builds with the SDK and runs on the
machine itself. Exit status 1 if anything was not converted.

Compile the output with the SDK: `$(CC) $(SDK_CFLAGS) -c out.c` and link with
`$(SDK_LDFLAGS)` (`Sources/Programmer/AsmPort/GNUmakefile`). Options for the generated
code: `-DASMPORT_CHECK` (returns and 32-bit fits checked at run time), `-DASMPORT_HOST`
(the program supplies `asm_host_swi`, for running on the build machine).

## Tests

`Tools/test/asmport/run` (from `gmake test` in Tools, which builds the SDK if needed):
each assembler file is converted, built with a driver that includes the converted C and
checks registers, flags and memory, compiled for the build machine (`-no-pie`, so data
is below 4 GB as in an SDK program, with `ASMPORT_CHECK`) and run; the converted C is
also compiled for AArch64 with the SDK. The build machine is x86-64, so the AArch64
objects are built but not run by the tests; the Wimp demonstration is the run on a real
board.

| Test | What it checks |
|---|---|
| flags | ADDS, SUBS, RSBS, ADCS, SBCS, RSCS, CMP, CMN, TST, TEQ: result and NZCV against 64-bit arithmetic for 11x11x2 inputs; MOVS with LSL/LSR/ASR/ROR by register, 0 to 63 (the shifter carry); rotated immediates and carry; also built with `-fl` |
| mem | LDR/STR/B/H/SB/SH, pre and post index, writeback, register offsets with shifts, unaligned LDR, `LDR =`, ADR |
| block | LDM/STM IA IB DA DB, writeback, base in the list, PUSH/POP, STMFD/LDMFD with LR |
| mul | MUL, MLA, UMULL, SMULL, UMLAL, SMLAL, MULS, over 8x8 inputs |
| objasm | EQU, RN, RLIST, GBL/SETA, MACRO with defaults, IF/ELSE, WHILE, `^`/`#`, local labels, DCD/DCB/DCW/`%`/ALIGN, `DCD label`, a table of routines called with `MOV LR,PC / MOV PC,Rn`, `ADD PC,PC,R0,LSL #2` |
| swi | by name, quoted, with X, `OS_WriteI+"i"`, OS_WriteS with its text, numeric, V back from an X SWI |
| rt26 | `-26`: flags through BL, MOVS PC, ORRS/BICS PC,R14,#flag, LDM ^, TEQP |
| inline | BASIC: a tokenised program (made by `mkbasic.py`) and its listing give the same C, which runs |
| errors | each unconvertible construct is reported with its file:line, exit status 1 |

## Demonstration: AsmDemo on the Pi (09/12/2026)

`Sources/Programmer/AsmPort/s/DemoApp` is a Wimp application written in ARM assembler for
this purpose (110 instructions, ObjAsm syntax: EQU, `^`/`#` maps, a MACRO, a 20-entry
`ADD PC,PC,R0,LSL #2` event table, indirected icons and a menu in DCD/DCB data). `gmake` in
that directory converts it (`asmport -fl`), builds it with the SDK as a static ELF at &8000
and strips it to `work/AsmDemo,e1f`. Run on the Pi (192.168.0.76) with
`*WimpTask ADFS::HardDisc.$.Scratch.AsmPort.AsmDemo2`: the task starts, an icon bar icon
appears, Select opens the window "ARM assembler demo", its button counts clicks (3 after
three clicks, the label redrawn with `Wimp_ForceRedraw`), Menu shows the menu (Reset, Quit),
Reset returns the count to 0 and Quit ends the task (`*Tasks` no longer lists it).
Screenshots: `/projects/riscos-64/Backups/tasmport/` (`asmdemo-window.png`, `menu.png`,
`reset-crop.png`, `after.png`). The converted C is in `work/DemoApp.c` after the build.
