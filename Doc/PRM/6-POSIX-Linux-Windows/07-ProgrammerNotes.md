# Chapter 7: Programmer notes and FAQ

## Introduction

Practical advice that cuts across the paths in this volume: which path
for which kind of program, performance, look and feel, and how to debug
each kind of program.

## Which path for which kind of program

| Kind of program | Recommended path | Why |
|-----------------|------------------|-----|
| A new desktop application for RISC OS users | A (native) | Full RISC OS look, file types, drag and drop with the Filer, no dependencies |
| A desktop front end for portable code (a codec, a protocol, a database) | B (native with POSIX) | Keep the library as ported C, write the user interface for the Wimp |
| A Configure page, a system utility, anything started before the desktop | A or B, static | Must not depend on `!Unix`; may run from ROM or PreDesktop |
| A module (driver, filing system, service) | Module on KernelLib ([Chapter 3](03-SDK.md)) | Modules never link CLib |
| A Unix command-line tool | C (recipe) | Static, typed file names, lives in `/usr/bin` |
| A GTK, SDL or Qt desktop application you will maintain | C (recipe), `link=shared` for GTK families | Our theme, Wimp scroll bars and menus through our GTK patches |
| A very large Linux application (browser, office suite) | D (Debian binary) | Porting cost is out of proportion; Debian's updates apply |
| A game | C if it is SDL-based and small; D otherwise | SDL's `riscos` audio driver and Wayland video work in both |
| A Windows-only program with an ARM64 build | E (Wine) | Nothing else runs it |
| An old 26-bit or 32-bit RISC OS program without source | Translator | [Volume 2](../2-Translation/) |

## Performance

- **Start time.** A static native program starts fastest: no loader, no
  libraries. The kernel maps a program's pages from the page cache as
  they are touched, reading 128 KB around each miss, and keeps recently
  run programs' pages (`Sources/Kernel/h/progimage`; noted in
  `Sources/Ports/apps/UnixGUI/launch`). Large Linux applications are
  SD-card bound at first start; the second start is much faster.
- **Allocation.** CLib's malloc is mimalloc: about 83 ns a malloc and
  free on a Pi 3B+ with one thread, and it scales across threads
  (`Sources/Lib/CLib/mimalloc/ReadMe`, measured 26/11/2026).
- **Threads.** Native programs are pre-emptive and SMP: a long job on a
  worker thread (`osthread_create`) keeps the Wimp responsive. Real-time
  policies exist (FIFO, RR, priorities 1 to 32) but are limited to 95 %
  of a CPU while time-shared work waits there.
- **SIMD.** Programs may use NEON freely. Privileged code (modules) must
  claim it with OS_SIMD and keep vector code in separate files
  (`Tools/mk/aarch64.mk`, `SIMD_CFLAGS`).
- **System calls.** A POSIX call is a function call into CLib plus one
  SWI; there is no emulation layer for native or dynamic Linux programs.
  Static Linux programs pay one extra round trip per system call (EL1 to
  the helper at EL0 and back through OS_Subsystem 7).
- **Wine** adds a wineserver process and a per-person prefix; expect the
  slowest start of all the paths.

## Look and feel

- Native programs: use Templates and Messages files carried in the
  application, sprites in `!Sprites`, `!Sprites22`, `!Sprites11`, and the
  Wimp's own furniture. New system applications copy the Configure
  pages' templates and widgets so they match (project rule of
  24/11/2026).
- Ported GTK programs: do not set a theme. The person chooses the RISC
  OS theme or Paper (light or dark) on the Configure Wayland page, and
  the launcher applies it.
- Frames: a program that draws its own header bar (GTK 4, libadwaita)
  gets no Wimp frame; one that asks for server-side decorations, or asks
  for nothing and draws no shadow, gets the Wimp's. Users can override
  per program in Configure (`Wayland$WimpFrame`, `Wayland$OwnFrame`,
  `Win$WimpFrame`). See [Chapter 1](01-ChoosingAPath.md).
- Icons: `$.Apps.Linux` and `$.Apps.Windows` applications take their sprites
  from the program's own icon (freedesktop hicolor PNG, or the PE's first
  icon group). Give your port a good 256x256 icon.
- File types: native and ported programs can set types (`filetype_set`,
  or a `,xxx` name). Debian and Windows programs cannot; files they save
  get the type MimeMap gives the extension only when something types
  them later.
- Fonts: GTK programs use fontconfig with DejaVu and the configured
  fonts in `!UnixGUI`; they do not use the RISC OS Font Manager.

## Debugging

### Logs

| What | Where |
|------|-------|
| The kernel's and modules' log (boot, `klog`, self-tests, LinuxSubsystem's first-call and unanswered-call lines) | The serial port |
| A `$.Apps.Linux` application's output | `$XDG_RUNTIME_DIR/<App>.log`, else `$HOME/.cache/appsunix/<App>.log`, else `/tmp/<App>-<uid>.log` (`Sources/Ports/apps/UnixGUI/launch`) |
| A Windows desktop program's output | `$HOME/.cache/appswin/<name>.log` (`!Win.bin.winrun`) |
| WaylandServer protocol trace for a client | Set `WaylandServer$Trace` to the client's name (`Sources/Desktop/WaylandServer/c/server`) |

### Commands

| Command | What it shows | Source |
|---------|---------------|--------|
| `*Tasks` | Every task: id, group, session, state | `Sources/Kernel/c/taskcommands` |
| `*Threads` | Every thread, what it waits for, where it runs | `Sources/Kernel/c/commands` |
| `*Kill [-Force \| -<signal>] <task>` | SIGTERM by default, SIGKILL with `-Force`, or the signal named | `Sources/Kernel/c/commands` |
| `*LinuxStatus` | Linux tasks, system calls by count, unanswered calls | LinuxSubsystem |
| `*LinuxTrace <task> on|off` | Every Linux system call of a task to the log | LinuxSubsystem |
| `*WinStatus` | Whether Wine can run, and how &FD9/&A4E run | WindowsSubsystem |
| `*WaylandServer Status` | Whether the Wayland server runs | WaylandServer |
| `*SelfTest` | Re-runs the kernel self-tests, including LinuxSubsystem's | Kernel |

### The Debugger module

The Debugger (`Sources/Programmer/Debugger`) is an SMP-safe module on the
kernel's OS_Debug (&89). It works on any task, native, ported or Linux:

| Command | Syntax |
|---------|--------|
| `*Debug` | `*Debug <task>`: attach |
| `*NoDebug` | `*NoDebug [<task>]`: detach |
| `*BreakSet`, `*BreakClr`, `*BreakList` | `*BreakSet <address> [<task>]` |
| `*ShowRegs` | `*ShowRegs [<thread>]` |
| `*Continue` | `*Continue [<thread>]` |
| `*Memory`, `*MemoryI` | `*Memory <address> [<task>]`; `*MemoryI` disassembles AArch64 |
| `*GDB` | `*GDB <task>`: hands the task to stock GNU GDB over the serial line until it detaches |

A breakpoint is a BRK written over the task's instruction. The GDB stub
presents one thread per task, and takes the console's serial line while
in use (`Sources/Programmer/Debugger/ReadMe`).

### Debugging POSIX programs

- `fork`-heavy code: each child is a task in `*Tasks`; a stopped child
  (SIGSTOP, SIGTTIN) shows as stopped.
- `strace`-style tracing exists only for Linux-built code
  (`*LinuxTrace`). For native programs use the Debugger or `printf` to
  standard error, which in a task window appears in the window.
- A program that hangs waiting for the keyboard outside the foreground
  group has been sent SIGTTIN; bring it forward or redirect its input.
- An error "Ended by signal <n> (<name>)" means a signal's default
  action ended the task; install a handler or fix the fault.

## FAQ

**Can a native program call both SWIs and POSIX?** Yes; that is the
normal case. See `Sources/Lib/CLib/test/c/t_blend`.

**Should my native program use pthreads?** No. Use `osthread.h`
(OS_Thread and OS_Futex). pthreads are for ported software. Remember
that `osthread` workers must not call `malloc` or stdio.

**Why does my Wimp window show rubbish for an indirected icon?** Its
text was in malloc memory above 4 GB; the Wimp keeps a 32-bit pointer.
Use `appspace_malloc` or a static buffer.

**My `_swix` call with -1 does the wrong thing.** A 64-bit parameter's
"-1" must be a 64-bit -1 (`-1L`), not an `int`.

**How do POSIX names map to RISC OS names?**
`/ADFS/HardDisc/Docs/notes.txt` is `ADFS::HardDisc.$.Docs.notes/txt`.
Use `filename_to_riscos` and `filename_to_posix`.

**Can I depend on `!Unix` from a native application?** No: native
applications are self-contained static ELF (Andy, 25/11/2026).

**Can my port run before the desktop?** A static port can, once
`!Unix.!Boot` has run (it runs from PreDesktop), since `/usr` is only
defined then. Our own boot-time programs do not depend on `!Unix` at all.

**Do Linux programs get RISC OS file types?** Ported ones (on CLib) do,
through `,xxx` names. Debian binaries and Windows programs do not.

**Why does my Debian program have no sound?** ALSA, PulseAudio, SDL and
PortAudio programs all play through SoundStream (ALSA since 05/12/2026,
through Debian's pulse plugin on our libpulse). Check `*SoundStreams`
while it plays, and that `!UnixGUI` has `lib.alsa-lib` and
`share.alsa.riscos/conf`. See [Chapter 4](04-PortingLinuxSoftware.md).

**Can I run x86 Linux or Windows programs?** No. There is no x86
translator. Only AArch64 Linux and ARM64 Windows binaries run.

**Can a module use POSIX?** No. Modules link KernelLib, which has only a
freestanding standard C subset and the RISC OS interface. Modules may
offer descriptors to programs (OS_Descriptor 20, 25, 31) and run worker
threads (OS_Worker).

**Where do I report a Linux system call that is missing?** Run the
program, then `*LinuxStatus`; the log line names the call number and the
PC it came from. The fix goes in CLib's `sys_*.c`, which serves native
programs too.

## Related

- [Chapter 1](01-ChoosingAPath.md) to [Chapter 6](06-WindowsSubsystem.md).
- [Volume 1: Kernel](../1-Kernel/) for OS_Debug, OS_Thread, OS_Signal.
- `Doc/Interface/Programs`, "Debugging".
