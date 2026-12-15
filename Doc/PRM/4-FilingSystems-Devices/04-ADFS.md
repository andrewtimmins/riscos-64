# ADFS

**Changed from RISC OS 5.30.** The disc formats are 5.30's, plus a new
format G. FileCore is gone, and so are ADFS's hardware drivers.

## Introduction

ADFS is a format driver module on the kernel VFS. It is filing system
number 8 (`ADFS_NUMBER`). It does the job FileCore did, which is
understanding what is written on the disc. The hardware half of 32-bit
ADFS (floppy and IDE controllers) does not exist. Its work is done by
the block layer and the block driver modules (SDCard, NVMe, USB).

Source: `Sources/FileSys/ADFS/` (`ReadMe`, `c/module` driver tables,
`c/map` and `c/newmap` maps, `c/dir`, `c/bigdir`, `c/gdir` directories,
`c/gcheck` checker, `c/grepair` repairer, `c/alloc`).

## Overview

One module handles every format in the family:

| Format | Map | Directories | Notes |
|---|---|---|---|
| L | old | old ("Hugo", &500 bytes, 47 entries) | **5.30** |
| D | old | new ("Nick", &800 bytes, 77 entries) | **5.30** |
| E | new, one zone | new | **5.30** |
| F | new, several zones, boot block | new | **5.30** |
| E+ | new | big ("SBPr") | **5.30** |
| F+ | new, several zones | big | **5.30** |
| **G** | new | G ("Andy" ... "Timm") | **New**: RiscOS-64's own format, and the only one that `format` makes |

Formats L to F+ are read from the 32-bit source's definitions. ADFS
keeps 5.30's new-map invariants: every zone's check byte, the
cross-check bytes, and both map copies agreeing.

An object's VFS number is its directory's disc address plus its own
disc address. Only old-map discs move objects. When one moves, ADFS
calls `OS_VFS 26` (Renumber) so that open files follow it.

### Format G

G directories have the shape of big directories (header, fixed
entries, a name heap, and a tail). The differences are in what each
entry holds and how the directory is checked. Source: `c/gdir`, whose
entry layout is below.

**G entry**, 64 bytes (`ENTRY`, `entry_write` and `entry_read` in
`c/gdir`):

| Offset | Size | Field |
|---|---|---|
| +0 | 8 | length |
| +8 | 4 | disc address |
| +12 | 4 | file type (bits 0-11), kind (bits 12-15) |
| +16 | 2 | POSIX mode |
| +18 | 2 | RISC OS attributes |
| +20 | 4 | uid |
| +24 | 4 | gid |
| +28 | 4 | link count |
| +32 | 8 | mtime (ns since 1970) |
| +40 | 8 | ctime |
| +48 | 8 | atime |
| +56 | 4 | name offset in the heap |
| +60 | 2 | name length |
| +62 | 2 | flags: `ADFS_G_XATTRS` 1, `ADFS_G_BTIME` 2 |

- Neither description is derived from the other. A G disc holds the
  RISC OS file type and attributes, **and** the POSIX mode, owner,
  group, link count and three nanosecond times.
- The 8-bit check byte is replaced by a **CRC-32C** over the
  directory, computed with that word zeroed. ADFS checks it on every
  read. The two sequence numbers are kept, to detect half-finished
  writes.
- **Extended attributes.** With `ADFS_G_XATTRS`, four bytes after the
  name in the heap give the address of the attribute object.
- **Creation time.** With `ADFS_G_BTIME`, a 12-byte record follows in
  the heap, after the name and after the xattr address if present. It
  holds 8 bytes of btime (ns since 1970) and a CRC-32C over the four
  bytes "Brth" followed by those 8 bytes. A record whose CRC fails is
  ignored and the flag cleared. This protects against drivers from
  before 05/12/2026, which kept the flag when renaming an entry but
  not the record (`btime_check`, `btime_in_heap`).
- **Driver capabilities.** The G driver table sets `VFS_DRIVER_LINKS`
  (hard and symbolic links), `VFS_DRIVER_XATTRS`, `VFS_DRIVER_FIFOS`,
  `VFS_DRIVER_DISC_OPS`, `VFS_DRIVER_FORMAT_OPS` and
  `VFS_DRIVER_NAME_CACHE`. The table for other formats has only disc
  ops, format ops and the name cache (`c/module`, around lines
  926-946).
- **Formatting.** `OS_VFS 55` with filing system ADFS accepts only
  variant 0, which is G. Any other variant gives "ADFS formats only as
  G (variant 0)" (`c/module`, `g_variant`).

### Checking and repairing (*CheckMap)

`*CheckMap` is FileCore's command, implemented for G discs. It checks
both map copies and every directory (`c/gcheck`), then reports "Map
good" or "Map inconsistent with directory tree". It only reads the
disc. A disc that is in use can change while it is being checked, so
repeat a failing check to be sure.

| Form | Who | What happens |
|---|---|---|
| `*CheckMap [<disc>]` | anyone | Read-only check |
| `*CheckMap <disc> -Repair` | administrator; the disc must not be in use | `OS_VFS 54` with `VFS_CHECK_REPAIR`: dismount, repair while mounting again (`c/grepair`). Nothing is freed: unreachable objects, and the contents of unreadable directories, are given names in `$.LostFound`. |
| `*CheckMap <disc> -Repair -AtBoot` | administrator | For a disc in use, such as the boot disc. Leaves `$.CheckMapAtBoot` (owned by the system). At the next mount (the next start), ADFS repairs the disc **before** the kernel gets it. The request is removed first, each step is logged on serial ("ADFS: HardDisc: ..."), and the whole report goes to `$.CheckMapLog`. The boot watchdog is told through `Service_BootBusy`. `*Delete $.CheckMapAtBoot` withdraws the request. |

### Restarting

At `Service_PreReset`:

1. Each disc's change in progress is allowed to finish (3 s at most).
2. The disc is written back while its lock is held.
3. Further changes are refused.

## Service calls

| Service | Notes |
|---|---|
| Service_BlockDeviceAdded &81C40, Service_BlockDeviceRemoved &81C41 | **New**: probe and mount, or DismountGone |
| Service_PreReset | as above |

## * Commands

| Command | Status |
|---|---|
| `*ADFS` | **5.30**: selects ADFS. Works with no disc present: ADFS is selected and later operations say "disc not found". |
| `*ADFSMount` | **New**: looks for ADFS discs on every device and mounts them |
| `*ADFSStats [0]` | **New**: file reads since boot by fragment size, and the objects given back to the map with the zones walked for them (about 2 a file: only zones whose range of ids holds the object's are walked) |
| `*CheckMap [<disc spec.>] [-Repair [-AtBoot]]` | **Changed**: as above |

`*Compact`, `*Defect`, `*Verify`, `*Format` (use the Discs page or
`OS_VFS 55`), `*Dismount` (use `OS_VFS 52`) and FileCore's SWIs are
**not provided**.

## Application notes

- Only G discs carry POSIX ownership, modes, links, extended
  attributes and creation time. On other formats these are derived or
  refused. See [POSIX files](03-POSIX-Files.md).
- The `ReadMe` lists what is not done yet:
  - links on non-G formats;
  - `*Compact` and free-space map rebuilds for damaged old-map discs;
  - checking the directory check byte on old, new and big directories
    (it is written but not checked).
- The same `ReadMe` notes that reading has only been tested on discs
  this tree made, not on discs written by a real RISC OS.

## Related

[The VFS core](01-VFS.md), [FatFS and NTFS](05-FatFS-NTFS.md). For
formats L to F+, see the RISC OS 5.30 PRM, "FileCore".
