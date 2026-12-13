# Chapter 5: The Linux subsystem

## Introduction

RiscOS-64 runs unmodified Linux AArch64 binaries: Debian 13 (trixie)
arm64 programs and libraries as Debian ships them, and static Linux
programs such as Go binaries. Nothing of Linux or glibc is in the tree;
only Linux's published ABI facts (system-call numbers, structure layouts,
flag values) and glibc's symbol names and versions are used
(`Sources/Linux/LinuxSubsystem/ReadMe`, "Licence"; `Sources/Lib/CLib/ReadMe`,
"glibc's front door").

There are three mechanisms, and which one applies is decided by the
kernel and CLib's loader as the program starts:

1. **Dynamic Linux programs** (with an ELF interpreter, which is nearly
   all of Debian) are native tasks. Their interpreter
   `/lib/ld-linux-aarch64.so.1` is CLib's `libc.so`, which answers as
   glibc.
2. **Linux code inside a native task**: if a dynamic program's own code
   makes raw Linux system calls (`SVC #0` with the number in X8), those
   calls, and only those, go to the LinuxSubsystem module.
3. **Static Linux programs** are claimed by the kernel for the subsystem
   "Linux", and every system call they make goes to LinuxSubsystem and
   its helper.

All three end in the same code: CLib's `__riscos_syscall`, the
translation every native POSIX program uses ([Chapter 2](02-POSIXEnvironment.md)).
So fork, exec, wait, signals, files, sockets and the terminal behave the
same for a Debian program as for one of ours, and a fix to CLib fixes
both.

This is new in RiscOS-64; RISC OS 5.30 has nothing comparable.

## Overview

```mermaid
flowchart TD
    L["Kernel loads an ELF (Sources/Kernel/c/elf)"] --> I{PT_INTERP?}
    I -- "yes: dynamic" --> N["Native task. Interpreter /lib/ld-*.so.1 = CLib libc.so"]
    N --> G{"Interpreter is ld-linux-aarch64.so.1?"}
    G -- yes --> GM["glibc mode: libc.so.6, libm.so.6, libpthread.so.0... are libc.so; GLIBC_2.17-2.41 versions checked; 8 MB thread stacks"]
    G -- no --> MM["musl mode (our dynamic ports)"]
    GM --> LC{"Object is Linux-built? (build-id / ABI tag / Go note / NEEDED libc.so.6)"}
    LC -- yes --> AC["OS_Subsystem 5 AddCode: its text is Linux code"]
    AC --> SV1["SVC 0 from that text -> LinuxSubsystem -> libc.so's dispatcher (Attach v2)"]
    I -- "no: static" --> C{"Kernel's claim: EI_OSABI 3, ABI tag, Go note, or ET_EXEC not at &8000/&0300_0000?"}
    C -- no --> NS["Native static program"]
    C -- yes --> R{"Subsystem Linux registered?"}
    R -- no --> E["Error &519 NoSubsystem"]
    R -- yes --> H["Helper loaded above 4 GB as interpreter; its range is native code"]
    H --> SV2["SVC 0 from the program -> LinuxSubsystem (EL1) -> helper dispatcher (EL0)"]
    SV1 --> T["__riscos_syscall: CLib's translation onto SWIs"]
    SV2 --> T
```

## Technical details

### Static Linux programs: the kernel's claim

`subsystem_claim` (`Sources/Kernel/c/subsystem`, called from
`Sources/Kernel/c/elf`) decides, for each image loaded:

- A dynamic program (`PT_INTERP`) is native whatever it is; its loader
  decides.
- Otherwise it is a Linux program if its ELF header has EI_OSABI 3, or it
  has Linux's GNU ABI tag note, or Go's build-id note, or it is an
  `ET_EXEC` whose lowest segment is neither at &8000 (`APP_BASE`) nor at
  &0300_0000 (`APP_UPPER_BASE`, `-appspace-high`).
- A Linux program needs a registered subsystem named "Linux". With none,
  it is refused with error &519 NoSubsystem ("<file> is a Linux program,
  and Linux programs are turned off (LinuxSubsystem is not loaded)").
- The task is marked with the subsystem, and the subsystem's helper
  (`/Resources/Resources/LinuxSubsystem/Helper`, in the module's
  ResourceFS files) is loaded as the program's interpreter, above 4 GB.
  The helper's range is recorded as the task's native code
  (`subsystem_helper_loaded`).
- A task keeps its subsystem across `fork`; a new image decides again.

### Static Linux programs: a system call's path

```mermaid
sequenceDiagram
    participant P as Linux program (EL0)
    participant K as Kernel SVC entry (EL1)
    participant M as LinuxSubsystem linux_syscall (EL1)
    participant H as Helper dispatcher (EL0, same task)
    participant C as CLib __riscos_syscall (in helper)
    P->>K: SVC 0, number in X8
    K->>M: subsystem task, PC outside native ranges
    M->>M: count, trace if *LinuxTrace on
    M->>P: save X0-X30, SP, PC, PSTATE below SP (no red zone on AArch64)
    M->>H: ELR = helper.dispatch, X0 = saved block, SP below it
    H->>C: helper_syscall: special cases, else __riscos_syscall(n, X0..X5)
    C->>K: SWIs (OS_Descriptor, OS_Path, OS_Process...)
    C-->>H: result or -errno
    H->>K: OS_Subsystem 7 Resume (block with X0 = result)
    K-->>P: carries on at PC, every register but X0 as it was
```

Source: `Sources/Linux/LinuxSubsystem/c/module` (`linux_syscall`),
`helper/start.s`, `helper/helper.c` (`helper_syscall`). The helper starts
first: it relocates itself, calls LinuxSubsystem_Attach with the address
of its table, and jumps to the program's entry with Linux's start
registers. SVCs from the helper itself are SWIs as in any program.

`rt_sigreturn` (139) is answered in the module: the task is sent to the
helper's restorer, which calls OS_Signal 7 with SP unchanged (where the
signal frame is).

What the helper answers itself, before CLib (`helper/helper.c`):

| Call | Helper's answer | Why |
|------|-----------------|-----|
| `set_tid_address`, `gettid` | The thread's id | CLib keeps thread state in TLS, which belongs to the Linux program |
| `set_robust_list` | 0 | |
| `rseq`, `clone3` | ENOSYS | glibc falls back |
| `exit` | `exit_group` | One thread a task until stage 1b |
| `clone` | `fork` only: `CLONE_VM` without `CLONE_VFORK` is ENOSYS; `CLONE_THREAD` or `CLONE_SIGHAND` is EINVAL; `CLONE_CHILD_SETTID`, `CLONE_PARENT_SETTID`, `CLONE_SETTLS` and a new stack are honoured | Threads are stage 1b; vfork is a copy-on-write fork |
| `rt_sigaction` | A handler without `SA_RESTORER` gets the helper's restorer, hidden again when read back | Linux's handlers return through the vDSO |
| `uname` | `sysname` "Linux", `release` "6.6.0-riscos64", `version` "#1 SMP RISC OS 8.00 LinuxSubsystem", `machine` "aarch64" | Programs check for Linux |
| `brk` | A Linux break in application space above the program | glibc's malloc and TLS set-up want it |
| `mprotect` below 4 GB | Succeeds, changes nothing (EINVAL if not page aligned) | Application space cannot be protected; glibc's RELRO must not fail |
| Everything else | `__riscos_syscall`; an ENOSYS answer is reported with LinuxSubsystem_Unanswered | |

So static Linux programs are single-threaded at present.

### Dynamic Linux programs: CLib's glibc front door

`libc.so` is also glibc's `libc.so.6` for AArch64
(`Sources/Lib/CLib/ReadMe`, "glibc's front door"; built 22/11/2026):

- **Versions.** It defines glibc's version nodes `GLIBC_2.17` to
  `GLIBC_2.41` (Debian 13's glibc), and every exported name glibc also
  has carries glibc's default version for it
  (`riscos64/glibc/abi`, made into a version script by `mkversion`).
  The build fails if `libc.so` lacks a name or version six real Debian 13
  programs import (`riscos64/glibc/needed`, `checkabi`).
- **Entry points** glibc has and musl does not, in
  `riscos64/syscalls/ldso/riscos64` (linked into `libc.so` only):
  `glibc_alias.s` (the `64` names, `__` names, `_l` forms, `dlvsym`),
  `glibc_chk.c` (the fortify family), `glibc_isoc23.c`,
  `glibc_pthread.c`, `glibc_misc.c` (`error`, `backtrace`, `strfromd`,
  `arc4random`, `close_range`, `mallinfo`, GNU `strerror_r` and
  `basename`...).
- **Layouts.** glibc's AArch64 sizes, so structures passed through any
  shared library match: `pthread_attr_t` 64 bytes, `pthread_mutex_t` 48
  with the lock at 0 and the kind at 16, the attribute types 8,
  `regex_t` with `re_nsub` at 48, `sem_t` 8-aligned, and Linux's sizes
  for `sched_param`, `rusage`, `sysinfo`.
- **The loader in glibc mode**, when the program's interpreter is
  `/lib/ld-linux-aarch64.so.1` (the same file as `ld-musl-aarch64.so.1`;
  the `clib` package installs both): `libc.so.6`, `libm.so.6`,
  `libpthread.so.0`, `libdl.so.2`, `librt.so.1`, `libutil.so.1`,
  `libanl.so.1`, `libresolv.so.2` and `ld-linux-aarch64.so.1` are all
  `libc.so` itself; every `GLIBC_` version an object needs is checked
  and a missing one refused by name; threads get glibc's 8 MB default
  stack; `__libc_stack_end` is set. The search path in both modes is
  `/lib`, `/usr/local/lib`, `/usr/lib`, `/usr/lib/aarch64-linux-gnu`,
  `/opt/unixgui/lib`, `/opt/unixgui/lib/aarch64-linux-gnu`.
- **TLS surplus.** The loader keeps 1664 bytes of static TLS surplus as
  glibc does (more with `GLIBC_TUNABLES=glibc.rtld.optional_static_tls=N`),
  so a `dlopen`ed library may use initial-exec TLS.
- **malloc** is mimalloc, the same as native programs
  (`Sources/Lib/CLib/mimalloc/ReadMe`).

Not yet (from the ReadMe): glibc's C `pthread_cleanup_push`
(`__pthread_register_cancel`), `getcontext` and kin, `fts`, `obstack`,
`argp`, and glibc's `locale_t` layout.

A Debian C++ program always gets Debian's own `libstdc++.so.6` and
`libgcc_s.so.1` in its application (`mkdebapp`): ours finds unwind tables
only through `__register_frame_info` and has the generic locale model.

### Linux code inside a native task

A dynamic program built for Linux may still make raw system calls from
its own code (Go runtimes, Bun, Claude Code's native binary, some Debian
libraries). CLib's loader (`ldso/dynlink.c`, `register_linux_code`)
gives each **Linux-built** object's executable segments to the kernel
with OS_Subsystem 5 AddCode, at start and after `dlopen` before its
constructors, and RemoveCode when one is unmapped. Linux-built means:
not `libc.so`, no "RISC OS" note, and a positive mark our toolchain
never makes (a GNU build-id note, Linux's ABI tag note, Go's note, or
`DT_NEEDED` of `libc.so.6`, `libc.musl-aarch64.so.1` or
`ld-linux-aarch64.so.1`). Everything the SDK builds is therefore never
touched (`Sources/Lib/CLib/ReadMe`, "Linux code's own system calls").

`libc.so` then attaches as the task's dispatcher (LinuxSubsystem_Attach,
table version 2). An `SVC #0` from an AddCode range comes to
`linux_syscall`, which bounces it to `__riscos_linux_dispatch` in
`libc.so` at EL0 (`src/riscos/linuxcode.c`, `s.linuxdispatch`); that
saves the SIMD registers, answers with `__riscos_syscall` using the
library's own TLS and threads, and resumes with OS_Subsystem 7.
`rt_sigaction` without `SA_RESTORER` is given `__restore_rt`; `io_uring`
is ENOSYS. The module logs each call number once per task ("LinuxSubsystem:
task N: Linux system call n, first from &PC"), so the calls a program
needs can be read off the log. Without LinuxSubsystem nothing is
registered and such SVCs stay SWIs.

### The Unix tree

POSIX names at the root that are not mounts are found through
`UnixFS$/<name>` variables ([Chapter 2](02-POSIXEnvironment.md)).
`!Unix.!Boot` (`Sources/SystemRes/DesktopBoot/Unix/App/!Boot,feb`) sets,
each only if not already set:

| POSIX | RISC OS | Notes |
|-------|---------|-------|
| `/usr` | `!Boot.Resources.!Unix` | Replaced by upgrades |
| `/lib` | `!Unix.lib` | `ld-linux-aarch64.so.1`, `ld-musl-aarch64.so.1`, `libc.so`, the core shared objects |
| `/bin`, `/sbin` | `!Unix.bin` | Merged, as Debian has them |
| `/bin/sh`, `/usr/bin/sh` | The Dash module's shell | Set by the Dash module |
| `/etc`, `/var`, `/root`, `/usr/local` | `<Boot$ChoicesRW>.Unix.etc`, `.var`, `.root`, `.local` | The machine's part, in Choices, made from a template the first time |
| `/opt/unixgui` | `!Boot.Resources.!UnixGUI` | Set by `!UnixGUI.!Boot` |
| `/usr/bin/xkbcomp` | `!UnixGUI.xwayland.xkbcomp` | For Xwayland |
| `/opt/win`, `/usr/share/wine` | `!Boot.Resources.!Win`, `!Win.usr.share.wine` | Set by `!Win.!Boot` |
| `/run/user` | `tmpfs:$.shm.run` | The WaylandServer's per-person directories (`!Win.!Boot`) |

It also adds `/usr/bin` to `Run$Path` after RISC OS's own, and sets
`PosixEnv$HOME` and `PosixEnv$LANG` (C.UTF-8). It exits at once on an OS
older than RISC OS 8.00 (`RMEnsure UtilityModule 8.00`), so a universal
`!Boot` booting RISC OS 3 to 5.30 is not affected.

### /proc and /dev

`/proc` is the ProcFS module (`Sources/FileSys/ProcFS`), a POSIX-only
mount (a RISC OS program never sees it). Nothing is kept: an object's
inode number encodes the task, thread or descriptor and the file
(`h/procfs`), each open makes the file's text there and then from
OS_Process 24 Describe, and links (`self`, `thread-self`, `cwd`, `exe`,
`root`, `fd/<n>`) are made per caller. It provides:

- machine files: `meminfo`, `cpuinfo` (with AArch64 feature flags),
  `loadavg` (sampled every 5 seconds), `uptime`, `stat`, `version`,
  `mounts`, `filesystems`, `partitions`, `vmstat`, `diskstats`,
  `tty/drivers`, `sys/kernel/{osrelease, ostype, hostname, pid_max,
  version, random/boot_id, random/uuid}`;
- `net/`: `tcp`, `tcp6`, `udp`, `udp6`, `raw`, `unix`, `dev`, `route`,
  `arp`, `snmp`, `netstat`, `sockstat` (from the Internet module's
  `Socket_Sysctl` and the kernel's AF_UNIX sockets);
- per task `/proc/<pid>/`: `stat`, `statm`, `status`, `cmdline`, `comm`,
  `environ`, `cwd`, `exe`, `root`, `fd/`, `fdinfo/`, `maps`, `mounts`,
  `task/<tid>/{stat, status, comm}`, `limits`, `io`.

`/proc/self/fd/<n>` is also followed by the kernel itself in OS_Path, as
Linux follows it (`Sources/Kernel/c/ospath`).

`/dev` is the kernel's: `null`, `zero`, `random`, `urandom`, `shm`, plus
names modules answer (OS_Descriptor 31), such as the GPU's
`/dev/dri/renderD128`. Pseudo-terminals come from OS_Descriptor 18.

### Installing Debian software

Debian packages are not installed with `pkg` (which is for our own
`.rpk` packages in `!Unix`, [Chapter 4](04-PortingLinuxSoftware.md)).
Debian desktop applications are made into `$.Apps.Linux.!App` by
`Sources/Ports/apps/mkdebapp` on the host, and by `!AppStore` on the
machine, which calls the same `build()` in `debcore.py`
(`Sources/Ports/apps/mkdebapp/ReadMe`):

1. **Index.** `InRelease` of trixie, trixie-updates and trixie-security
   over HTTPS, its OpenPGP signature checked with Debian's archive keys;
   `Packages.xz` and each `.deb` checked against it.
2. **Closure.** The package and its Depends and Pre-Depends, stopping at
   any package that ships a soname RiscOS-64 provides (`provided`:
   CLib's glibc names, `!Unix.lib`, `!UnixGUI.lib`, including our
   `libpulse.so.0`, `libcups.so.2`, `libSDL2-2.0.so.0`, Mesa's `libEGL.so.1`,
   `libGL.so.1`, `libGLESv2.so.2`, `libgbm.so.1`) and at the `skip` list.
3. **Entry.** The package's own `.desktop` file gives the program and the
   application's name.
4. **Layout.** `bin/`, `lib/` (every shared object not provided),
   `share/`, `etc/`, schemas compiled, the icon made into sprites, a
   `Launch` file with the environment the program needs (quirks for
   particular programs in `mkdebapp/quirks/`).

The application then starts through `!UnixGUI`'s launcher like a ported
one. Command-line Debian programs are not installed by the AppStore
("The AppStore installs desktop applications"), but any Debian arm64
program copied to the machine with its libraries runs.

### Windows: Wayland and Xwayland

Linux GUI programs are Wayland clients of the WaylandServer module
(`Sources/Desktop/WaylandServer`, SWI chunk &81E80). The module starts
the server program as a task of its own, restarts it at most five times a
minute, and gives the socket `/dev/shm/run/<uid>/wayland-0` to the
console's user alone; `*WaylandServer Start` sets
`PosixEnv$WAYLAND_DISPLAY`. X11 programs run through Xwayland
(`!UnixGUI.xwayland`; window management in `c/xwm`), with System V shared
memory for MIT-SHM (`sys_sysvshm.c`). Protocols and frames:
[Chapter 4](04-PortingLinuxSoftware.md) and [Chapter 1](01-ChoosingAPath.md).

### GPU

Mesa (`recipes/mesa`, 25.2.8) is in `!UnixGUI.lib` under Debian's
sonames and is used by Debian programs too (Debian's Mesa drivers are
skipped by `mkdebapp`). EGL picks vc4 on the Raspberry Pi (V3D module)
or panfrost on the Pinebook Pro (Panfrost module) by the render node's
driver name, with softpipe as the fallback.

### Audio

Linux programs play and record through SoundStream, mixed by SharedSound
with all other sound; nothing in the Linux path mixes, resamples or keeps
a volume of its own ([Volume 4](../4-FilingSystems-Devices/): [Sound](../4-FilingSystems-Devices/20-Sound.md)
and [SoundStream](../4-FilingSystems-Devices/21-SoundStream.md), for the architecture):

- **PulseAudio programs** (Firefox, Chromium, VLC, mpv, GStreamer's
  pulsesink, libcanberra, SDL's pulse driver): our `libpulse.so.0`,
  `libpulse-simple.so.0` and `libpulse-mainloop-glib.so.0` in
  `!UnixGUI.lib`, with no server (`Sources/Ports/recipes/libpulse`). A
  `pa_stream` is one SoundStream stream, named after the program; the
  server is reported as one sink.
- **SDL programs**: our `libSDL2-2.0.so.0` with the `riscos` audio driver.
- **PortAudio programs** and openal-soft's PortAudio backend: our
  `libportaudio.so.2`.
- **ALSA programs**: Debian's `libasound.so.2`, carried by the
  applications that need it, gets ALSA's default device as Debian's
  alsa-plugins `pulse` plugin on our libpulse (`Doc/Plans/LinuxBinaries`
  6.2): the launcher (`Sources/Ports/apps/UnixGUI/launch`, after `prepare`) appends
  `/opt/unixgui/share/alsa/riscos.conf` to `ALSA_CONFIG_PATH` (after the
  program's own `alsa.conf`, or Debian's in `!UnixGUI.share.alsa` for one that
  carries none) and sets `ALSA_PLUGIN_DIR` to `/opt/unixgui/lib/alsa-lib`.
  `riscos.conf` makes ALSA's `default` PCM and control Debian's alsa-plugins
  `pulse` plugins, unmodified, which talk to our `libpulse.so.0`: each PCM is
  one SoundStream stream mixed by SharedSound, its rate stepped there, and the
  control is the system mixer (SoundControl). ALSA adds no mixing, resampling
  or volume of its own (05/12/2026; packaged by `mkappsunix`).

### Limitations

- Static Linux programs have one thread (helper stage 1a).
- System calls CLib does not answer return ENOSYS; `*LinuxStatus` lists
  them per call number.
- `io_uring` is ENOSYS; programs fall back to `epoll`.
- No `/sys` beyond what ProcFS's `/proc/sys/kernel` gives; no udev, no
  systemd, no D-Bus session daemon (libnotify and libsecret are answered
  directly instead).
- No sandboxing namespaces: WebKitGTK's and Chromium's sandboxes are
  turned off by the launcher (`debcore.py`).
- x86 and x86-64 Linux binaries do not run; there is no x86 translator.

## Service calls

LinuxSubsystem handles only Service_ResourceFSStarting (to re-register
its ResourceFS files). WindowsSubsystem the same.

## SWI calls

### OS_Subsystem (SWI &8F)

New in RiscOS-64. Number allocated by RiscOS-64
(`Doc/Plans/Allocations`). Also in [Volume 1](../1-Kernel/).

Subsystems: modules that run another system's programs.

On entry: X0 = reason code. Other registers as below.

Interrupts: enabled. SAFE (runs without the RISC OS lock). Re-entrant
and SMP-safe: the kernel's subsystem table is under its own spinlock
(`Sources/Kernel/c/subsystem`).

Errors:

| Number | Name | errno | Message |
|--------|------|-------|---------|
| &516 | SubsystemBadReason | EINVAL | Bad OS_Subsystem call |
| &517 | SubsystemInUse | EBUSY | <name> is in use by <n> tasks |
| &518 | SubsystemName | EEXIST | There is a subsystem called <name> already |
| &519 | NoSubsystem | ENOEXEC | <file> is a Linux program, and Linux programs are turned off (LinuxSubsystem is not loaded) |
| &51A | SubsystemNotModule | EPERM | OS_Subsystem's registering reasons are for modules |
| &51B | SubsystemNone | ESRCH | There is no such subsystem |
| &51C | SubsystemCode | EINVAL | Bad code range, or too many |
| &51D | SubsystemBadBlock | EFAULT | Not a block that Resume can put back |

Source: `Sources/Kernel/SWIs` (swi &8F), `Sources/Kernel/c/subsystem`,
`Sources/Kernel/h/subsystem`.

#### OS_Subsystem 0: Register (modules only)

| | Register | Meaning |
|---|---|---|
| In | X1 | Pointer to the block, in the module's workspace: +0 name (16 bytes, NUL padded), +16 flags, +24 version (1), +32 system-call entry, +40 task-end entry or 0, +48 R12 for both, +56 helper's POSIX name (NUL terminated, up to 200 bytes) |
| Out | X0 | Handle |
| Out | X1 | Pointer to the kernel's table for subsystems (`h.subsystem`: task, copy in/out, user SP, per-task data...) |

The system-call entry is called at EL1, interrupts on, on the calling
thread, with X0 the exception frame (`x[31]`, `sp`, `elr`, `spsr`, `esr`,
`far`) and X1 and X12 the block's R12. It returns X0's new value, or
`SUBSYSTEM_FRAME_SET` (-1024) having set the frame itself. The block
must stay put until Deregister.

#### OS_Subsystem 1: Deregister (modules only)

In: X1 = handle. Refused (&517) while any task has the subsystem; a
module's finalisation should then fail so the module stays
(`linux_final`).

#### OS_Subsystem 2: Enumerate

| | Register | Meaning |
|---|---|---|
| In | X1 | 0 to start, or the last handle given |
| Out | X0 | Next handle, or 0 at the end |
| Out | X1 | Its name |
| Out | X2 | How many tasks have it |

#### OS_Subsystem 3: Read

In: X1 = task id, or 0 for the caller. Out: X0 = its subsystem's handle,
or 0 for native; X1 = its name, or "" for native.

#### OS_Subsystem 4: Next

Planned: the caller's next program offered to a subsystem first. Gives
SubsystemBadReason today.

#### OS_Subsystem 5: AddCode

| | Register | Meaning |
|---|---|---|
| In | X1 | Start of the range |
| In | X2 | End of the range (exclusive) |
| In | X3 | For a native task: the subsystem's handle |

In a task with a subsystem (a claimed program), `SVC #0` from the range
is a SWI. In a native task, the range is Linux code: `SVC #0` from it is
a system call for the subsystem named in X3, and the first AddCode gives
the task that subsystem. Ranges may not overlap; at most 1024 a task,
kept sorted and found by binary search on the SVC path. Refused from the
kernel (&51C). CLib's loader is the user.

#### OS_Subsystem 6: RemoveCode

In: X1 = start of a range AddCode gave.

#### OS_Subsystem 7: Resume

In: X1 = pointer to a block: X0 to X30, SP, PC, then PSTATE (only NZCV is
taken). The program carries on at PC with the block's registers;
floating-point registers are left as they are. For a subsystem's helper
at the end of a system call it answered at EL0.

### LinuxSubsystem_Attach (SWI &81F80)

New in RiscOS-64. SWI chunk &81F80 is RiscOS-64's own. Programs never
call it; the helper and `libc.so` do.

| | Register | Meaning |
|---|---|---|
| In | X0 | Address of the dispatcher's table: +0 magic &504C484C, +4 version (1 = a static program's helper, 2 = `libc.so` in a native task with Linux code), +8 dispatch entry, +16 restorer, +24 base, +32 end |
| Out | | All preserved |

Errors: &81F80 "Only a Linux task's helper may attach" (the caller's
subsystem is not "Linux"); &81F81 "Not LinuxSubsystem's helper" (bad
magic or version, or the table cannot be read).

May be called from a Linux task only. SMP-safe (`module-is-smp-safe`);
the table address is kept in the task's per-task subsystem data, so
tasks do not interfere. Source: `Sources/Linux/LinuxSubsystem/c/module`
(`attach`).

### LinuxSubsystem_SelfTest (SWI &81F81)

New in RiscOS-64.

| | Register | Meaning |
|---|---|---|
| Out | X0 | Number of checks that failed (0 = all passed) |

Checks that OS_Subsystem 2 lists "Linux", that the caller is native,
and runs `LinuxTest` (`test/linuxtest.c`, a static Linux program with no
C library, at &40_0000) through OS_Process 1, which must end with 0
after checking getpid, uname, clock_gettime, openat, write, mmap,
rt_sigaction and a handler's return, kill, clone as fork and wait4, all
with every register but X0 kept. Each result is logged as
"self-test: ok/FAILED: LinuxSubsystem: ...". Idempotent: the kernel's
`Sources/Kernel/c/testsubsystem` calls it at boot and from `*SelfTest`.

### LinuxSubsystem_Unanswered (SWI &81F82)

New in RiscOS-64.

| | Register | Meaning |
|---|---|---|
| In | X0 | The Linux system-call number that got ENOSYS |
| Out | | Preserved |

Counts the call and logs it once per task and number ("LinuxSubsystem:
task N asked for Linux system call n, which is not answered yet
(ENOSYS)"). Called by the helper. SMP-safe (spinlock-protected table of
32 task/number pairs, atomic counts).

## * Commands

### *LinuxStatus

New in RiscOS-64.

Syntax: `*LinuxStatus`

Shows the Linux programs running, and the Linux system calls asked for:
how often, most asked first, and those not answered yet.

### *LinuxTrace

New in RiscOS-64.

Syntax: `*LinuxTrace <task> on|off`

Writes each Linux system call the task makes, its number, first six
arguments and PC, to the log (the serial port). Up to 8 tasks may be
traced at once; a task's trace ends when it ends.

Source for both: `Sources/Linux/LinuxSubsystem/cmhg/LinuxSubsystemHdr`,
`c/module` (`status`, `trace`).

## Programmer notes

- A Debian program that fails: start it from a task window to see its
  output, look in its log (`$XDG_RUNTIME_DIR/<App>.log`), then run
  `*LinuxStatus` to see unanswered system calls.
- If a library it needs is missing, `mkdebapp` reports it; adding the
  package with `--with PKG` is the usual fix.
- Do not build our own software to rely on LinuxSubsystem: our ports are
  native CLib programs and never reach it.
- To make a binary run as a Linux program rather than a native one, link
  it as a normal Linux program would be (a build-id note is enough for a
  dynamic object to count as Linux-built).

## Related

- `Sources/Linux/LinuxSubsystem/ReadMe`, `Sources/Lib/CLib/ReadMe`,
  `Doc/Plans/LinuxBinaries`, `Doc/Plans/LinuxSubSystem` (plans; the code
  wins).
- [Chapter 6](06-WindowsSubsystem.md): Wine is a dynamic glibc program
  on this front door.
- [Volume 1](../1-Kernel/): OS_Process, OS_Signal, the ELF loader.
