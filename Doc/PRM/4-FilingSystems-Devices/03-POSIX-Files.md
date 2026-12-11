# POSIX files: OS_Path and OS_Descriptor

**New in RiscOS-64.**

## Introduction

POSIX programs reach the same VFS as RISC OS programs, through two
kernel SWIs:

- **OS_Path (&88)**: POSIX names. Opening, describing, making,
  removing, links, permissions, times, extended attributes.
- **OS_Descriptor (&87)**: a task's file descriptors. Read, write,
  seek, close and duplicate, plus pipes, event queues (epoll), timers,
  signals, event counters, pseudo-terminals and module-provided
  handles such as sockets.

Both sit beside FileSwitch on the one VFS. A file written through one
is read through the other. The C library (CLib, musl plus RiscOS-64's
layer) builds `open`, `stat`, `statx`, `link`, `getxattr`, `epoll` and
the rest on these SWIs. Programs normally use CLib and never issue the
SWIs directly. How Linux binaries reach these services is covered in
Volume 6 (POSIX, Linux and Windows).

Sources: `Sources/Kernel/SWIs` (`swi &87 Descriptor`, `swi &88 Path`),
`Sources/Kernel/c/ospath`, `c/osdescriptor`, `c/vfscore`, `c/pipe`,
`c/epoll`, `c/fifo`, `c/filelocks`, `c/pty`; CLib
`Sources/Lib/CLib/riscos64/syscalls/src/riscos/sys_file.c`.

## Overview

### The name space

- The root `/` has one directory per mount, `/FSNAME/DiscName`, for
  example `/RAM/RamDisc0`. A filing system whose single disc has no
  name is `/FSNAME` alone (`/Resources`, `/proc`).
- A name that does not start with `/` starts from the task's current
  directory (OS_Path 5).
- `.` and `..` behave as POSIX says, and `/..` is `/`. A name relative
  to a directory descriptor cannot climb above that directory.
- There are three special names at the root:
  - `/tmp` leads, like a symbolic link, to `<Wimp$ScrapDir>`. Outside
    the desktop it is RAMFS's POSIX-only tmpfs.
  - `/dev` holds `null`, `zero`, `random`, `urandom` (keyed from
    `HAL_Random`; &4BE if there is no key), `shm` (to
    `RAM::RamDisc0.$.shm`, or `/tmp`), `ptmx`, `pts/n`, and names that
    modules register (OS_Descriptor 31), such as `/dev/dri/renderD128`.
  - Any other root name that is not a mount maps to `<UnixFS$/name>`,
    as UnixLib does (OS_Path 17). For example `/bin` is
    `<UnixFS$/bin>`. Volume 6 describes the Unix tree.
- A mount of the same name takes precedence over these special names.
- RISC OS's `/FSNAME/DiscName/...` form is the canonical name. `exec`
  turns it back into FileSwitch's form to start a program.

### Modes and RISC OS access

A disc holds **both** descriptions only on **ADFS G**. On every other
format the kernel **derives** the POSIX half from RISC OS's, and says
so (the `have` bits; see [The VFS core](01-VFS.md)):

| POSIX field | Derived from (non-G formats) |
|---|---|
| mode r/w bits | the RISC OS access bits (owner R/W, public R/W) |
| x bits | the file type: a file typed `&E1F` (ELF) may be run, nothing else |
| uid, gid | 0 (the format has nowhere to keep an owner) |
| links | 1 |
| mtime, ctime, atime | the RISC OS timestamp. 0 for directories and for files whose load/exec are addresses (the VFS will not invent a time) |
| btime | never derived; absent |

Setting values (OS_Path 14, 15 and 16):

- **ChangeMode** sets both halves: the RISC OS access bits always, and
  the mode itself where the format holds one. Setting an x bit types
  the file `&E1F`. Clearing every x bit on an `&E1F` file types it
  `&FFD`.
- **ChangeOwner** gives &532 (EPERM) on a format with nowhere to keep
  an owner. ADFS G is the only one that has.
- **SetTimes** also moves RISC OS's timestamp to the written time.
  Every format keeps that timestamp, and it is what `*Info` shows.

### Permissions

Checked by the caller's **effective** ids, from the mode and owner as
Stat gives them:

- Search permission on each directory the name passes through.
- Open checks the `O_ACCMODE` and `O_TRUNC` flags.
- Making or removing a name needs write permission on the directory.
  In a sticky directory only the object's owner or the directory's
  owner may remove it (&46D).
- ChangeMode and SetTimes need the owner.
- ChangeOwner needs root.
- Root has the owner's bits enforced, and may run anything that anyone
  may run.

### Creation time (statx)

OS_Path 1 and 7 (Stat, StatAt) set bit 0 of the word at +108 when +112
holds the creation time: 8 bytes of seconds since 1970, then 8 bytes
of nanoseconds. CLib's `statx` copies this into `stx_btime` and sets
`STATX_BTIME` in `stx_mask` only when it is present, as Linux does
(`sys_file.c`, from line 141). RISC OS programs read the same time
through OS_FSControl 64 ([FileSwitch](02-FileSwitch.md)).

Formats that record creation time (from the Stat note in
`Sources/Kernel/SWIs`):

- ADFS G
- FAT
- NTFS
- RAMFS
- SMB shares

### Hard and symbolic links

- **Hard links.** Formats with `VFS_DRIVER_LINKS` support them: ADFS G
  and RAMFS (including tmpfs). Directories cannot have hard links, so
  that directories stay a tree. The object goes when its last name has
  gone and nothing has it open.
- **Symbolic links.** The same formats support them. The target may be
  up to 255 characters and need not exist. A relative target is
  followed from the link's own directory. A name may pass through at
  most 8 links before &44C (ELOOP).
- A format without links gives &449 (EPERM).
- FileSwitch never shows a link itself; it shows what the link leads
  to.

### Extended attributes

- Kept only by ADFS G (`VFS_DRIVER_XATTRS`). Every other format gives
  &495 (ENOTSUP).
- Names begin `user.`, `trusted.` or `security.` and are 1-255 bytes.
  Values may be up to 65536 bytes.
- `user.` attributes are for files and directories only (&49B). They
  need read permission to get and write permission to set.
- `trusted.` attributes are root's. To anyone else they appear absent.
- `security.` attributes may be read by anyone and set only by root.

### FIFOs and sockets

- FIFOs are made by OS_Path 19 (MakeNode) on formats with
  `VFS_DRIVER_FIFOS`. That is RAMFS only.
- Opening a FIFO gives a pipe that the kernel keeps for as long as the
  FIFO is open. `O_RDONLY` waits for a writer and `O_WRONLY` waits for
  a reader. With `O_NONBLOCK` and no reader, the open gives &4AC.
- An AF_UNIX `bind` makes a socket node, also on RAMFS.

### Byte-range locks

OS_Descriptor 5's `fcntl` locks (F_GETLK, F_SETLK, F_SETLKW), and
`flock` through reason 7, are advisory. They share one table with
file servers' locks (`OS_VFS 59`, `Kernel/c/filelocks`). So a client
of SMB, NFS or ShareFS and a local program block each other.

## SWI calls

Registers are X0-X7 for native callers. Both SWIs are for **programs**:
a module's call gives &4B3 or &4C3. The exceptions are OS_Descriptor
reasons 20, 21, 27 and 31, which are for modules only (&4DF otherwise).
Both SWIs are SMP-safe, run without the RISC OS lock, and may be
called from any thread of the task. Reasons that wait (Read and Write
on pipes, PollWait, Poll) are cancellation points, and a signal ends
the wait (&459 EINTR).

### OS_Path (&88)

Errors used by OS_Path, each with its errno:

| Number | Name | errno | Meaning |
|---|---|---|---|
| &4B0 | NotFound | ENOENT | Name not found |
| &4B1 | NotDirectory | ENOTDIR | That is not a directory |
| &4B2 | BadName | EINVAL | Not a name this kernel knows |
| &4B3 | NotProgram | EPERM | OS_Path is for programs |
| &4B4 | Exists | EEXIST | That name is taken |
| &4B5 | BadReason | EINVAL | Bad OS_Path call |
| &4B6 | IsDirectory | EISDIR | That is a directory |
| &44D | IsLink | ELOOP | That is a symbolic link |
| &46D | NotPermitted | EPERM | Only root may do that |
| &46E | AccessDenied | EACCES | Permission denied |
| &44C | TooManyLinks | ELOOP | Too many symbolic links |
| &449 | NoLinks | EPERM | The format has no links |
| &532 | NoOwners | EPERM | This disc has nowhere to keep an owner |
| &44A | NotLink | EINVAL | That is not a symbolic link |
| &4B7 | LinkLong | ENAMETOOLONG | A link target is at most 255 characters |
| &44B | LinkDirectory | EPERM | A directory takes only one name |
| &4BD | Device | EPERM | That is a device |
| &4BE | NoRandom | EIO | No source of random numbers |
| &4BF | NoFIFOs | EPERM | The format cannot hold FIFOs |
| &4AB | NodeKind | EPERM | Only FIFOs and files are made by MakeNode |
| &4AC | FIFONoReader | ENXIO | Nothing is reading that FIFO |
| &4AD | IsFIFO | ENOTSUP | Only a POSIX program can open a FIFO |
| &495 | NoXAttrs | ENOTSUP | The format has no extended attributes |
| &496 | NoXAttr | ENODATA | No extended attribute of that name |
| &497 | XAttrRange | ERANGE | The buffer is too small |
| &498 | XAttrBig | E2BIG | A value is at most 65536 bytes |
| &499 | XAttrFull | ENOSPC | No room for more attributes on that object |
| &49A | XAttrName | ERANGE | A name is 1 to 255 characters |
| &49B | XAttrKind | EPERM | Only files and directories take `user.` attributes |
| &49C | XAttrSpace | ENOTSUP | Names must start `user.`, `trusted.` or `security.` |
| &49D | XAttrExists | EEXIST | That attribute is there already |

In the reasons below, "dir" means a directory descriptor to start a
relative name from, or -1 for the current directory. AT_SYMLINK_NOFOLLOW
is `&100`.

| R0 | Name | Entry | Exit | POSIX |
|---|---|---|---|---|
| 0 | Open | R1 name, R2 flags (O_RDONLY 0, O_WRONLY 1, O_RDWR 2, O_CREAT &40, O_EXCL &80, O_TRUNC &200, O_APPEND &400, O_DIRECTORY &4000, O_NOFOLLOW &8000, O_CLOEXEC &80000), R3 mode for a new file | R0 descriptor | open |
| 1 | Stat | R1 name, R2 128-byte block | | stat |
| 2 | MakeDirectory | R1 name, R2 mode | | mkdir |
| 3 | Remove | R1 name | | unlink, rmdir |
| 4 | Rename | R1 old, R2 new | | rename |
| 5 | CurrentDirectory | R1 0 read, 1 set, 2 set from descriptor; R2 buffer, name or descriptor; R3 buffer size | | getcwd, chdir, fchdir |
| 6 | OpenAt | as 0, R6 dir | R0 descriptor | openat |
| 7 | StatAt | R1 name, R2 block, R6 dir, R7 AT_SYMLINK_NOFOLLOW | | fstatat, lstat |
| 8 | MakeDirectoryAt | R1, R2, R6 dir | | mkdirat |
| 9 | RemoveAt | R1, R6 dir | | unlinkat |
| 10 | RenameAt | R1, R2, R6 and R7 dirs | | renameat. Replaces a taken name atomically under the names lock: a directory replaces only an empty directory, a file only a file. |
| 11 | Link | R1 existing (not followed), R2 new, R6 and R7 dirs | | link, linkat |
| 12 | SymbolicLink | R1 target, R2 link name, R7 dir | | symlink, symlinkat |
| 13 | ReadLink | R1 link (not followed), R2 buffer, R3 size, R6 dir | R0 bytes (not zero-terminated) | readlink |
| 14 | ChangeMode | R1 name or 0 for descriptor R6, R2 mode bits, R6 dir/descriptor, R7 NOFOLLOW | | chmod, fchmod, fchmodat |
| 15 | ChangeOwner | R1 name or 0, R2 uid or &FFFFFFFF, R3 gid or &FFFFFFFF, R6, R7 | | chown family |
| 16 | SetTimes | R1 name or 0, R2 two timespecs (atime, mtime) or 0 for now, R6, R7. Nanoseconds &3FFFFFFF is UTIME_NOW; &3FFFFFFE is UTIME_OMIT. | | utimensat, futimens |
| 17 | Canonical | R1 name, R2 buffer, R3 size | | realpath (the object must exist) |
| 18 | Access | R1 name, R2 R_OK 4, W_OK 2, X_OK 1, F_OK 0; R6 dir; R7 NOFOLLOW, AT_EACCESS &200 | error &46E if denied | access, faccessat |
| 19 | MakeNode | R1 name, R2 mode (S_IFIFO &1000 or S_IFREG &8000 or 0, plus permission bits), R3 device (unused), R6 dir | | mknod, mkfifo |
| 20 | GetXAttr | R1 name or 0, R2 attribute name, R3 buffer, R4 size (0 asks the length), R6, R7 | R0 length | getxattr family |
| 21 | SetXAttr | R1 name or 0, R2 attribute name, R3 value, R4 length, R5 XATTR_CREATE 1 / XATTR_REPLACE 2, R6, R7 | | setxattr family |
| 22 | ListXAttr | R1 name or 0, R2 buffer, R3 size (0 asks the length), R6, R7 | R0 length | listxattr family |
| 23 | RemoveXAttr | R1 name or 0, R2 attribute name, R6, R7 | | removexattr family |
| 24 | FileMask | R1 new mask (bits 0-8) or -1 to read | R0 old mask | umask (default 022; inherited by fork and exec) |
| 25 | Space | R1 name or 0, R2 64-byte block, R6 dir/descriptor | | statfs, fstatfs |

**Stat block** (128 bytes, reasons 1 and 7, and OS_Descriptor 6):

| Offset | Size | Field |
|---|---|---|
| +0 | 4 | mode |
| +4 | 4 | links |
| +8 | 8 | size |
| +16 | 12 | RISC OS load, exec, access |
| +32 | 8 | uid, gid |
| +40 | 48 | atime, mtime, ctime: each 8 bytes of seconds since 1970 then 8 bytes of nanoseconds |
| +88 | 8 | ino (st_ino) |
| +96 | 8 | disc identity (st_dev) |
| +104 | 4 | st_rdev |
| +108 | 4 | flags: bit 0 set if +112 is valid |
| +112 | 16 | btime: seconds then nanoseconds |

**Space block** (64 bytes, reason 25):

| Offset | Field |
|---|---|
| +0 | free bytes |
| +8 | size |
| +16 | `VFS_MOUNT_` flags (1 read only, `&20000000` nosuid) |
| +20 | filing system number |
| +24 | sector size (0 for none) |
| +28 | bit 0: space known; bit 1: on a disc |
| +32 | filing system name (16 bytes) |
| +48 | st_dev |
| +56 | 0 |

### OS_Descriptor (&87)

Errors used by OS_Descriptor:

| Number | Name | errno | Meaning |
|---|---|---|---|
| &4C0 | BadDescriptor | EBADF | There is no such descriptor |
| &490 | BadOffset | EINVAL | Position before the start of the file |
| &491 | TooLarge | EFBIG | A file is at most 2^63 bytes |
| &493 | NotWritable | EINVAL | Not open for writing |
| &494 | NoSync | EINVAL | Nothing to write back |
| &4C1 | NoDescriptors | EBADF | This task has no descriptors |
| &4C2 | TooMany | EMFILE | As many descriptors open as the task may have |
| &4C3 | NotProgram | EPERM | OS_Descriptor is for programs |
| &4C4 | NoSeek | ESPIPE | Only a file can be seeked |
| &4C5 | BadReason | EINVAL | Bad OS_Descriptor call |
| &4C6 | PipeEmpty | EAGAIN | Nothing to read yet |
| &4C7 | PipeNoReader | EPIPE | Nothing is reading that pipe |
| &4C8 | PipeFull | EAGAIN | No room in that pipe yet |
| &4C9 | NotQueue | EINVAL | Not an event queue |
| &4CA | InQueue | EEXIST | Already in the queue |
| &4CB | NotInQueue | ENOENT | Not in the queue |
| &4CC | QueueFull | ENOSPC | The queue holds as many as it may |
| &4CD | ReadOnly | EINVAL | That descriptor is only read |
| &4CE | NotTimer | EINVAL | Not a timer |
| &4CF | NotTerminal | ENOTTY | Not a terminal |
| &4D0 | EventFull | EAGAIN | No room in that counter yet |
| &4D1 | EventValue | EINVAL | A counter is not added to by all ones |
| &4D2 | NoTerminal | ENOSPC | No room for another terminal |
| &4D3 | DirSmall | EINVAL | Buffer too small for the next entry |
| &4D6 | SourceThere | EEXIST | Another source answers for those descriptors |
| &4D7 | SourceFull | ENOSPC | No room for another source |
| &4DA | SourceNotThere | ENOENT | No source answers for that descriptor |
| &4DC | Locked | EAGAIN | Part of the file is locked by another task |
| &4DD | BadLock | EINVAL | Only a file's bytes can be locked |
| &4DE | LockMode | EBADF | Not open for that lock |
| &4DF | NotPriv | EPERM | Reasons 20, 21, 27 and 31 are for modules |
| &4EA | Reserved | EBUSY | That descriptor is being opened |
| &4EC | NotSource | ENOTSOCK | Not a module's handle |
| &4ED | IsSource | EINVAL | That descriptor is a module's handle |
| &4EE | SourceClosed | EBADF | The handle has been closed |
| &4AE | NotHanded | ESRCH | That task's output is not the console's |
| &4AF | NotClaimable | ENXIO | Terminal not handed over, or already claimed |
| &49E | NoTTY | ENXIO | This task has no terminal |
| &49F | TermNotYours | EPERM | That terminal is another session's |
| &46C | NotForeground | EIO | Only the foreground reads the keyboard |
| &459 | Interrupted | EINTR | Interrupted |
| &184 | NoSpace | ENOMEM | Not enough memory for a pipe |

Descriptor allocation:

- Descriptors are small numbers in a per-task table, and the lowest
  free one is always given.
- 0, 1 and 2 are the terminal when a task starts.
- A task may have up to its soft `RLIMIT_NOFILE` open (`OS_Process &11`).
  This is 1024 at first, and the table grows as it fills.

| R0 | Name | Entry | Exit | POSIX |
|---|---|---|---|---|
| 0 | Read | R1 fd, R2 buffer, R3 max | R0 bytes (0 at end) | read |
| 1 | Write | R1 fd, R2 data, R3 length | R0 bytes | write |
| 2 | Seek | R1 fd, R2 offset, R3 whence (0, 1, 2) | R0 new position | lseek |
| 3 | Close | R1 fd | | close |
| 4 | Duplicate | R1 fd, R2 target or -1 for lowest, R3 minimum (for -1) | R0 new fd | dup, dup2, F_DUPFD |
| 5 | Control | R1 fd, R2 what (0/1 read/set close-on-exec; 2 open flags; 3 F_GETLK; 4 F_SETLK; 5 F_SETLKW; 6 set O_APPEND &400 / O_NONBLOCK &800; 7 flock with R3 LOCK_SH 1, LOCK_EX 2, LOCK_UN 8, LOCK_NB 4), R3 value or struct flock* | R0 result; R1 kind for R2 = 2 (1 file, 2 terminal, 3 pipe, 4 queue, 5 timer, 6 signals, 7 event counter, 8 pty far end, 9 device, 10 message queue ...) | fcntl, flock |
| 6 | Stat | R1 fd, R2 128-byte block (as OS_Path 1) | | fstat |
| 7 | Truncate | R1 fd (open for writing), R2 size | | ftruncate |
| 8 | IsTerminal | R1 fd | R0 1 if a terminal | isatty |
| 9 | Pipe | R1 two-word array (read end, write end), R2 O_NONBLOCK / O_CLOEXEC | | pipe2 |
| 10 | PollCreate | R1 O_CLOEXEC | R0 fd | epoll_create1 |
| 11 | PollControl | R1 queue, R2 0 add, 1 change, 2 remove, 3 add many; R3 fd or records; R4 events (EPOLLIN 1, EPOLLOUT 4) or count; R5 user value | R0 added (for 3) | epoll_ctl |
| 12 | PollWait | R1 queue, R2 event array (16 bytes each), R3 max, R4 timeout in ns (-1 forever) | R0 count | epoll_wait |
| 13 | TimerCreate | R1 clock (0, 1, 7), R2 flags | R0 fd | timerfd_create |
| 14 | TimerSet | R1 fd, R2 first expiry in ns from now (0 disarms), R3 interval | | timerfd_settime |
| 15 | SignalCreate | R1 signal mask, R2 flags | R0 fd | signalfd |
| 16 | TerminalControl | R1 fd, R2 0-8 (modes, window, job control), R3 termios (36 bytes) / winsize (8) / value | R0 group or session | tcgetattr etc. |
| 17 | EventCreate | R1 initial value, R2 EFD_SEMAPHORE 1 / O_NONBLOCK / O_CLOEXEC | R0 fd | eventfd |
| 18 | PtyCreate | R1 two words (far end, terminal), R2 flags | R0 terminal id | openpty |
| 19 | ReadDirectory | R1 directory fd, R2 buffer, R3 size | R0 bytes of `linux_dirent64` | getdents64 |
| 20 | Source | modules: register a handle source (R2 count, R3 ready(), R4 workspace, R5 release(), R6 SWI chunk, R7 rw() or 0) or withdraw it | R0 source id | |
| 21 | Changed | modules: a source's readiness changed | | |
| 22 | ReadAt | R1 fd, R2 buffer, R3 max, R4 position | R0 bytes | pread |
| 23 | WriteAt | R1 fd, R2 data, R3 length, R4 position | R0 bytes | pwrite |
| 24 | Sync | R1 fd, or -1 for every disc | | fsync, fdatasync, sync |
| 25 | Attach | R1 source, R2 handle, R3 flags | R0 fd | (sockets as fds) |
| 26 | Handle | R1 fd | R0 source, R1 handle, R2 flags | |
| 27 | Detach | modules: R1 source, R2 handle | | |
| 28 | Poll | R1 records (16 bytes each), R2 count, R3 timeout in ns | R0 ready count | poll, select |
| 29 | ClaimTerminal | R1 terminal (from OS_Terminal 16), R2 flags | R0 fd of the far end | |
| 30 | PtyNumber | R1 fd on a pty | R0 n (`/dev/pts/n`) | TIOCGPTN |
| 31 | DeviceName | modules: R1 source, R2 name under `/dev`, R3 open() or 0 to withdraw, R4 workspace, R5 device number | | |

Notes on the readiness model:

- PollWait and Poll are level-triggered.
- A file is always ready for reading and writing.
- A pipe's reading end reports EPOLLHUP once nothing holds the writing
  end.
- A module source reports EPOLLNVAL once the module has closed the
  handle.

The full notes for each reason are in `Sources/Kernel/SWIs`. The
Internet module's sockets are source `&41200`, so a socket is an
ordinary descriptor for poll, select, epoll, dup, fork and
close-on-exec (see Volume 5, [The Internet module](../5-Networking/01-Internet.md)).

**Directory entries** (reason 19) are `struct linux_dirent64`:

| Offset | Size | Field |
|---|---|---|
| +0 | 8 | d_ino |
| +8 | 8 | d_off |
| +16 | 2 | d_reclen |
| +18 | 1 | d_type (DT_DIR 4, DT_REG 8, DT_LNK 10, otherwise 0) |
| +19 | | name, zero-terminated |

- Each record is padded to a multiple of 8 bytes.
- `d_ino` is the entry's index + 1, not the object's ino.
- There are no `.` or `..` entries.
- Seeking to a `d_off` resumes the listing there.

## Programmer notes

- Use CLib, not the raw SWIs. The SWIs' blocks are laid out as Linux's
  (`struct flock`, `termios`, `winsize`, `linux_dirent64`, `siginfo_t`,
  epoll events), so CLib passes them through untranslated.
- On a non-G disc, `chmod` is coarse (it maps to RISC OS access bits),
  `chown` fails with EPERM, and creation time is absent unless the
  format keeps one. Test for these before relying on them.
- Write-then-rename is the safe way to replace a file that a running
  program uses (see &510 in [The VFS core](01-VFS.md)).

## Related

[The VFS core](01-VFS.md), [FileSwitch](02-FileSwitch.md),
[ADFS](04-ADFS.md), [RAMFS](06-RAMFS.md). Volume 6 covers the C
library and Linux binaries.
