# Volume 6: POSIX, Linux and Windows

How to write, port and run software on RiscOS-64 that is not (or not
only) written against the RISC OS SWIs: native programs that use POSIX,
Linux software rebuilt from source, unmodified Linux AArch64 binaries
from Debian, and ARM64 Windows programs under Wine. It also describes the
SDK every native program is built with.

Everything in this volume is read from the source of the branch it was
written on (comb34, 05/12/2026). Paths are relative to the root of the
tree. Where a plan (`Doc/Plans/...`) or a ReadMe says something the code
does not do, the code wins and the difference is noted.

RiscOS-64 is not associated with RISC OS Open Ltd. "RISC OS 5.30" below
means the 32-bit release used as the reference for compatibility.

## Chapters

| # | Chapter | What it covers |
|---|---------|----------------|
| 1 | [Choosing a path](01-ChoosingAPath.md) | The five ways to bring a program to RiscOS-64, with their trade-offs and what users see |
| 2 | [The POSIX environment](02-POSIXEnvironment.md) | CLib (musl plus the RISC OS layer), the system-call map, files on the one VFS, processes and threads, signals, sockets, terminals, the environment, typed file names, conformance |
| 3 | [The SDK](03-SDK.md) | The cross toolchain, specs files, CLib, KernelLib, OSLib-style headers, C++, building native programs and modules, the native compiler |
| 4 | [Porting Linux software](04-PortingLinuxSoftware.md) | Sources/Ports: recipes, mkpkg and mkrepo, static and shared linking, packaging into $.Apps.Linux, the integration libraries (audio, printing, notifications, theming) |
| 5 | [The Linux subsystem](05-LinuxSubsystem.md) | How unmodified Linux AArch64 binaries run: the kernel's claim, LinuxSubsystem and its helper, the glibc front door, the Unix tree, /proc and /dev, Debian applications, Wayland, GPU, audio; OS_Subsystem and LinuxSubsystem SWIs |
| 6 | [The Windows subsystem](06-WindowsSubsystem.md) | WindowsSubsystem, Wine from Debian, *WinRun, $.Apps.Windows, the Configure Wine page, the AppStore's Windows section, frames, audio, limitations |
| 7 | [Programmer notes and FAQ](07-ProgrammerNotes.md) | Which path for which program, performance, look and feel, debugging |

## SWIs, commands and errors in this volume

| Kind | Name | Number | Status | Chapter |
|------|------|--------|--------|---------|
| SWI | OS_Subsystem (reasons 0 to 7) | &8F | New in RiscOS-64 | 5 |
| SWI | LinuxSubsystem_Attach | &81F80 | New in RiscOS-64 | 5 |
| SWI | LinuxSubsystem_SelfTest | &81F81 | New in RiscOS-64 | 5 |
| SWI | LinuxSubsystem_Unanswered | &81F82 | New in RiscOS-64 | 5 |
| Command | *LinuxStatus, *LinuxTrace | | New in RiscOS-64 | 5 |
| Command | *WinRun, *WinStatus | | New in RiscOS-64 | 6 |
| Errors | WindowsSubsystem &82000 to &82003 | | New in RiscOS-64 | 6 |
| File type | &A4E WinMSI | | New in RiscOS-64 | 6 |
| File type | &FD9 MSDOSexe | | Name unchanged from RISC OS 5.30; now runs under Wine | 6 |

The kernel SWIs a POSIX program relies on (OS_Process &81, OS_Thread
&82, OS_Futex &83, OS_Signal &84, OS_Clock &85, OS_VM &86,
OS_Descriptor &87, OS_Path &88, OS_Debug &89, OS_Terminal &8A,
OS_MessageQueue &8E) are documented in full in
[Volume 1: Kernel](../1-Kernel/). Chapter 2 of this volume says which
POSIX call each one serves.

## Related volumes

- [Volume 1: Kernel](../1-Kernel/): tasks, threads, futexes, signals,
  descriptors, the VFS.
- [Volume 2: Translation](../2-Translation/): 26-bit and 32-bit RISC OS
  software, the other way old software runs.
- [Volume 3: The desktop](../3-Desktop/README.md): the Wimp and WaylandServer windows, themes, notifications, printing.
- [Volume 4: Filing systems and devices](../4-FilingSystems-Devices/):
  SoundStream and SharedSound (the audio architecture), ProcFS, the
  filing systems behind POSIX names.
- [Volume 5: Networking](../5-Networking/): the Internet module behind
  POSIX sockets.
