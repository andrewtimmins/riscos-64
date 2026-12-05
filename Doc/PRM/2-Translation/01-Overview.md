# 1. Overview

## Introduction

RiscOS-64 runs only AArch64 code on the CPU. Software written for 26-bit
RISC OS (RISC OS 2 to 4) and 32-bit RISC OS (RISC OS 5) runs through one
translator, the **Translator** module, on every machine. The processor's
own AArch32 state is never used, even on cores that have it
(`Doc/Kernel/Architecture`, "Software from 32-bit RISC OS", decided
27/09/2026; 26-bit through the same translator, decided 26/09/2026,
`Sources/Programmer/Translator/ReadMe`, "26-bit programs").

The Translator:

- runs a 26-bit or 32-bit program as a **task** (a process of its own),
  interpreting its ARM code or translating it to AArch64 a basic block
  at a time;
- passes the program's SWIs to the native OS through a **SWI bridge**
  that widens registers to 64 bits and converts the few structures whose
  layout differs;
- keeps a **shared 32-bit module area**, the 32-bit world's RMA, mapped at
  the same address in every translated task, where 32-bit and 26-bit
  modules (the SharedCLibrary, BASIC, the Toolbox, applications' own
  modules) live and run;
- runs those modules' code only in translated tasks (never in the
  kernel), under one lock for the whole 32-bit world.

## Overview

### What runs

| Kind | How it is recognised | Run as | Source |
|------|---------------------|--------|--------|
| Absolute file (&FF8) with an AIF header | BL at +&0C, `SWI OS_Exit` at +&10 | 32-bit if the address mode word (+&30) has 32 in its low byte, else 26-bit | `c/loader`, `aif`, `aif_26bit` |
| Absolute file without an AIF header | no AIF signature | 26-bit (ruling of 07/11/2026) unless `*Translate -32` | `c/loader` |
| Utility (&FFC) | file type | 32-bit, loaded into the task's own heap | `c/loader` |
| Untyped file with load and execution addresses | load address top 12 bits not &FFF | 32-bit, loaded at its load address (at least &8000) | `c/loader`; `Sources/FileSys/FileSwitch/c/run` |
| BASIC program (&FFB) | file type | RISC OS 5.30's BASIC module, entered (its run action is `BASIC -quit`) | `c/module` boot list; `c/bridge`, `module_swi` |
| 32-bit module | flags word bit 0 set, bit 1 (AArch64) clear | 32-bit module in the shared area | `c/mod32`, `mod32_is_32bit` |
| Squeezed module | init offset top bit set | unsqueezed, then judged as above | `c/mod32`, `load_image`; `Sources/Kernel/c/module`, `is_squeezed` |
| 26-bit module | no flags word, or one saying neither 32-bit nor AArch64, header passes RISC OS 5's CheckHeader checks | 26-bit module in the shared area | `c/mod32`, `header_ok`, `mod32_kind` |
| ELF file mistakenly typed &FF8 | `\x7FELF` at the start | refused: "'...' is an ELF program; it should be type &E1F" (&1E6) | `c/loader` |

A native module never gets replaced by a translated one of the same
title: the kernel refuses such a load quietly and logs it once
(`Sources/Kernel/c/module`, `load_file`). See chapter 5.

### How a program is started

```mermaid
flowchart TD
    A["*Run / double-click on an &FF8 or &FFC file"] --> B["FileSwitch: Alias$@RunType_FF8 / _FFC<br/>= 'Translate %*0'"]
    A2["Untyped file with load/exec address"] --> B2["FileSwitch c/run:<br/>'Translate &lt;file&gt; &lt;tail&gt;'"]
    B --> C["*Translate (module command)"]
    B2 --> C
    C --> D["OS_Module 2 'Translator' &lt;args&gt;:<br/>the module entered as a program"]
    D --> E["Kernel: new process at EL0<br/>main() in c/module"]
    E --> F["OS_Module32 0: map the shared area<br/>bridge_init, heap_init, area_attach"]
    F --> G["OS_Process 14 = 32 (ABI)<br/>jit_attach (Translator$JIT)"]
    G --> H["mod32_start_listed:<br/>start the boot-listed 32-bit modules"]
    H --> I["loader_run: load at &8000 (or heap / load address)<br/>choose 26 or 32-bit; OS_Process 14 = 26 if 26-bit"]
    I --> J["arm_run: JIT dispatcher or interpreter"]
```

1. `*Translate` is a command of the Translator module. Unless its first
   argument is `-reset`, it enters the module as a program:
   `OS_Module 2, "Translator", <args>` (`c/module`, `translator_command`).
2. The kernel runs a module entered with OS_Module 2 at EL0 in a process
   of its own, waited for from the * prompt and taking the caller's place
   when called from a program, as any program is run
   (`Doc/Interface/ABI`, "Applications").
3. The module's `main()` (`c/module`) lays out the task's memory (chapter
   3), maps the shared area (OS_Module32 0), installs its own error and
   exit handlers (`bridge_catch_faults`), sets the task's ABI to 32 with
   OS_Process 14, and attaches a JIT according to `Translator$JIT`.
4. Options are read, then the boot-listed 32-bit modules are started
   (`mod32_start_listed`) so that, as on RISC OS 5.30 where they are in
   ROM, the SharedCLibrary and FPEmulator are running before any program.
5. `loader_run` (`c/loader`) loads the file and enters it, then the
   interpreter or JIT runs until the program exits.

The Translator sets `Alias$@RunType_FF8` and `Alias$@RunType_FFC` to
`Translate %*0` when it initialises, unless they are already set
(`c/module`, `translator_init`, `set_run_type`). FileSwitch gives an
untyped load-and-execute file to `*Translate` directly, provided
`Alias$@RunType_FF8` exists; otherwise it gives FileSwitch's "is a 32-bit
program" error (`Sources/FileSys/FileSwitch/c/run`).

In the desktop a 32-bit application is started by its `!Run` file as
usual; the file it runs reaches `*Translate` through the run types above,
and the task that results is a cooperative Wimp task (chapter 6).

### Tasks the Translator runs

| Task name in *Tasks | Started by | Purpose | Source |
|---------------------|------------|---------|--------|
| `Translator <file> ...` | `*Translate` | one 26-bit or 32-bit program | `c/module`, `main` |
| `Translator -host` | the first native request that needs 32-bit module code | runs 32-bit module code for native callers: *RMLoad, *RMKill, commands from native code, services and vectors with no translated caller, tickers, callbacks | `c/host`, `host_ensure`, `host_main` |
| `Translator -sound` | the first 32-bit `Sound_Configure` that installs a level 1 or level 2 handler | runs 26-bit and 32-bit sound handlers for SoundDMA | `c/sound` |
| `Translator -enter &<base> <tail>` | OS_Module 2 of a 32-bit module from native code (for example `*BASIC` at the * prompt) | the task becomes the module | `c/host`, `enter_for`; `c/module` |
| `Translator -boot` | the kernel at boot, before the boot file, and `*Translate -reset` | lists the ROM-equivalent 32-bit modules in the shared area, then exits | `Sources/Kernel/c/supervisor`; `c/module` |
| `Translator -jittest` | `*TranslateTest` | the JIT's self-checks, which need a task | `c/selftest`, `selftest_jit` |

The task is named after the Translator, not the program, in `*Tasks`
(`ReadMe`, "Not yet"). In the Task Manager a translated task shows
"[32]" or "[26]" from its ABI (chapter 6).

### The 32-bit modules at boot

The kernel runs `*Translate -boot` before the boot file
(`Sources/Kernel/c/supervisor`, line 201). This **lists** the following
RISC OS 5.30 modules, carried in the Translator's resources, into the
shared area (`c/module`, `boot_modules`):

SharedCLibrary (6.23), BASIC (BBC BASIC V 1.85), BASIC64 (BBC BASIC VI
1.85), FPEmulator (4.39), FilterManager, ColourPicker, Toolbox, Window,
Menu, Iconbar, ColourDbox, ColourMenu, DCS, FileInfo, FontDbox,
FontMenu, PrintDbox, ProgInfo, SaveAs, Scale, TextGadgets, ToolAction.
(Versions from `Sources/Programmer/Translator/test/ReadMe`.)

A listed module is loaded and entered in the kernel's chain
(OS_Module32 2) so that `*Modules` lists it and `*RMEnsure` passes, but
none of its code runs (`c/mod32`, `mod32_list`). All listed modules are
started, in the listed order, when the first of these happens
(`mod32_start_listed`):

- a 26-bit or 32-bit program starts (`main`, before `loader_run`);
- 32-bit code calls a SWI in a listed module's chunk (`mod32_for_swi`);
- a 32-bit module is inserted by *RMLoad, OS_Module 10 or 11 (`insert`).

So a boot whose shared programs are native runs no translated code until
the first 26-bit or 32-bit application. A listed module that is killed
goes without finalisation, having never started (`mod32_kill`).

## * Commands

### *Translate

**New in RiscOS-64.** Runs a 26-bit or 32-bit program as a task, or
controls the translator.

Syntax:

```
*Translate [-26|-32] [-trace] [-tracefile <file>] <file> [<parameters>]
*Translate -status
*Translate -jit | -nojit
*Translate -reset
```

| Option | Effect | Source |
|--------|--------|--------|
| `-26` | Run the file as 26-bit code whatever its header says. | `c/module`, `LOADER_26` |
| `-32` | Run the file as 32-bit code; how a header-less 32-bit Absolute is run. | `LOADER_32` |
| `-trace` | Write each SWI, its results and errors, and the last 16 changes of flow at a fault, to the screen. | `t.trace`, `cpu.history` |
| `-tracefile <file>` | As `-trace`, to a file (created at start, opened for each line). | `c/module`; `c/bridge`, `trace_printf` |
| `-status` | Print the shared area's range, the lock's holder and depth, the host task's id, the sound task's state, each module (title, address, size, private word, SWI chunk) and every task's `Translator$JITStats_<task>`. | `c/module` |
| `-jit`, `-nojit` | Set `Translator$JIT` to `on` or `off` for programs started from then on; running programs keep theirs. | `c/module` |
| `-reset` | End every translated task, release the 32-bit modules' vector claims and ResourceFS blocks, remove them from the chain without finalising them, empty the area and run `*Translate -boot` again. Refused from a translated task. | `c/host`, `host_reset` |
| `-host`, `-sound`, `-enter`, `-boot`, `-jittest` | Internal: used by the Translator itself to start the tasks listed above. | `c/module` |

Errors (from `c/module` and `c/loader`):

| Number | Text |
|--------|------|
| &DC | Syntax: *Translate [-26\|-32] [-trace] &lt;file&gt; [&lt;parameters&gt;] |
| &D6 | File '...' not found |
| &B5 | '...' is a directory |
| &1E6 | '...' is not a 32-bit program (its type is &XXX) |
| &1E6 | '...' is an ELF program; it should be type &E1F |
| &A1 | Can't load a program below &8000 |
| &A2 | Execution address not within the program |
| &1E5 | Not enough application memory to run the program |
| &1E5 | No room to run transient |
| &1E5 | The translator's task has the wrong application space |
| &1E5 | *Translate -reset ends every translated task: it is not for one of them |
| &1E5 | The 32-bit modules are being restarted already |
| &1E5 | &lt;name&gt; (task &lt;id&gt;) did not end within 5 seconds: the 32-bit modules were not restarted |

### *TranslateTest

**New in RiscOS-64.** Runs the translator's self-test.

```
*TranslateTest [-quiet]
```

Checks every class of ARM instruction against known answers (the
`test/ARMTest` program, 156 checks), the privileged modes and traps, the
26-bit configuration instruction by instruction (`checks_26bit`), the
26-bit module conventions (`checks_mod26`), SWI flag handling
(`checks_swi_flags`), the lock and host deferral (`checks_holding`),
`*Kill` of spinning and lock-holding translated tasks (`checks_kill`,
`checks_kill_asked`), and, when `Translator$JIT` is on, the same checks
through the JIT in a task of its own (`*Translate -jittest`), including
`test/VFPTest`; `test/FPATest` runs only without `-quiet`
(`Sources/Programmer/Translator/c/selftest`; `ReadMe`, "Not yet"). The
kernel runs `*TranslateTest -quiet` at boot and it can be run again from
the prompt (`Sources/Kernel/c/testrun`, line 292). `-quiet` prints only
failures.

## Related

- Chapter 2 for how the code is run; chapter 3 for the address space.
- `Sources/Programmer/Translator/ReadMe`: the module's design notes
  (leads only; see chapter 8 for where it disagrees with the code).
- `Doc/Interface/ABI`, "What the translator's bridge converts".
- `Doc/Interface/Desktop`, rules 1 and 6.
