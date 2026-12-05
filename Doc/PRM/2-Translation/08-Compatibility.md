# 8. Compatibility, limitations and debugging

## Introduction

This chapter lists what translated software cannot do or does
differently, the places where older notes disagree with the code, and the
aids for finding out what a translated program is doing.

## Known limitations

From the code (each with its source):

| Limitation | Effect | Source |
|------------|--------|--------|
| Thumb, ThumbEE, Jazelle | "Internal error: undefined instruction at &... (a branch into Thumb code, which is not translated yet)" | `c/arm`, `bx_write_pc`; `c/bridge`, `undefined_error` |
| Advanced SIMD (NEON) | undefined instruction error naming it | `c/bridge`, `undefined_error` |
| SETEND BE, SRS, RFE and other unsupported encodings | undefined instruction "(not translated)" | `c/arm`, `unconditional` |
| Coprocessors other than 1, 2, 10, 11 and CP15 MIDR/CTR reads | undefined instruction (the program's own undefined handler is entered if it set one) | `c/arm`, `op_coprocessor`; `c/bridge`, `own_handler` |
| OS_ClaimDeviceVector, OS_ReleaseDeviceVector | refused, &1E6 | `c/bridge`, `refused` |
| OS_ClaimProcessorVector other than vector 1 | refused, &1E6 | `claim_processor_vector` |
| Tickers, vectors, callbacks whose routine is in the program's own memory (not the shared area) | refused, &1E6; only module code in the shared area can be called from outside the program | `c/host` |
| Escape, event, UpCall and callback environment handlers | kept, never entered | `c/bridge`, `hook_trap` |
| OS_ReadSysInfo 6 items other than 15, 16, 67, 69, 70, 78 to 82, 88 | &1E6 | `sysinfo_item` |
| OS_ExitAndDie | exits but does not kill the module R3 names | `c/bridge`, `swi` |
| Native callers of a 32-bit module's SWIs | refused by the kernel, &1E6 | `Sources/Kernel/c/module` |
| *RMReInit of a 32-bit module | refused, &1EA | `Sources/Kernel/c/module` |
| More than one instance of a 32-bit module | not supported | `c/mod32` |
| Services whose registers do not fit 32 bits; Service_ResourceFSStarting | not offered to 32-bit modules | `Sources/Kernel/c/module`, `foreign_service` |
| Wimp filters 2 to 5 (copy, rectangle) | kept, not called | `c/bridge` |
| Wimp_DragBox user-drawn types 8 to 11 | the Wimp draws its own box | `c/bridge` |
| 32-bit sound voice generators (Sound_InstallVoice of a 32-bit voice) | refused by SoundChannels (&20005); MineHunt's voice modules fail to start | `Sources/HWSupport/Sound/SoundChannels/c/module`, `voice_ok` |
| Level 1 / level 2 sound handlers | run in the sound task with a 40 ms grace per buffer; late buffers are silent | `c/sound` |
| 32-bit PDumpers | a 32-bit PDumper registering with PDriver_MiscOp &80000000 is recorded (its branch address kept), but no code in the tree calls a PDumper's 32-bit entry; printing through one is not confirmed | `Sources/Printing/PDriver/c/module`, `misc_op` |
| 32-bit modules from ROM images linked to ROM addresses | fault (for example 5.30's ROM DrawFile, the ROM !Edit module); the native module of the title is used | `Doc/Interface/ABI`; `ReadMe`, "Applications" |
| 26-bit Wimp programs | not yet done on the board (M4) | `ReadMe`, "Not yet" |
| OS_Module 10 and 11 of a module from outside the area | the OS's to refuse | `c/bridge`, `module_swi` |
| Task name in *Tasks | "Translator ...", not the program's | `ReadMe`, "Not yet" |
| FPATest at boot | runs only from `*TranslateTest` without `-quiet`: on the Pi the boot's run aborted inside FPEmulator; cause not found | `ReadMe`, "Not yet" |
| 32-bit modules shared by every task | one copy and one lock: a module that blocks in its own code (not in a native SWI) holds up every other task's calls to 32-bit modules | `h/area` |
| Ticker timing | tickers run in the host task, not at interrupt time; under load they are late | `c/host`, `run_tickers` |

## Discrepancies between the code and older notes

Where these disagree, the code is what this volume documents.

| Note | Says | Code does |
|------|------|-----------|
| `Sources/Programmer/Translator/ReadMe`, "How a 32-bit program runs" | the translator's area is "at the top of the space, below the native stack" | the native stack is at the top of the program's space below &0200_0000; the translator's area is &0300_0000 to &0380_0000 above the shared area (`c/module`, `main`; `h/translator`) |
| `ReadMe`, "The JIT" | `Translator$JIT` unset means off until measured | `JIT_DEFAULT` is `JIT_ON` (`h/jit`) |
| `ReadMe`, "Not yet" | vectors, callbacks, tickers for 32-bit modules refused; native callers' SWIs | vectors, callbacks and tickers for routines in the shared area are supported (`c/host`); native callers are still refused |
| `c/bridge` header comment | vectors, tickers, callbacks refused | supported for the shared area (body of `swi`) |
| `Doc/Interface/ABI`, "Registers and errors" | SWIs the OS would call back (OS_Claim, OS_AddCallBack and the like) are refused | only OS_ClaimDeviceVector / OS_ReleaseDeviceVector and routines outside the shared area are refused |
| `c/mod32`, comment above `mod32_service` | the translator calls 32-bit modules' services "before the OS gives the call to the native modules" | the kernel offers native modules first, then the 32-bit ones (`Sources/Kernel/c/module`, `module_service`) |
| `cmhg/TranslatorHdr` help for *Translate | a header-less Absolute is 26-bit; Utility and load/exec files 32-bit | agrees |
| `Sources/Kernel/SWIs`, OS_Process | no entry for reason 19 (IOFor) | implemented (`Sources/Kernel/c/osprocess`, case 19) |
| `bridge_raise` comment | MineHunt's sound modules ask for Sound_InstallVoice, "which this machine does not have" | SoundChannels implements Sound_InstallVoice but refuses non-native voices |
| `Doc/Kernel/Architecture`, "Software from 32-bit RISC OS" | the Shared C Library runs "as the program's own code, inside the translator" | it is a module in the shared area, shared by all 32-bit tasks (26-bit tasks get their own 4.98 copy) |

## Debugging aids

### * Commands

- `*Translate -trace <file>`: every SWI (number and name, the
  registers in, the registers out or the error), modules loaded,
  initialised and finalised, services claimed, Wimp_CreateWindow's icons,
  TaskManager entries, and at an error the registers and the last 16
  changes of flow (`c/bridge`, `trace_swi`, `bridge_raise`).
- `*Translate -tracefile <out> <file>`: the same into a file.
- `*Translate -status`: the shared area, the lock, the host and sound
  tasks, every module, every task's JIT statistics (chapter 1).
- `*Translate -26 / -32`: force the configuration.
- `*Translate -jit / -nojit`: change `Translator$JIT` for new programs.
- `*TranslateTest [-quiet]`: the self-test (chapter 1).
- `*Modules` shows translated modules as "(32-bit)" or "(26-bit)" at
  their area address; `*Tasks`, `*Threads` ("Translator ahead") and
  `*Kill` work on translated tasks.

### System variables

| Variable | Set by | Meaning | Source |
|----------|--------|---------|--------|
| `Translator$JIT` | you | `on` (default), `off`, `check` | `c/jit`, `jit_mode_from_variable` |
| `Translator$JITAhead` | you | `on` (default), `off`, `check`, or a number of workers | `c/ahead` |
| `Translator$FPA` | you | `FPEmulator` sends every FPA instruction to FPEmulator | `c/bridge`, `fpa_native_from_variable` |
| `Translator$Trace` | you | a trace file for modules entered for native callers (`BASIC -quit` from a `!Run`) | `c/host`, `enter_for` |
| `Translator$JITLog` | you | file for `check` mode's differences, one line each | `c/jit` |
| `Translator$JITLast` | the Translator | "task N: on, made": what the last program started was given | `c/module` |
| `Translator$JITFailed` | the Translator | why a JIT could not be made | `c/jit`, `failed` |
| `Translator$JITStats_<task>` | the Translator | instructions run and translated share, passes, blocks and batches, flushes, blocks thrown away, exits by reason, synchronisations, area changes, interpreted-because counts, inline SWIs and FP, stalls and their time, ahead made/used/stale/unused, first poll time; published at attach, every 65,536 passes or inline SWIs, and at task end | `c/jit`, `publish` |
| `Translator$JITCheck` | the Translator | `check` mode: blocks checked and differed | `c/jit`, `set_check_variable` |
| `Translator$JITAbort` | the Translator | at a data or prefetch abort: PC, the instruction, R0 to R3, R5, R10, R12, R13, and the block covering the PC (stale or not) | `c/bridge`, `machine_exception` |
| `Translator$JITTest` | the Translator | what `*Translate -jittest` checked | `c/selftest` |
| `Alias$@RunType_FF8`, `_FFC` | the Translator at start, if unset | `Translate %*0` | `c/module` |

### Logs

The kernel logs (klog) a 32-bit module refused over a native one, a
service a 32-bit module claimed or whose R0 it changed, and failures to
offer services (`Sources/Kernel/c/module`). The Translator writes its own
log lines to the debug port through a module worker (`host_log`,
`Translator_LogWake`).

### Host-side tools

`Sources/Programmer/Translator/test/jitemu.c` runs `c/arm` and
`c/jitgen` side by side on random instructions and blocks, and whole
Absolute files (`jitemu prog <file> [swi] [nojit] [32] [steps]`), with a
small emulator of the AArch64 the JIT emits. `test/s/ARMTest`,
`test/s/VFPTest.s` and `test/s/FPATest.s` are the instruction tests the
self-test runs.

## Related

- Chapter 9 for advice on avoiding these limitations.
