# Chapter 1: Choosing a path

## Introduction

RiscOS-64 runs software from four worlds: its own (native AArch64 RISC
OS programs), old RISC OS (26-bit and 32-bit, through the translator),
Linux, and Windows. A developer bringing a program to the machine has
more than one way in, and the choice decides how the program looks, how
fast it starts, what it depends on, and how much work it takes.

This chapter is a decision guide. The chapters after it give the
mechanisms; this one gives the trade-offs. Translated 26-bit and 32-bit
software is described in [Volume 2](../2-Translation/) and only
mentioned here for completeness.

## Overview

There are five paths for a program you build or bring today:

| Path | What you start from | What you build | Runs as | Where it lives |
|------|--------------------|----------------|---------|----------------|
| A. Native RISC OS | Your own C (or C++) | A static AArch64 ELF on CLib, using the SWIs and the Wimp | A native task | Anywhere, usually an application directory (`!App`) |
| B. Native with POSIX | Your own C, or portable C code | The same static ELF, also using POSIX calls | A native task | Anywhere |
| C. Ported Linux software | Upstream source | A package (`.rpk`) built by a recipe in `Sources/Ports`; desktop programs also wrapped as `$.Apps.Linux.!App` | A native task (static or dynamic on CLib) | `!Boot.Resources.!Unix` (`/usr`), `$.Apps.Linux` |
| D. Unmodified Linux AArch64 binary | Debian 13 arm64 `.deb`, or any Linux AArch64 executable | Nothing: the binary is used as shipped | A native task on CLib's glibc front door (dynamic), or a LinuxSubsystem task (static) | `$.Apps.Linux` (made by the AppStore or `mkdebapp`), or anywhere for a command |
| E. ARM64 Windows program | A Windows ARM64 `.exe` or `.msi` | Nothing: the program is used as shipped | Wine (Debian's), itself a path D program | `$.Apps.Windows`, or anywhere (double-click) |

```mermaid
flowchart TD
    S[You have a program to bring to RiscOS-64] --> Q1{Do you have the source?}
    Q1 -- yes --> Q2{Is it written for RISC OS?}
    Q2 -- "yes, 26/32-bit only, no source" --> T[Translator: Volume 2]
    Q2 -- "yes, C source" --> A[Path A: native RISC OS on CLib]
    Q2 -- no --> Q3{Is it a Unix or Linux program?}
    Q3 -- "yes, and you want it to feel native" --> B[Path B: rewrite the front end as a Wimp program, keep the POSIX core]
    Q3 -- "yes, keep its own toolkit (GTK, Qt, SDL, ncurses)" --> C[Path C: a recipe in Sources/Ports]
    Q1 -- no --> Q4{What is the binary?}
    Q4 -- "RISC OS 26/32-bit" --> T
    Q4 -- "Linux AArch64 (Debian arm64)" --> D[Path D: run it unmodified]
    Q4 -- "Windows ARM64 .exe/.msi" --> E[Path E: Wine]
    Q4 -- "Linux or Windows x86/x86-64" --> X[Not supported: there is no x86 translator]
```

## Technical details

### Path A: a native RISC OS program

A native program is C (or C++) compiled by the stock `aarch64-elf-gcc`
with the SDK's specs file, linked statically against CLib, and loaded at
&8000 as file type &E1F (`Sources/Lib/CLib/ReadMe`; [Chapter 3](03-SDK.md)).
It calls the SWIs directly (`_swix`, `_kernel_swi`, or the typed
OSLib-style veneers in `oslib/*.h`), and is a Wimp task like any RISC OS
5.30 program, except that it is pre-emptively scheduled and may have
several threads.

- **Pros.** The real RISC OS look, with Templates, Messages, sprites,
  the icon bar, interactive help and the Filer's file-type protocols; the
  fastest start (a static ELF with no loader); no dependencies: the
  program is self-contained and never needs `!Unix` or `!UnixGUI`
  (`Tools/mk/sdk.mk`). It runs before the desktop, from ROM, or on a
  machine with no Unix tree.
- **Cons.** You write the user interface yourself against the Wimp.
- **Threads.** Native programs use the OS's own threads and futexes
  (OS_Thread, OS_Futex) directly through `osthread.h`, not pthreads
  (Andy's ruling of 16/11/2026; `Sources/Lib/CLib/riscos64/h/osthread`).
  Chapter 2 gives the rules.
- **What users see.** An ordinary RISC OS application: its own sprite,
  its own window furniture from the Wimp, the current desktop theme.

Examples in the tree: every Configure page
(`Sources/SystemRes/DesktopBoot/Configure/c/*`), `!WiFi`
(`Sources/Networking/WiFi/c/app`), `!Recorder` (`Sources/Apps/Recorder`).

### Path B: a native program that also uses POSIX

Exactly path A, plus the C library's POSIX half. Because CLib is one
library (musl 1.2.6 with its system calls made SWIs, and the RISC OS
layer beside it), a Wimp program may also call `open`, `socket`,
`getaddrinfo`, `poll`, `fork`, `mmap` and the rest, and mix them with
SWIs freely. `Sources/Lib/CLib/test/c/t_blend` is the reference: a Wimp
window made through `_swix`, POSIX threads, an HTTP fetch over a POSIX
socket, and the RISC OS name and type helpers in one program.

- **Pros.** Portable libraries (zlib, libcurl, OpenSSL, mbedTLS,
  FreeType, HarfBuzz) drop in, built from `Sources/Lib/<name>`; network
  code is ordinary BSD-sockets code; files can be named either way.
- **Cons.** The same as A for the user interface. Native programs must
  stay self-contained: link libraries statically and never depend on
  `!Unix` at run time (Andy's ruling, 25/11/2026).
- **What users see.** The same as A.

### Path C: Linux software rebuilt from source

The program's upstream release is built with the SDK by a recipe in
`Sources/Ports/recipes/<name>/Recipe`, which `mkpkg` turns into a signed
package (`.rpk`) that `pkg` installs into the Unix tree
(`Sources/Ports/ReadMe`; [Chapter 4](04-PortingLinuxSoftware.md)).
Command-line programs then live in `!Boot.Resources.!Unix`, which POSIX
programs see as `/usr`. Desktop programs (GTK 3, SDL, Qt through Debian)
are also wrapped by `Sources/Ports/apps/mkappsunix` as
`$.Apps.Linux.!App` application directories that start through the shared
launcher in `!Boot.Resources.!UnixGUI`.

- **Pros.** The program is ours: built against CLib, so it uses our
  file names, typed files (`foo,ffb`), our sockets, our users; you can
  patch it (overlays) and fix its integration (the RISC OS GTK theme,
  scroll bars, menus); it can be linked statically and so needs nothing
  at run time, or dynamically to share GTK and GLib.
- **Cons.** Someone has to write and maintain the recipe, and cross-
  building large software has traps (Chapter 4).
- **What users see.** A command in `/usr/bin` (from a task window, the
  `*` prompt or `/bin/sh`), or an application in `$.Apps.Linux` with its
  own freedesktop icon made into sprites, opening Wayland windows on the
  desktop. GTK 3 programs draw in the RISC OS theme
  (`Sources/Ports/recipes/gtk3-theme-riscos`) and take the Wimp's frame
  unless they draw their own (see "Window frames" below).

### Path D: an unmodified Linux AArch64 binary

Debian 13 (trixie) arm64 binaries run as shipped. There are two
mechanisms, chosen by the kernel as it loads the program
([Chapter 5](05-LinuxSubsystem.md)):

- A **dynamic** Linux program (one with `PT_INTERP`, almost every Debian
  program) is a native task: its interpreter `/lib/ld-linux-aarch64.so.1`
  is CLib's `libc.so`, which also answers as glibc's `libc.so.6` and the
  rest, with glibc's symbol versions and structure layouts
  (`Sources/Lib/CLib/ReadMe`, "glibc's front door"). No glibc code is in
  the tree. If the program's own code makes raw Linux system calls,
  LinuxSubsystem answers them.
- A **static** Linux program (EI_OSABI 3, Linux's ABI tag note, Go's
  build id note, or fixed at a non-RISC OS address) is claimed for the
  LinuxSubsystem module, whose helper answers every system call with
  CLib's own translation (`Sources/Linux/LinuxSubsystem/ReadMe`).

Desktop applications are laid out as `$.Apps.Linux.!App` by
`Sources/Ports/apps/mkdebapp` on the host, or by `!AppStore` on the
machine (same code, `debcore.py`), which fetches the `.deb` files from
Debian, checks their signatures, and carries the libraries we do not
provide inside the application.

- **Pros.** No porting at all: Firefox, Chromium, LibreOffice, GIMP,
  galculator and SuperTuxKart were brought this way
  (`Sources/Ports/apps/mkdebapp/ReadMe`). Debian's security updates
  apply.
- **Cons.** Larger (each application carries its own share of Debian
  libraries); the program sees a Linux machine, so it knows nothing of
  RISC OS file types or names; static Linux programs are single-threaded
  until LinuxSubsystem's stage 1b (`helper/helper.c`: `exit` is
  `exit_group`, `clone` with `CLONE_VM` and no `CLONE_VFORK` gives
  ENOSYS). Some system calls are not answered yet (counted by
  `*LinuxStatus`).
- **What users see.** The same as path C for desktop programs: an
  application in `$.Apps.Linux` with its own icon, Wayland windows,
  GTK in our theme when it uses our GTK. A program that uses its own
  GTK or Qt keeps its own look; GTK 4 and libadwaita programs draw their
  own frame.

### Path E: an ARM64 Windows program

The WindowsSubsystem module (in ROM) makes a Windows executable (&FD9)
or Windows Installer package (&A4E) runnable by double-click, and
`*WinRun` runs one from the command line. It runs Debian 13's Wine,
unchanged, from `!Boot.Resources.!Win`; Wine is itself a dynamic glibc
program on CLib's front door (path D) and opens its windows on the
WaylandServer ([Chapter 6](06-WindowsSubsystem.md)).

- **Pros.** Windows ARM64 programs run as their makers ship them
  (PuTTY, Notepad++, 7-Zip are in the AppStore's Windows catalogue,
  `Sources/Ports/apps/AppStore/wincatalogue`).
- **Cons.** ARM64 only. x86-64 and 32-bit x86 programs are refused by
  name; there is no x86 emulator (`Sources/Windows/WindowsSubsystem/c/module`).
  Direct3D is left out of `!Win` (no GL for wined3d yet,
  `Sources/Ports/apps/Win/mkwin`). Each person has their own Wine prefix,
  made at first run.
- **What users see.** Double-clicking an `.exe` runs it; Start-menu
  shortcuts a program's installer makes become `$.Apps.Windows.!App`
  applications automatically (`!Win.bin.winapps`). Wine programs draw
  their own frame (Wine's) unless the person lists them in the Configure
  Wine page's "Use the RISC OS window frame".

### Comparison

| | A native | B native + POSIX | C ported | D Linux binary | E Windows |
|---|---|---|---|---|---|
| Look and feel | RISC OS | RISC OS | Its toolkit in our theme | Its own toolkit; our theme if it uses our GTK | Windows (Wine's) |
| Window frame | Wimp | Wimp | Wimp, or its own if it draws one | Wimp, or its own if it draws one | Wine's own (configurable) |
| File types | Yes | Yes (`,xxx` names) | Yes (`,xxx` names) | No | No |
| Start time | Fastest | Fastest | Fast (static) | Slower (loader, libraries) | Slowest (Wine, wineserver) |
| Depends on | Nothing | Nothing | Static: nothing; shared: `!Unix`, `!UnixGUI` | `!Unix`, `!UnixGUI` | `!Win`, `!UnixGUI`, `!Unix` |
| Threads | OS_Thread | OS_Thread (pthreads only inside ported libraries) | pthreads | pthreads (dynamic); one thread (static) | Wine's |
| Works before the desktop / from ROM | Yes | Yes | Static commands: once `!Unix.!Boot` has run (it runs from PreDesktop) | No | No |
| Effort | Most | Most | A recipe | None to little | None |

### What users see on disc

| Place | What | Made by |
|-------|------|---------|
| `!Boot.Resources.!Unix` | The Unix tree: `/usr` (also `/lib`, `/bin`, `/sbin` through `UnixFS$`), installed by `pkg` | `Sources/SystemRes/DesktopBoot/Unix/App/!Boot,feb`; `Sources/Ports` |
| `!Boot.Resources.!UnixGUI` | The shared GUI runtime: GTK 3 data, the RISC OS GTK theme, fonts, XKB, schemas, Xwayland, the launcher; `/opt/unixgui` | `Sources/Ports/apps/UnixGUI`, `mkappsunix` |
| `!Boot.Resources.!Win` | Debian's Wine and its ARM64 PE DLLs; `/opt/win` | `Sources/Ports/apps/Win/mkwin` |
| `$.Apps.Linux.!App` | One desktop program, ported (C) or Debian's (D) | `mkappsunix`, `mkdebapp`, `!AppStore` |
| `$.Apps.Windows.!App` | One Windows program | `mkwinapp`, `!Win.bin.winapps`, `!AppStore` |
| `Choices:Unix` (`<Boot$ChoicesRW>.Unix`) | `/etc`, `/var`, `/root`, `/usr/local` | `!Unix.!Boot` |

### Window frames

Every Wayland window (paths C, D, E) gets a frame decided by the
WaylandServer, in this order (`Sources/Desktop/WaylandServer/c/server`,
`frame_decide`):

1. An X11 window (through Xwayland) has the Wimp's frame.
2. A Wine window has its own frame, unless its program is listed in
   `Win$WimpFrame`.
3. A program listed in `Wayland$WimpFrame` has the Wimp's frame; one in
   `Wayland$OwnFrame` has its own.
4. Otherwise what the program asked for through `xdg-decoration` or KDE's
   server-decoration protocol; a program that asked for nothing but draws
   a shadow (GTK 4, libadwaita) has its own; anything else has the
   Wimp's.

The Configure Wayland page (`Sources/SystemRes/DesktopBoot/Configure/c/waylandsetup`)
and Wine page (`c/winesetup`) edit those lists.

## Programmer notes

- If the program is new and meant for RISC OS users, write it natively
  (A or B). It is the only path with the full RISC OS look, file-type
  integration and no dependencies.
- If it is an existing Unix program, prefer path C over D when you will
  maintain it: a ported program uses typed names, our users and our
  file names, and can be linked statically.
- Use path D for large programs nobody will port (browsers, office
  suites), and E only for Windows-only programs with an ARM64 build.
- Never build a native RISC OS program against `!Unix` libraries. If it
  needs a library, build that library into the program
  (`Sources/Lib/<name>`, `Sources/Lib/CLib/ReadMe`, "Porting the next
  library, in ten lines").

## Related

- [Chapter 2](02-POSIXEnvironment.md): what POSIX gives a native program.
- [Chapter 4](04-PortingLinuxSoftware.md): recipes and packaging.
- [Chapter 5](05-LinuxSubsystem.md), [Chapter 6](06-WindowsSubsystem.md).
- [Volume 2: Translation](../2-Translation/).
