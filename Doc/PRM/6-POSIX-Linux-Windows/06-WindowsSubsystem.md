# Chapter 6: The Windows subsystem

## Introduction

RiscOS-64 runs Windows programs built for ARM64 under Wine. Wine is
Debian 13's (Wine 10.0), unchanged, carried in `!Boot.Resources.!Win`.
It is a dynamic glibc program, so it runs on CLib's glibc front door like
any Debian program ([Chapter 5](05-LinuxSubsystem.md)) and needs nothing
of LinuxSubsystem. The Windows program is a PE image that Wine maps
inside its own task. Wine draws through its Wayland driver on the
WaylandServer.

The WindowsSubsystem module (`Sources/Windows/WindowsSubsystem`, in ROM
on both boards: `Images/BCM2837/GNUmakefile`, `Images/RK3399/GNUmakefile`)
is RISC OS's side: file types, double-click, `*WinRun` and `*WinStatus`.
It contains no Wine code.

x86 and x86-64 Windows programs are **not supported**: there is no x86
emulator, and the module refuses them by name rather than letting them
fail inside Wine.

New in RiscOS-64. The file type &FD9 keeps RISC OS 5.30's name,
MSDOSexe.

## Overview

```mermaid
flowchart LR
    DC["Double-click app.exe (&FD9)"] --> AL["Alias$@RunType_FD9: WimpTask WinRun %*0"]
    CMD["*WinRun app.exe args"] --> WR
    AL --> WR["WindowsSubsystem: check MZ, PE, machine, subsystem"]
    WR -->|"x86-64 / x86 / Arm32"| ERR["Error &82002 NotARM"]
    WR -->|"ARM64 / ARM64EC"| RUN["Sh /opt/win/bin/winrun [-q] [-msi] file args (in the caller's task, as the caller)"]
    RUN --> PFX{"$HOME/.wine exists?"}
    PFX -- no --> SET["winsetup window + wine wineboot -i"]
    PFX -- yes --> WINE
    SET --> WINE["wine64 (Debian 13) on CLib's glibc front door"]
    WINE --> WL["Wine's Wayland driver -> WaylandServer -> Wimp window (Wine's own frame)"]
    WINE --> SYNC["winapps sync: Start-menu shortcuts -> $.Apps.Windows.!App"]
```

## Technical details

### What the module does

From `Sources/Windows/WindowsSubsystem/c/module` and `c/types`:

- At initialisation it sets `File$Type_FD9` (MSDOSexe) and
  `Alias$@RunType_FD9` to `WimpTask WinRun %*0`, so double-clicking a
  Windows executable runs it; and `File$Type_A4E` (WinMSI, RiscOS-64's
  own type, `Doc/Plans/Allocations` 10) with `Alias$@RunType_A4E`, also
  `WimpTask WinRun %*0`. `*WinRun` recognises an installer (the OLE
  compound-file signature D0 CF 11 E0 A1 B1 1A E1 at offset 0, plus a
  name ending `.msi` or the type &A4E, since `.doc` and `.xls` files have
  the same signature) and runs it as `msiexec /i` (`c/types`). On
  finalisation the module removes both run aliases.
- `*WinRun <file> [args]` checks the file: `MZ`, the PE header, the
  machine (ARM64 &AA64 or ARM64EC &A641 run; x86-64 &8664, 32-bit x86 and
  32-bit Arm are refused with their names), and the PE subsystem. Then it
  runs `Sh /opt/win/bin/winrun` on it in the caller's own task, as the
  person running it: with `-q` for a GUI program (in the background, its
  output to `$HOME/.cache/appswin/<name>.log`), with `-q -msi` for an
  installer, and with neither for a console program, whose output comes
  where `*WinRun` was typed (a task window).
- `*WinStatus` reports where Wine is, whether `wine64` is there, and what
  runs &FD9 and &A4E.

Kernel support is general, not in the module: X18 (the Windows ARM64
ABI's TEB pointer) is preserved for the program across every exception
and switch (`Sources/Arch/AArch64` vectors; all our code is built
`-ffixed-x18`), and OS_VM's low window gives Wine the fixed addresses it
needs below 4 GB (`Sources/Kernel/h/vm`; `Doc/Plans/WindowsSubsystem`
2.2, 2.3).

The module is SMP-safe: nothing is written after initialisation and each
command works on its caller's stack.

### !Win

`!Boot.Resources.!Win` is made by `Sources/Ports/apps/Win/mkwin` from
Debian 13 arm64 packages, each checked against the Debian index's
SHA256. Left out: the X11, ALSA, GStreamer, gphoto2, pcap, OpenCL, CAPI
and smart-card drivers; Direct3D (wined3d needs GL we do not give it
yet) and the D3DX, XAudio2 and XACT DLLs; the HTML engine, Mono and
Gecko; the debugger; old C++ runtimes; the x86 directories; the
preloader. `win32u.so` is rebuilt from Wine's source with our patch that
removes the minimise button from Wine's own frame (Wine 10.0's Wayland
driver cannot minimise; `mkwin-win32u`, `patches/`). The PE DLLs' DWARF
is stripped (about 140 MB in all).

`!Win.!Boot` (`Sources/Ports/apps/Win/!Boot,feb`) sets `Win$Dir`,
`UnixFS$/opt/win`, `UnixFS$/usr/share/wine` (Wine's NLS files),
`UnixFS$/run/user` to `tmpfs:$.shm.run` if not set, and
`PosixEnv$WIN_WIMPFRAME` as a macro of `Win$WimpFrame`. Without the
module (an older ROM) it provides `*WinRun` and the run types by alias.

`!Win.bin`:

| File | What |
|------|------|
| `wine` | Runs Debian's `wine64` from `!Win`'s tree as the person running it, with their own prefix, on Wine's Wayland driver; marks every process so the WaylandServer gives Wine's windows Wine's frame |
| `winenv` | Sets `HOME` (the running user's own home from `/etc/passwd` if the given `HOME` belongs to someone else) and `WINEPREFIX` (default `$HOME/.wine`); with no home, no prefix is made |
| `winrun` | What `*WinRun` runs: RISC OS name to POSIX name, the prefix made at first run (`winsetup`'s window on the desktop, else a message), then the program or `msiexec /i`, then `winapps sync` |
| `winsetup` | The first-run window while `wineboot -i` makes the prefix |
| `winapps`, `winappcore.py` | Make or remove `$.Apps.Windows.!App` applications for Start-menu shortcuts that came or went |

### $.Apps.Windows

A `$.Apps.Windows.!App` is made by `winappcore.py` from three places that
share it: `winapps` (after each run, from the Start-menu shortcuts a
program's installer made), `Sources/Ports/apps/Win/mkwinapp` (on the
host, from a portable program: `mkwinapp program.exe --name App
[--files DIR]`), and `!AppStore` (the Windows catalogue). Its contents:

- `!Run`: `WimpTask Sh /opt/unixgui/launch <App$Dir> App winapp %*0`, the
  same launcher as `$.Apps.Linux` (the Wayland environment, the person's
  own log, no command window);
- `bin/winapp`: runs `winrun -f` on `prog/<program>`;
- `prog/`: the program and its files as its vendor ships them (a
  portable program's `doLocalConf.xml` is left out, so settings go to
  each person's prefix);
- `!Sprites`, `!Sprites22`, `!Sprites11`: from the program's own first
  `RT_GROUP_ICON` resource;
- `!Boot`: `App$Dir`, the sprites, and `!Win` and `!UnixGUI` booted if not
  yet seen.

### The AppStore's Windows section

`Sources/Ports/apps/AppStore/wincatalogue` lists Windows ARM64 programs
fetched from their makers' own addresses, each checked against a
SHA-256 (the maker's published sum where there is one): kind `exe` (one
portable program), `zip` (a portable zip) or `setup` (an installer run
silently under Wine into the application, with arguments such as
`/S /D={dir}`). Checked 27/11/2026: PuTTY 0.85, Notepad++ 8.9.9.1,
7-Zip 26.06. A package named `win:<id>` is installed into `Apps.Windows`
(`appstore.py`, `install_windows`; `winstore.py`).

### The Configure Wine page

`Sources/SystemRes/DesktopBoot/Configure/c/winesetup` ("Wine"; the
"Windows" page is the window settings page) is the person's own
settings, along `winecfg`'s lines:

- Windows version reported to programs (`HKCU\Software\Wine` "Version",
  per program under `AppDefaults\<prog.exe>`); Wine's default is
  Windows 10.
- Text size (`HKCU\Control Panel\Desktop` "LogPixels", 96 if none).
- Drives D: to Y:, each a link `$WINEPREFIX/dosdevices/<x>:` to a POSIX
  directory; C: and Z: are Wine's own.
- Programs: those in `$.Apps.Windows`, those with their own settings, and any
  added by name, each with its own Windows version and "Use the RISC OS
  window frame" (kept in `Choices:Wine.WimpFrame` as one
  `Set Win$WimpFrame ...` line, which `!Win.!Boot` runs).
- Reset Windows setup: ends the person's wineserver and deletes their
  prefix.

Values are read from the prefix's `user.reg` (`c/winereg`); changes go
through Wine's own `regedit /S` in the background, since the wineserver
owns the registry while it runs.

### Window frames

Wine's windows have Wine's own frame, with no Wimp furniture: the
WaylandServer recognises a Wine client by a variable in the environment
of the process or one of up to six ancestors
(`WINDOWSSUBSYSTEM=` or `WINESERVER=`, read from `/proc/<pid>/environ`;
`Sources/Desktop/WaylandServer/c/frames`). A program named in
`Win$WimpFrame` keeps the Wimp's frame instead, with Wine's buttons
inside it (`c/server`, `frame_decide`).

### Audio

Windows programs' sound goes through Wine's PulseAudio driver
(`winepulse.drv` and `winepulse.so`, kept in `!Win`; `winealsa` is left
out), which loads our `libpulse.so.0` in `!UnixGUI.lib`, which writes to
SoundStream. So a Windows program's sound is one SharedSound stream like
any other program's, with no mixing, resampling or volume of its own in
the path (`Sources/Ports/apps/Win/mkwin`, 28/11/2026). XAudio2, X3DAudio
and XACT DLLs are not carried. The architecture is in
[Volume 4](../4-FilingSystems-Devices/) ([Sound](../4-FilingSystems-Devices/20-Sound.md), [SoundStream](../4-FilingSystems-Devices/21-SoundStream.md)).

### Printing

Wine's winspool prints through our `libcups.so.2` on PrintSpool
([Chapter 4](04-PortingLinuxSoftware.md)).

### Limitations

- ARM64 only. An ARM64EC program passes the module's check but any x64
  code inside it cannot run, as there is no x86 emulator.
- No Direct3D (no wined3d), so 3D games and programs that need D3D do
  not run.
- No minimise in Wine's own frame.
- No Mono or Gecko: .NET programs and programs that embed Wine's HTML
  engine do not work.
- The first run for each person takes about two minutes to make the
  prefix.
- A person with no home directory of their own cannot run Windows
  programs (no prefix is made).

## Service calls

Service_ResourceFSStarting only (to re-register its Messages file).

## SWI calls

None. The SWI chunk &82000 is reserved for later; its errors are
numbered from it.

## * Commands

### *WinRun

New in RiscOS-64.

Syntax: `*WinRun <program> [<arguments>]`

Runs a Windows ARM64 program, as the person running it, under Wine
(`!Boot.Resources.!Win`). What a console program prints goes to the task
window or command line it was started from; a desktop program runs in
the background with its output in `$HOME/.cache/appswin/<name>.log`.

Errors:

| Number | Token | Message |
|--------|-------|---------|
| &82000 | NoWin | Windows programs need Wine: !Win is not in !Boot.Resources (or has not been seen yet) |
| &82001 | NotPE | <file> is not a Windows program |
| &82002 | NotARM | <file> is a Windows program for <machine>, and only ARM64 Windows programs run yet |
| &82003 | TooLong | The command line is too long |

Source: `Sources/Windows/WindowsSubsystem/c/module`,
`Resources/UK/Messages`.

### *WinStatus

New in RiscOS-64.

Syntax: `*WinStatus`

Says whether Windows programs can run: where Wine is, whether `wine64`
is present, what runs Windows executables (&FD9) and Windows Installer
packages (&A4E), and that ARM64 and ARM64EC run while x86-64 and 32-bit
x86 need an emulator that does not exist yet.

## Programmer notes

- Ship an ARM64 build. If your program has only x86 builds, it will not
  run on RiscOS-64.
- To make a portable program into an application, use
  `mkwinapp program.exe --name App --files DIR`.
- A Windows program sees a Windows file system: Z: is the POSIX root,
  so `Z:\ADFS\HardDisc\Documents` is `ADFS::HardDisc.$.Documents`.
- Console programs are best run from a task window with `*WinRun`, so
  their output is visible.
- Logs: `$HOME/.cache/appswin/<name>.log` for desktop programs.

## Related

- `Sources/Windows/WindowsSubsystem/ReadMe`, `Doc/Plans/WindowsSubsystem`.
- [Chapter 5](05-LinuxSubsystem.md): the glibc front door Wine runs on.
- [Chapter 1](01-ChoosingAPath.md): when to choose Windows.
