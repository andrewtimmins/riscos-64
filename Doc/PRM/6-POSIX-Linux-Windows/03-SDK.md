# Chapter 3: The SDK

## Introduction

The RiscOS-64 SDK is stock GNU: an `aarch64-elf` cross GCC (16.2, C and
C++) and binutils, plus a specs file, CLib, its headers, the OSLib-style
headers made from the SWI definitions, and the tree's own tools (`cmhg`,
`swigen`, `resgen`, `modlink`). There is no SharedCLibrary module for
native code: every program carries its C library (ruling of 27/09/2026,
`Doc/Plans/SDK`).

This chapter says how to build native programs (static ELF, self-
contained), dynamically linked ports, C++ programs and modules, and how
the same toolchain runs on the machine.

RISC OS 5.30 comparison: 5.30's DDE uses Norcroft C, `link`, `objasm`,
`cmhg` and the SharedCLibrary stubs; GCCSDK uses UnixLib. RiscOS-64 keeps
CMHG's input format (so a module's CMHG file and C carry over) and
`kernel.h`/`swis.h`, but nothing else of either.

## Overview

```mermaid
flowchart TB
    subgraph Host["Host (Linux x86-64)"]
      GCC["aarch64-elf-gcc / g++ 16.2 (/opt/aarch64-elf)"]
      SPEC["riscos64.specs / riscos64-dynamic.specs"]
      SDK["Sources/Lib/CLib/work/sdk: libc.a, libc.so, libriscos.a, crt*.o, riscos64.ld, include/, include/oslib/"]
      KL["Sources/Lib/KernelLib/work: libkernellib.a, inc/"]
      TOOLS["Tools: cmhg, swigen, resgen, modlink, romlink"]
    end
    GCC --> SPEC --> SDK
    SDK --> PROG["Native program: static ELF at &8000, type &E1F"]
    SDK --> DYN["Port: PIE + libc.so (/lib/ld-musl-aarch64.so.1)"]
    KL --> MOD["Module: PIE linked with module.ld, checked by modlink"]
    TOOLS --> MOD
```

## Technical details

### The toolchain

GCC 16.2 built from source into `/opt/aarch64-elf` on the build machine
(project note of 09/10/2026; `Doc/Plans/SDK`). The Arm prebuilt
toolchain is built `--disable-tls` and is not usable. `-mno-outline-
atomics` and `-ffixed-x18` are required for all code (the specs file
adds them for programs; `Tools/mk/aarch64.mk` for privileged code).

### Building CLib

```
gmake -C Sources/Lib/CLib            # work/sdk: specs, libc.a, libc.so, libriscos.a, crt files, headers
gmake -C Sources/Lib/CLib cxx        # the C++ runtime (libstdc++, libsupc++, libgcc with unwinder,
                                     # crtbegin/crtend), aarch64-elf-g++ and cc1plus (cxx/mkgcc)
gmake -C Sources/Lib/CLib install    # work/sdk into the toolchain's lib directory (DESTDIR)
```

`Sources/Lib/CLib/ReadMe` is the reference. The build checks that our
overlays of musl files still match the musl originals they were taken
from (`riscos64/checkoverlays`, `riscos64/OVERLAYS`), fails on any
warning in our files, and stops if `libriscos.a` and `libc.a` define the
same symbol.

### A native program

```
aarch64-elf-gcc -B<tree>/Sources/Lib/CLib/work/sdk/ -specs=riscos64.specs -O2 -o prog prog.c
```

gives a static ELF linked at &8000 with 4 KB pages, `-z norelro`, no
dynamic linker (`riscos64/riscos64.specs`, `riscos64/riscos64.ld`).
Saved on the machine as type &E1F, it runs from the Filer, `*Run`,
`*WimpTask` or a `!Run` file. `-B` names the SDK wherever it was copied;
once installed in the toolchain, `-specs=riscos64.specs` alone is enough.

Inside the tree, a component's makefile includes `Tools/mk/sdk.mk`
after `Tools/mk/aarch64.mk` and uses:

| Variable | Value |
|----------|-------|
| `SDK_FLAGS` | `-B$(SDK_DIR)/ -specs=riscos64.specs` |
| `SDK_CFLAGS` | `SDK_FLAGS -MMD -MP -std=c11 -O2 -g -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes -D_GNU_SOURCE -fno-builtin` |
| `SDK_LDFLAGS` | `SDK_FLAGS` |
| `SDK_LIBS` | the SDK's `libc.a` and `libriscos.a`: every program and object depends on these, so a change in musl or in the RISC OS layer relinks it; builds the SDK if needed |
| `SDK_LIBC` | the SDK's `libc.a` alone, for a makefile that names it on its own link line |

(`-fno-builtin` so GCC does not second-guess a deliberate truncation into
a Wimp block's fixed field, `Tools/mk/sdk.mk`.)

**Native programs are self-contained.** They link everything
statically and must never depend on `!Unix` or `!UnixGUI` at run time
(Andy's ruling, 25/11/2026). Check with `aarch64-elf-readelf -d prog`:
a native program has no dynamic section.

**Large programs.** A program bigger than the 32 MB of application space
below the shared 32-bit module area adds `-appspace-high`, which places
it at &0300_0000 (about 2 GB available, every address still below 4 GB,
so statics can still be handed to RISC OS through 32-bit words). The
stack stays below, at OS_GetEnv's limit; malloc's memory is above 4 GB.
Translated tasks have no such range, so this is for native programs only
(`Sources/Lib/CLib/ReadMe`).

### The RISC OS layer

`libriscos.a`, linked before `libc.a` by the specs file:

| Header | What |
|--------|------|
| `kernel.h`, `swis.h` | The 32-bit C library's interface: `_kernel_swi`, `_kernel_oscli`, `_swix`, `_swi`, the `_IN`/`_OUT` macros, the SWI numbers (OS SWIs from `Tools/swigen -n`; others from `KernelLib h.swinums`) |
| `riscos.h` | `riscos_swi()` with R0-R9 in and out of an array |
| `oserror.h` | `__errno_of_error`, `__errno_from`: an OS error's errno |
| `filenames.h` | `filename_to_riscos`, `filename_to_posix` |
| `filetypes.h` | `filetype_read`, `filetype_set`, `filetype_of_extension` |
| `appspace.h` | `appspace_malloc`, `appspace_calloc`, `appspace_realloc`, `appspace_free`: memory below 4 GB |
| `osthread.h` | Native threads, mutexes and conditions on OS_Thread and OS_Futex ([Chapter 2](02-POSIXEnvironment.md)) |
| `oslib/*.h` | Typed SWI veneers (below) |

SWI calling convention for native code: `SVC #0` with the SWI number in
X10, R0 to R9 in X0 to X9; on return NZCV carries the flags and V set
means X0 points to an error block. 32-bit parameters use the low 32 bits
only; a 64-bit parameter's `-1` must be a 64-bit `-1`
(`Doc/Interface/ABI`, "SWIs").

**Pointers RISC OS keeps as 32-bit words.** malloc gives memory above
4 GB. Indirected icon text and validation strings, window titles, menu
item text and template workspace are 32-bit words in RISC OS blocks, so
that memory must come from `appspace_malloc` or be static
(`Sources/Lib/CLib/riscos64/h/appspace`).

### OSLib-style headers

`Tools/swigen -o` makes `include/oslib/<name>.h` from a module's SWI
definitions file: for every SWI and reason given a C name, a
`static inline x<name>()` taking the registers as typed arguments, each
output stored at its own width (`Tools/ReadMe`, "swigen"). The SDK
currently carries `osspriteop.h` (from the kernel's SWIs), `wimp.h`,
`colourtrans.h`, `font.h`, `draw.h`, `hourglass.h` and `messagetrans.h`
plus `types.h` (`Sources/Lib/CLib/GNUmakefile`, `OSLIB_SWIS`). For
example:

```c
#include "oslib/wimp.h"
wimp_w w;
os_error *e = xwimp_create_window(&block, &w);
```

These are generated, not OSLib itself (OSLib is GPL: `Doc/Licences/
OldLibraries.md`). Both of OSLib's forms are made: `xwimp_poll()` returns the
error, and `wimp_poll()` returns the result and raises an error. The set now
includes the kernel and filing-system headers (`os`, `osfile`, `osfind`,
`osgbpb`, `osargs`, `osfscontrol`, `osbyte`, `osword`, `osmodule`, `osheap`,
`osreadsysinfo`, `fileswitch`, `territory`), made from `Sources/Lib/OSLib/
swis`, and the Wimp's blocks and constants. A module not in `OSLIB_SWIS` is
called through `_swix`. Chapter 16 of the SDK guide says how to use them,
and what differs on 64 bits (Wimp blocks keep their 32-bit words).

### RISC_OSLib

`Sources/Lib/RISC_OSLib` is Acorn's desktop C library (wimp, wimpt, win, event,
menu, dbox, template, baricon, flex and the rest), ported to AArch64 from
RISC OS Open's Apache-2.0 source. The SDK carries it as `Include/RISC_OSLib`
and `Lib/libriscoslib.a`; `Makefiles/CRISCOSLib` builds a program on it.

### C++

`gmake cxx` builds GCC 16.2's C++ runtime against CLib and installs
`aarch64-elf-g++` (`Sources/Lib/CLib/cxx/mkgcc`). Exceptions, RTTI,
`std::thread`, `std::mutex`, iostreams and `<filesystem>` are tested
(`test/cxx/t_cxx`). The specs file defines `_GNU_SOURCE` for C++ and puts
the C++ headers on the system include path. `std::thread` is a POSIX
thread: in a native program use it only inside ported libraries, by
Andy's threads rule (Chapter 2).

### Dynamically linked ports

Ports may be linked as Linux programs are (`Sources/Lib/CLib/ReadMe`):

```
aarch64-elf-gcc -B<sdk>/ -specs=riscos64-dynamic.specs -O2 -o prog prog.c
aarch64-elf-gcc -B<sdk>/ -specs=riscos64-dynamic.specs -fPIC -shared -o libx.so x.c
```

The program is a PIE naming `/lib/ld-musl-aarch64.so.1` as its
interpreter; `libc.so` is its own dynamic loader and is carried in
`!Unix` as `lib.ld-musl-aarch64/so/1` and `lib.libc/so` (FAT has no
links, so each name is a real file). `libriscos.a` is linked into each
program, not into `libc.so`. Executables are linked `-z norelro`
(application space cannot be protected); shared objects have RELRO. A
PIE too big for application space is placed in the task's private range
above 4 GB by the kernel, as Linux places PIEs at `ELF_ET_DYN_BASE`
(`Sources/Kernel/c/elf`); a small one stays at &8000. Everything of ours
(ROM programs, Configure, native apps) stays static: a program started
before `!Unix` has been seen has no `/lib`.

A static program linked with `-Wl,--export-dynamic` can `dlopen(NULL)`
and `dlsym` its own symbols (GModule needs this for GtkBuilder signal
handlers); any other `dlopen` is refused in a static program.

### Building a module

Modules link KernelLib, not CLib (`Sources/Lib/KernelLib/ReadMe`). The
pattern, from `Sources/Windows/WindowsSubsystem/GNUmakefile`:

1. `cmhg -I <KernelLib>/work/inc -o work/o/<Name>Hdr.s -d work/o/<Name>Hdr.h cmhg/<Name>Hdr`:
   the module header, tables and veneers as GNU assembler, and the C
   header (`Tools/cmhg`). Acorn CMHG's keywords are accepted, plus two of
   ours: `module-is-smp-safe` (flags bit 4: the kernel calls the module
   without the RISC OS lock, so every entry must be safe on several CPUs
   at once) and `module-allows-instances` (bit 3) (`Tools/ReadMe`,
   "cmhg").
2. Compile each C file with `$(PRIVILEGED_CFLAGS)` (`Tools/mk/aarch64.mk`:
   `-ffreestanding -fno-builtin -fPIE -fvisibility=hidden
   -mgeneral-regs-only -ffixed-x18 -mstrict-align -mno-outline-atomics
   -fno-stack-protector` and the warnings as errors). Vector code goes in
   separate files built with `SIMD_CFLAGS` and is only run inside an
   OS_SIMD claim.
3. `ld -pie --no-dynamic-linker -T Tools/mk/module.ld ... libkernellib.a $(LIBGCC)`.
4. `modlink -o work/<Name> work/<Name>.elf`: checks the result and
   completes the flags table.
5. Resources: list them in `RES_FILES` and include `Tools/mk/resources.mk`;
   `resgen` builds a ResourceFS block the module registers itself
   (`resourcefiles_register`), since each module carries its own
   resources.

A module's SWIs are described in a `SWIs` file in `Tools/swigen` format,
from which the SWI numbers, the reference page and the OSLib-style
veneers are made.

### The native compiler

The same toolchain is packaged to run on RiscOS-64 itself: `gcc`,
`binutils` (with `gmp`, `mpfr`, `mpc`), `make` and the Unix tools a
configure script needs are recipes in `Sources/Ports`
(`Sources/Ports/ReadMe`, "The recipes"). Installed in `/usr`,
`gcc hello.c -o hello` needs no flags: the driver reads a specs file
made from `riscos64.specs` with its names made `/usr`'s. `cc1` and
`cc1plus` are linked `-appspace-high`. A native `configure` needs
`--build=aarch64-unknown-riscos` (`Sources/Lib/CLib/ReadMe`, "A native
compiler").

The SDK's compiler defines neither `__linux__` nor `__unix__`. Ports that
choose musl-on-Linux's interfaces by those macros (GLib, GTK, SDL,
fontconfig) pass them explicitly in their recipes (`Sources/Ports/ReadMe`,
"GUI ports").

## Programmer notes

- Start a native desktop program from `Sources/Desktop/Demo/c/example`
  (the `!Example` Wimp program, also built on CLib as
  `work/test/Example`).
- Keep native programs static and check with `readelf -d`.
- Put strings the Wimp keeps pointers to in `appspace_malloc` memory or
  static arrays.
- A module that sets `module-is-smp-safe` must protect its own state
  with its own spinlocks or atomics; see `Sources/Linux/LinuxSubsystem/c/module`
  for a small example.

## Related

- `Doc/Plans/SDK`, `Doc/Interface/ABI`, `Tools/ReadMe`.
- [Chapter 2](02-POSIXEnvironment.md), [Chapter 4](04-PortingLinuxSoftware.md).
- [Volume 1: Kernel](../1-Kernel/) for the module interface.
