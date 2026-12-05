# Chapter 2: The POSIX environment for native programs

## Introduction

Every native RiscOS-64 program links one C library, CLib. CLib is musl
1.2.6, unchanged, with its Linux system calls answered by SWIs, and the
RISC OS layer (`kernel.h`, `swis.h`, `filenames.h`, `filetypes.h`,
`appspace.h`, `oserror.h`, `osthread.h` and the OSLib-style headers)
beside it. A program can therefore be a RISC OS program, a POSIX
program, or both at once.

This chapter describes what POSIX gives a native program: how each call
reaches the kernel, how POSIX names map onto the one VFS, processes,
threads, signals, sockets, terminals, the environment and typed file
names, and how far the implementation conforms.

There is no RISC OS 5.30 equivalent: 5.30's SharedCLibrary is ISO C
only, and UnixLib (GCCSDK) is a library emulation on top of FileSwitch.
Here POSIX is a kernel service (`Doc/Interface/Programs`, "The rules").

## Overview

```mermaid
flowchart LR
    P[Native program] -->|"open, read, fork, pthread_create..."| M[musl 1.2.6]
    P -->|"_swix, _kernel_swi, oslib/*.h"| R[RISC OS layer: libriscos.a]
    M -->|"__riscos_syscall(n, ...)"| S["Syscall layer: riscos64/syscalls/src/riscos/sys_*.c"]
    S -->|SVC #0, number in X10| K[Kernel SWIs: OS_Descriptor, OS_Path, OS_Process, OS_Thread, OS_Futex, OS_Signal, OS_Clock, OS_VM, OS_MessageQueue]
    S -->|Socket_* SWIs| I[Internet module]
    R -->|SVC #0, number in X10| K
    R --> W[Wimp, FileSwitch and every other module]
```

The two libraries ruling (Andy, 16/11/2026): there are exactly two C
libraries in the tree. **KernelLib** (`Sources/Lib/KernelLib`) is for the
kernel, the HAL and modules: a freestanding subset of standard C and the
RISC OS interface, built as privileged code. **CLib**
(`Sources/Lib/CLib`) is for programs. CLib's RISC OS layer is compiled
from KernelLib's own RISC OS interface files, so there is one `kernel.h`
in the tree (`Sources/Lib/CLib/ReadMe`, "What is where").

## Technical details

### How a POSIX call becomes a SWI

musl's `arch/riscos64/syscall_arch.h` makes every system call a call of
`__riscos_syscall`, not an SVC: on RiscOS-64 an SVC is a SWI, with the
SWI number in X10 (`Doc/Interface/ABI`, "SWIs"). `__riscos_syscall`
(`Sources/Lib/CLib/riscos64/syscalls/src/riscos/syscall.c`) dispatches
by Linux's AArch64 system-call numbers to one file per family, and each
family issues SWIs through `swi.c`, which turns a returned error block
into `-errno` using a table that `Tools/swigen -e` makes from every SWI
definition's errno annotations. Any call not dispatched gives ENOSYS.

Everything in CLib is compiled `-ffixed-x18` (X18 is the platform's, and
for Wine the Windows TEB pointer) and `-mno-outline-atomics`
(`Sources/Lib/CLib/ReadMe`).

| Family (file) | Linux calls answered | Kernel service |
|---|---|---|
| Files (`sys_file.c`) | read, write, readv, writev, pread64, pwrite64, preadv(2), pwritev(2), lseek, close, dup, dup3, fcntl, fstat, newfstatat, statx, statfs, fstatfs, openat, ftruncate, truncate, fallocate, fsync, fdatasync, syncfs, sync, ioctl, pipe2, faccessat(2), fchmodat(2), fchownat, fchmod, fchown, utimensat, umask, flock, eventfd2, timerfd_create, timerfd_settime, timerfd_gettime, signalfd4, fadvise64, the xattr family, splice, tee, vmsplice | OS_Descriptor &87, OS_Path &88 |
| Directories (`sys_dir.c`) | getdents64, getcwd, chdir, fchdir, mkdirat, unlinkat, renameat, renameat2, linkat, symlinkat, readlinkat, mknodat | OS_Path &88, OS_Descriptor 19 |
| Memory (`sys_memory.c`) | mmap, munmap, mprotect, msync, madvise, brk, mlock, mlock2, munlock, mlockall, munlockall, memfd_create | OS_VM &86 |
| Threads (`sys_thread.c`, `clone.c`) | exit, set_tid_address, gettid, futex, sched_yield, sched_set/getscheduler, sched_set/getparam, sched_get_priority_max/min, sched_get/setaffinity, getcpu, prctl | OS_Thread &82, OS_Futex &83 |
| Signals (`sys_signal.c`) | rt_sigaction, rt_sigprocmask, rt_sigpending, rt_sigsuspend, rt_sigtimedwait, sigaltstack, rt_sigreturn, kill, tkill, tgkill, rt_sigqueueinfo | OS_Signal &84 |
| Time (`sys_time.c`) | clock_gettime, clock_getres, clock_settime, settimeofday, gettimeofday, clock_nanosleep, nanosleep, timer_create/settime/gettime/getoverrun/delete, setitimer, getitimer, times, getrusage | OS_Clock &85 |
| Tasks (`sys_process.c`) | exit_group, getpid, getppid, clone (fork), execve, wait4, waitid, setpgid, getpgid, getsid, setsid | OS_Process &81 |
| Sockets (`sys_socket.c`, `sys_unix.c`) | socket, socketpair, bind, listen, accept, accept4, connect, getsockname, getpeername, sendto, recvfrom, sendmsg, recvmsg, shutdown, setsockopt, getsockopt | Internet module (AF_INET, AF_INET6); OS_MessageQueue 6 to 17 (AF_UNIX) |
| Message queues (`sys_mqueue.c`) | mq_open, mq_unlink, mq_timedsend, mq_timedreceive, mq_notify, mq_getsetattr | OS_MessageQueue 0 to 5 |
| Waiting (`sys_poll.c`) | ppoll, pselect6, epoll_create1, epoll_ctl, epoll_pwait | OS_Descriptor 10 to 12, 28 |
| System (`sys_system.c`) | sysinfo, uname, the uid/gid family, getgroups, setgroups, prlimit64, getrlimit, setrlimit, getrandom | OS_Process 17, 20 to 22; OS_ReadSysInfo |
| System V shared memory (`sys_sysvshm.c`) | shmget, shmat, shmdt, shmctl (files in `/dev/shm`, for MIT-SHM) | OS_Path, OS_VM |

Note: the system-call table in `Sources/Lib/CLib/ReadMe` ("The system
calls") predates several of these and still lists as ENOSYS calls that
are now answered (fchdir, mknodat, waitid, socketpair, AF_UNIX sockets,
the real user and group ids, memfd_create, the xattr calls). The
dispatch in `syscall.c` above is the current truth.

### What POSIX is supported

In short: what musl 1.2.6 provides, on the calls above. That includes
C11 and C11 threads, POSIX threads (mutexes, condition variables,
read-write locks, barriers, spin locks, keys, once, cancellation,
priority scheduling with `_POSIX_PRIORITY_SCHEDULING` claimed), POSIX
semaphores (named, through `/dev/shm`), message queues, shared memory
(`shm_open`, System V `shm*`), real-time signals, timers, `fork`,
`posix_spawn`, `execve`, job control, pseudo-terminals, `poll`,
`select` and `epoll`, BSD sockets, `getaddrinfo` (name servers from
`Inet$Resolvers` when there is no `/etc/resolv.conf`,
`src/network/riscos64/resolvconf.c`), `dlopen` in dynamic programs, and
locales C and C.UTF-8.

Limits a programmer may meet:

- `sched_rr_get_interval`, `set_robust_list` and `get_robust_list`:
  ENOSYS (`sys_thread.c`).
- `adjtimex`, `clock_adjtime`: ENOSYS.
- `vfork` is `fork` (`src/process/riscos64/vfork.c`).
- `brk` gives no break: musl's allocator does not use it, and CLib's
  malloc is mimalloc 2.1.7 on `mmap` (`Sources/Lib/CLib/mimalloc/ReadMe`).
  `MALLOC=mallocng` builds musl's own instead.
- `mlock` and friends succeed and do nothing: nothing is paged out.
- Internet sockets' `sendmsg`/`recvmsg` take no control messages
  (EOPNOTSUPP, `sys_socket.c`). AF_UNIX sockets pass descriptors
  (SCM_RIGHTS) and SO_PEERCRED; not SCM_CREDENTIALS, MSG_PEEK,
  MSG_WAITALL or MSG_OOB (`sys_unix.c`).
- `strptime`'s `%s` and two-digit `%z` are not in musl 1.2.6.
- `PTHREAD_STACK_MIN` is 8192 (two pages); `RLIMIT_NOFILE` is soft 1024,
  hard 4096 (`Sources/Kernel/SWIs`, OS_Process 17).

### Files on the one VFS

The kernel has one VFS (`Sources/Kernel/c/vfscore`, `c/ospath`) under
both naming schemes. RISC OS names go through FileSwitch as on RISC OS
5.30; POSIX names go through OS_Path and OS_Descriptor. The same open
file is the same object either way: a file written through a descriptor
is read through FileSwitch.

**POSIX names** (`Sources/Kernel/SWIs`, OS_Path):

- Each mount is a directory of the root, `/FSNAME/DiscName`, for example
  `/ADFS/HardDisc/Apps` is `ADFS::HardDisc.$.Apps`. A filing system
  whose one disc has no name is `/FSNAME` alone, as `/Resources`.
- Within a part, `.` and `/` change places, as UnixLib has them:
  `/RAM/RamDisc0/notes.txt` is `RAM::RamDisc0.$.notes/txt`
  (`Sources/Lib/CLib/riscos64/h/filenames`).
- `.` and `..` are resolved as POSIX says; `/..` is `/`.
- Names at the root that are not mounts lead where the system variable
  `UnixFS$/<name>` says; the longest matching `UnixFS$/a/b` wins
  (`Sources/Kernel/c/ospath`). `!Unix.!Boot` sets `/usr`, `/lib`,
  `/etc`, `/var`, `/root`, `/usr/local`, `/bin`, `/sbin`;
  `!UnixGUI.!Boot` sets `/opt/unixgui`; `!Win.!Boot` sets `/opt/win`;
  the Dash module sets `/bin/sh`.
- `/tmp` leads to `<Wimp$ScrapDir>`. `/dev` holds `null`, `zero`,
  `random`, `urandom` and `shm` (RAMFS's `RAM::RamDisc0.$.shm` when RAMFS
  has made it, else `/tmp`). Modules may answer further `/dev` names
  (OS_Descriptor 31 DeviceName; for example the GPU drivers'
  `/dev/dri/renderD128`).
- `/proc` is the ProcFS module (`Sources/FileSys/ProcFS`), a POSIX-only
  mount ([Chapter 5](05-LinuxSubsystem.md)).

Helpers in the RISC OS layer convert between the two
(`Sources/Lib/CLib/riscos64/h/filenames`):

```c
int filename_to_riscos(const char *posix, char *buffer, size_t size, int *filetype);
int filename_to_posix(const char *riscos, char *buffer, size_t size);
```

and read or set types (`h/filetypes`): `filetype_read`, `filetype_set`,
`filetype_of_extension` (through MimeMap).

**Modes and RISC OS access** (`Doc/Interface/Programs`, "Files and I/O";
ruled by Andy, 28/09/2026). A driver is not made to keep POSIX
attributes. What can be derived honestly is derived: the mode from RISC
OS's access bits and back again; the x bits from the file type (&E1F is
0755-like; `chmod` with an x bit types a file &E1F, without one types an
&E1F file &FFD; `open` with `O_CREAT` and an x bit does the same); times
from the RISC OS timestamp. The owner is 0 where a disc keeps none, and
`chown` is refused with EPERM there rather than ignored. A driver that
keeps POSIX attributes (ADFS G) says so through the `have` word of
`vfs_attr_t`, and then mode, owner and links are exact. Links are an
optional driver feature (`VFS_DRIVER_LINKS`); a format without them
refuses `link` and `symlink` with EPERM. On a FAT card, file times keep
FAT's two-second resolution from 1980.

A library replaced while a program has it open is replaced by writing a
new file and renaming it over the old one: a file removed while open
stays readable until its last close (`Sources/Lib/CLib/ReadMe`, "Not
yet" section, which lists what is now done).

### Typed file names: `,xxx` and RISCOS_TYPE_SUFFIX

Since CLib c306be71 (27/11/2026), every CLib program takes a name ending
`,xxx` (three hex digits) as that file with RISC OS type &xxx, as
UnixLib does (`riscos64/syscalls/src/riscos/sys_types.c`):

- `open("foo,ffb", O_CREAT...)` makes or truncates `foo` and types it
  &FFB; `rename` to such a name types the file moved; every other call
  that takes a name finds `foo`, unless an object of the very name
  `foo,ffb` exists.
- Directories, `mkdir`, `mknod` and a symbolic link's own name keep the
  name as given; a directory listing gives `foo`.
- `RISCOS_TYPE_SUFFIX=0` (or `off`, `no`) in a program's environment
  turns this off for that program. `/usr/bin/git` is a launcher that
  sets it to 0 unless already set, so a checkout keeps names such as
  `!Run,feb` (`Sources/Ports/recipes/git/files/gitlaunch.c`).

### Processes

A program is a task (`Doc/Interface/Programs`, "Tasks"). POSIX's process
calls are OS_Process reasons:

| POSIX | OS_Process reason |
|-------|-------------------|
| `fork` (clone with SIGCHLD), `posix_spawn` | 11 Fork (copy-on-write) |
| `execve` | 1 Start "as the caller": the task keeps its id, as `*Chain` does. The POSIX name is made FileSwitch's (`/FS/Disc/a/b` to `FS::Disc.$.a.b`) |
| `wait4`, `waitid` | 2 Wait |
| `getpid`, `getppid` | 5 Identify |
| `setpgid`, `getpgid`, `getsid`, `setsid` | 7, 8, 8, 9 |
| `tcgetpgrp`, `tcsetpgrp` | 10 Foreground |
| `getrlimit`, `setrlimit`, `prlimit` | 17 Limits |
| `getuid` and the id family, `setgroups` | 20 ReadIds, 21 SetIds, 22 SetGroups |

User and group ids are real: they come from the Users module's accounts
through OS_Process 20 (`sys_system.c`). Where `/etc/passwd` or
`/etc/group` is missing, CLib supplies `root` and `nobody`
(`sys_users.c`).

### Threads: POSIX for ports, OS_Thread for native programs

Andy's rule (16/11/2026): **native applications and modules use
OS_Thread, OS_Futex and OS_Process directly, never pthreads; POSIX
threads are for ported software.**

For a native program the interface is `osthread.h`
(`Sources/Lib/CLib/riscos64/h/osthread`, `c/osthread`):

```c
_kernel_oserror *osthread_create(osthread_t *thread, const osthread_attr_t *attr,
                                 void (*entry)(void *), void *arg);
_kernel_oserror *osthread_join(osthread_t *thread);
_kernel_oserror *osthread_set_scheduling(uint32_t id, int policy, int priority, int cpu);
uint32_t osthread_self(void);
void osmutex_lock(osmutex_t *m);       void osmutex_unlock(osmutex_t *m);
bool oscond_wait(oscond_t *c, osmutex_t *m, int64_t ns);
void oscond_signal(oscond_t *c);       void oscond_broadcast(oscond_t *c);
```

`osthread_attr_t` gives the policy (`OSTHREAD_TIMESHARED`,
`OSTHREAD_FIFO`, `OSTHREAD_RR`), priority (0 to 2 time-shared, 1 to 32
real-time), CPU (-1 any), stack size (default 64 KB), detached, a name
for `*Threads`, and optionally the stack itself.

**Important restriction.** A thread made by `osthread_create` is the
kernel's, not musl's. It shares its creator's thread pointer (so `errno`
is its creator's), and musl does not know there is a second thread, so
it takes none of the locks that make `malloc`, `free` and stdio
thread-safe. Code on such a thread may call SWIs, the string and memory
functions, and `osthread.h`; memory it needs is handed to it or comes
from OS_VM, never from `malloc` (`h/osthread`, head comment). Examples:
`Sources/Networking/WiFi/c/app` (a scanner thread),
`Sources/SystemRes/DesktopBoot/Configure/c/boardsetup` (a copying
thread).

For ported code, POSIX threads are musl's on the kernel's threads
(`src/thread/riscos64/clone.c`): a thread is OS_Thread 0, detached, with
its own stack and TLS pointer (TPIDR_EL0); `pthread_join` waits on the
word Linux's kernel would clear (`CLONE_CHILD_CLEARTID`), which
`__riscos_thread_end` clears and wakes with OS_Futex 1 before OS_Thread
1. Cancellation works through `__riscos_swi_cp`, a cancellation-point
SWI window the SIGCANCEL handler recognises (`pthread_cancel.c`).
`__libc_single_threaded` is cleared as the second thread is made.

The futex mapping: FUTEX_WAIT and WAIT_BITSET (all bits) are OS_Futex 0;
WAKE 1; REQUEUE and CMP_REQUEUE 2; LOCK_PI and TRYLOCK_PI 3; UNLOCK_PI 4;
&100 is added unless FUTEX_PRIVATE (shared futexes, between tasks in a
shared mapping). Scheduling: SCHED_FIFO and SCHED_RR priorities 1 to 32
through OS_Thread 9/10/13; real-time threads may take at most 95 of each
CPU's 100 ticks a second while a time-shared thread waits there
(`Sources/Kernel/SWIs`, OS_Thread).

### Signals

Signals are Linux-shaped (ruling of 27/09/2026): numbered 1 to 64 as on
Linux, 32 and up real-time and queued with their values; `sigaction`,
`siginfo_t`, `stack_t` and the handler's frame are Linux's AArch64
layouts, so musl needs no translation (`Sources/Kernel/SWIs`, OS_Signal
&84). The restorer is `src/signal/riscos64/restore.s`, which calls
OS_Signal 7. An alternate stack must be at least 5120 bytes.

RISC OS events keep their RISC OS meaning by default
(`Doc/Interface/Programs`, "How RISC OS's own events arrive as signals"):

- **Escape** is SIGINT to the foreground group only for a task that asked
  (OS_Signal 8) or has its own SIGINT action; SIGINT's default ends the
  task with the error "Escape" (&11). For any other task Escape is the
  escape condition, as on RISC OS 5.30.
- `*Kill` is SIGTERM and `*Kill -Force` is SIGKILL. A program with its
  own error handler gets "Stopped by *Kill" there.
- A fault is SIGSEGV, SIGBUS, SIGILL, SIGFPE or SIGTRAP only if the
  thread has a handler and does not block it; otherwise it goes to the
  RISC OS error handler as before.
- A keyboard read from outside the foreground group is SIGTTIN; a write
  to a pipe with no reader is SIGPIPE; a child's end, stop or continue is
  SIGCHLD.

### Sockets

- **AF_INET and AF_INET6** sockets are the Internet module's
  (`Sources/Networking/Internet`, RISC OS 5.30's interface), attached to
  the task's descriptor table as the lowest free descriptor (OS_Descriptor
  25 Attach), so `dup`, `fork`, close-on-exec, `poll` and `select` are
  the kernel's (`sys_socket.c`). Options, levels and message flags are
  translated to the module's 4.4BSD values and its errors to Linux's.
  See [Volume 5](../5-Networking/).
- **AF_UNIX** sockets are the kernel's own (OS_MessageQueue 6 to 17):
  stream, datagram and seqpacket; bound to a path (a socket node on a
  disc that holds them: RAMFS and ADFS G) or to a Linux abstract name
  (`sys_unix.c`). The WaylandServer's socket is one.
- `poll`, `select` and `epoll` wait on sockets, pipes, files, the
  terminal, eventfds, timerfds and signalfds together in one kernel
  wait; the Internet module is a descriptor source to the kernel's event
  queues (OS_Descriptor 20 and 21). A wait ends for a signal, a kill, a
  cancellation and Escape.

### The terminal, pseudo-terminals and TaskWindow

Descriptors 0, 1 and 2 are the terminal when a task starts with none
(`Doc/Interface/Programs`). `termios` (TCGETS, TCSETS*), the window size
(TIOCGWINSZ, TIOCSWINSZ) and `isatty` are OS_Descriptor 16 and 8; the
foreground group is OS_Process 10. `openpty` is OS_Descriptor 18
PtyCreate; OS_Terminal 16 Hand puts a program family's standard input
and output onto a new terminal.

In the desktop, a task window is a terminal: the TaskWindow module
(`Sources/Desktop/TaskWindow`) runs a program (`c/taskwin`) that gives
the command a pseudo-terminal. A configured task window can be an ANSI
terminal (`c/vt`: the part of ECMA-48 and xterm that ncurses'
`xterm-256color` uses: cursor addressing, scroll regions, SGR colours
including 256 and direct colour, the alternate screen), and then sets
`TERM` to the configured name; otherwise it is the RISC OS kind and
`TERM=dumb` (`c/taskwin` line 187). Resizing the window resizes the
terminal and the kernel sends SIGWINCH (`c/term`).

`/bin/sh` is the Dash module's dash 0.5.13.6 in ResourceFS
(`Sources/Utilities/Dash`), so `system()`, `popen()`, `#!/bin/sh` scripts
and `posix_spawn` of a shell work with or without `!Unix`. `*Sh` runs it.

### The environment and PosixEnv$

A task started with no environment (from the `*` prompt, the Filer or
`Wimp_StartTask`) is given one built from system variables
(`Sources/Kernel/c/environment`, `default_environment`):

- every `PosixEnv$<NAME>` as `NAME=value` (expanded), followed by
  `PosixPath$<NAME>`'s directories if that is set too;
- every `PosixPath$<NAME>` without a `PosixEnv$<NAME>` as `NAME=` its
  directories by their POSIX names, separated by `:`;
- defaults for any of these not given: `PATH` = `/usr/local/bin`,
  `/usr/bin`, `/bin`, then `Run$Path`'s directories, then
  `PosixPath$PATH`'s; `HOME=/`; `TMPDIR=/tmp`; `SHELL=/bin/sh`.

`!Unix.!Boot` sets `PosixEnv$HOME` (`/root` until a user logs in),
`PosixEnv$LANG` (`C.UTF-8`) and, through `!UnixSetup`, `PosixEnv$TZ`.
The Users module sets each account's own at log-in. The WaylandServer
sets `PosixEnv$WAYLAND_DISPLAY` when it starts.

`getenv` reads `environ` first, as musl's does; for a name with a `$`
in it that `environ` lacks (`Choices$Write`, `Wimp$ScrapDir`,
`<App>$Dir`) it then reads the system variable as it is at that moment,
as RISC OS 5.30's C library does
(`riscos64/syscalls/src/env/riscos64/getenv.c`). A plain POSIX name is
never read from the system variables, so `unsetenv` and `clearenv` keep
their meaning.

### Memory and pointers to RISC OS

malloc's memory comes from `mmap`, in the task's private range above
4 GB. Many RISC OS blocks hold addresses as 32-bit words (indirected icon
text, window titles, menu items, template workspace). Memory such a word
points to must come from `appspace_malloc` and friends
(`Sources/Lib/CLib/riscos64/h/appspace`: an OS_Heap in application
space below 4 GB) or be static data (programs are linked at &8000). See
[Chapter 3](03-SDK.md).

### Conformance

- **musl's libc-test** (`Sources/Lib/CLib/test/posix/libctest.sh`, 54
  functional tests): 52 of 54 passed on the board on 07/11/2026. The two
  failures are musl 1.2.6's own `strptime` (no `%s`, no two-digit `%z`)
  and `utime` on a FAT card, which keeps one time to two seconds from
  1980 (`Sources/Lib/CLib/ReadMe`, "Tests").
- **CLib's own tests** (`Sources/Lib/CLib/test/posix/t_*.c`, each with
  an `.expected` file): stdio, malloc, maths, printf, setjmp, dirent,
  pthreads, time and interval timers, sockets, poll/select/epoll mixes,
  statvfs, creds, controlling terminal, job control, locks, realpath,
  signals across threads, typed names, AF_UNIX, users.
- **The Open POSIX Test Suite** (LTP 20260930,
  `testcases/open_posix_testsuite`), run on the board with the harness
  in `Tools/posix` (`build.sh`, `run.sh`, `posixrun.c`, `summary.py`):
  on the kint11 kernel (17/11/2026), 1664 of 1772 passed (C tests 1528
  of 1636, shell tests 136 of 136). The results are kept outside the
  tree, in the coordinator's report `.sdd/DesktopPort/reports/tfull-report.md`;
  no copy is in `Doc`. The areas still weakest at that date were message
  queues (`mq_*`), `sem_open`-related cases, some `sched_*` cases
  (process-contention scope is not supported) and asynchronous I/O after
  `pread`/`pwrite` became real. Re-run the harness for current figures.

## SWI calls

This chapter defines no SWIs. The kernel SWIs it uses are in
[Volume 1](../1-Kernel/); the reason each POSIX call uses is in the
tables above.

## Programmer notes

- Mix freely: a Wimp program may use `open`/`read` on a POSIX name and
  `OS_File` on a RISC OS name for the same file.
- Use `filename_to_riscos` before handing a POSIX name to a SWI, and
  `filename_to_posix` before handing a RISC OS name (from a
  `Message_DataLoad`, say) to POSIX code.
- Remember the 64-bit `-1`: a 32-bit `int -1` passed through `_swix` for
  a 64-bit parameter arrives as &00000000FFFFFFFF (`Doc/Interface/ABI`).
- A native program that wants worker threads uses `osthread.h`, and its
  workers must not call `malloc` or stdio.
- To have Escape arrive as SIGINT, install a SIGINT handler; otherwise
  Escape behaves as on RISC OS 5.30.
- Programs started by double-click get the `PosixEnv$` environment; set
  `PosixEnv$FOO` in a `!Boot` file to give every program `FOO`.

## Related

- `Doc/Interface/Programs`: the program interface in full.
- [Volume 1: Kernel](../1-Kernel/): OS_Process, OS_Thread, OS_Futex,
  OS_Signal, OS_Clock, OS_VM, OS_Descriptor, OS_Path, OS_MessageQueue.
- [Volume 4: POSIX files](../4-FilingSystems-Devices/03-POSIX-Files.md) and
  [the VFS](../4-FilingSystems-Devices/01-VFS.md).
- [Chapter 3](03-SDK.md): building against CLib.
- [Chapter 5](05-LinuxSubsystem.md): the same translation serving Linux
  binaries.
