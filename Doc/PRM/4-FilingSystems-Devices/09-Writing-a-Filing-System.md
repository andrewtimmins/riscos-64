# 9. Writing a filing system

**New in RiscOS-64.** 5.30 filing systems are FileCore wrappers or hand-written
FileSwitch modules. A RiscOS-64 disc filing system is a **format driver**: a
module that gives the kernel one table of C functions (`vfs_driver_t`) and
mounts a disc for each device it recognises. This chapter is the recipe. The
table's fields and the OS_VFS reasons are in [chapter 1](01-VFS.md); the
layers are in [chapter 0](00-Storage-Architecture.md). A driver for a medium
(rather than a format) is a block driver: [chapter 13](13-Writing-a-Block-Driver.md).

## Introduction

A format driver needs only the public headers `Sources/Lib/KernelLib/h/vfs`
(the driver table and OS_VFS reasons), `services` and `swis`, and the module
skeleton the other drivers use. Everything it stores on a disc is its own
business; everything the rest of the system needs (names, attributes, file
data, directories, space) it answers through the table. It never touches
FileSwitch, the file vectors or POSIX: the kernel's front ends reach it
through the VFS.

The in-tree drivers are the worked examples:

| Driver | Source | Reads and writes | Good example of |
|---|---|---|---|
| RAMFS | `Sources/FileSys/RAMFS` (`c/driver`, `c/module`) | memory | the smallest complete table, several discs, a SWI interface |
| FatFS | `Sources/FileSys/FatFS` | FAT12/16/32, exFAT | `,xxx` file types, hot plug, the Free module |
| NTFS | `Sources/FileSys/NTFS` | NTFS | read only (no write operations) |
| ExtFS | `Sources/FileSys/ExtFS` | ext2/3/4 | transactions, a journal, links, xattrs, `format` ([chapter 14](14-ExtFS-UFS.md)) |
| UFS | `Sources/FileSys/UFS` | UFS1/UFS2 | variants chosen by what the superblock says, `check` ([chapter 14](14-ExtFS-UFS.md)) |
| ADFS | `Sources/FileSys/ADFS` | L to F+ and G | two tables for one filing system, `flush`, boot-time repair |
| PipeFS, ProcFS, ResourceFS | `Sources/FileSys/*` | no device | filing systems with no block device ([chapter 7](07-Other-Filing-Systems.md)) |

## Overview

```mermaid
flowchart LR
  subgraph module["Your module (module-is-smp-safe)"]
    INIT["init: OS_VFS 0 AddDriver, then OS_VFS 37 scan of existing devices"]
    SVC["service handler: BlockDeviceAdded probes and mounts; BlockDeviceRemoved dismounts"]
    TAB["vfs_driver_t: lookup, get_attr, read, write ..."]
    FIN["final: OS_VFS 3 Dismount each disc, OS_VFS 1 RemoveDriver"]
  end
  K["Kernel VFS core"]
  B["Block layer: OS_VFS 36, 37, 38, 43"]
  INIT --> K
  SVC -->|OS_VFS 2 Mount| K
  K -->|calls| TAB
  TAB --> B
```

A driver is a module with five jobs, each shown below with the code the
in-tree drivers use:

1. Describe itself in a `vfs_driver_t` and register it (`OS_VFS 0`).
2. Probe every block device that appears, cheaply and exactly.
3. Mount a disc for each device that is its own (`OS_VFS 2`).
4. Answer the table's operations.
5. Let go of discs when they are dismounted or their device goes.

## Technical details

### The module

The command-line module header (`cmhg/<Name>Hdr`) of ExtFS
(`Sources/FileSys/ExtFS/cmhg/ExtFSHdr`) is the model:

| Header line | Meaning |
|---|---|
| `title-string: ExtFS` | the module title; by convention the filing system's name |
| `initialisation-code`, `finalisation-code` | `ext_init`, `ext_final` |
| `service-call-handler: ext_service Service_BlockDeviceAdded Service_BlockDeviceRemoved` | the two block-layer services ([chapter 1](01-VFS.md#service-calls)); `Service_PreReset` too if the driver has something to write before a restart (ADFS, `c/module`, `pre_reset`) |
| `command-keyword-table` | `*ExtFS` (select as current filing system: `OS_FSControl 14`) and `*ExtFSMount` (probe every device again) |
| `generic-veneers` | an entry for the Free module (`c/free`) |
| `module-is-smp-safe:` | required: the entries run on any CPU with no RISC OS lock ([chapter 11](11-Driver-Modules.md)) |

Every module in the table above also has the **driver table** as a
`const vfs_driver_t` (or a static one), which must stay valid while the driver
is registered.

### The driver table

`vfs_driver_t` (`Sources/Lib/KernelLib/h/vfs`, `VFS_DRIVER_VERSION` 4) has this
shape; [chapter 1](01-VFS.md) gives each flag.

```c
const vfs_driver_t ext_driver = {
  VFS_DRIVER_VERSION,
  VFS_DRIVER_LINKS | VFS_DRIVER_FIFOS | VFS_DRIVER_XATTRS | VFS_DRIVER_DISC_OPS |
    VFS_DRIVER_KEEPS_REMOVED | VFS_DRIVER_FORMAT_OPS,
  "ExtFS", "ExtFS", EXT_NUMBER,          /* driver name, filing system name, its number */
  x_lookup, x_get_attr, x_set_attr, x_create, x_remove, x_rename,
  x_read_dir, x_read, x_write, x_truncate, x_space, x_forget,
  NULL, NULL,                            /* open, close: optional */
  x_link, x_symlink, x_read_link,        /* with VFS_DRIVER_LINKS */
  x_get_xattr, x_list_xattr, x_set_xattr, x_remove_xattr,   /* with VFS_DRIVER_XATTRS */
  ext_module_dismount, x_name_disc,      /* with VFS_DRIVER_DISC_OPS */
  ext_module_check, ext_module_format,   /* with VFS_DRIVER_FORMAT_OPS */
  NULL                                   /* flush: VFS_DRIVER_FLUSH */
};
```

(`Sources/FileSys/ExtFS/c/riscos`.) The members after `close` are
positional: a flag that is clear leaves its members out of the kernel's sight,
but the members before a set flag must still be there, as `NULL`. `fs_number`
is the filing system's number (8 is ADFS; ExtFS has 163 and UFS 164,
`Doc/Plans/Allocations` section 8). Without a number of its own a filing
system may be POSIX only (`VFS_DRIVER_POSIX_ONLY`, RAMFS's tmpfs).

Rules the kernel keeps for you (header of `h/vfs`):

- Directory operations on one disc come one at a time; data operations come
  one at a time per object; `get_attr` can come at any time. A driver
  still needs its own lock for what several objects share (a free map, a
  block cache): UFS and ExtFS take a per-volume fair ticket lock in every entry
  (`ext_lock`, `ufs_lock`: a waiter sleeps on a futex).
- Names are single components of at most 255 bytes. The kernel has checked that
  a name is free before `create` and `rename`.
- An object that has been `remove`d must stay readable by its ino until
  `forget`, or if the driver has `VFS_DRIVER_KEEPS_REMOVED` it finishes the
  object itself.
- `read` and `write` get the caller's buffer, already checked. `write` extends
  the file and fills any gap with zeros.

### Numbers and errors

- An **ino** is the driver's number for an object, never 0. ExtFS and UFS use
  the inode number; the root is `EXT_ROOT_INO`/`UFS_ROOT_INO` (2). ADFS uses
  disc addresses and calls `OS_VFS 26` (Renumber) when one moves.
- A driver numbers its errors the way FileCore numbered them:
  `VFS_ERROR_NUMBER(fs_number, code)` is `&10000 + fs_number x 256 + code`
  (ExtFS: `EXT_ERROR(code)`, UFS `UFS_ERROR`). Both use code `&D7` for "this is
  not my format". A driver's own errors are `_kernel_oserror` objects it
  returns by pointer. The "full" error for extended attributes is
  `VFS_XATTR_FULL` (`&499`).
- `read_dir` gives entries in the directory's own order with a running index.

### Names and file types

RISC OS names use `.` as the separator and RISC OS files have a 12-bit file
type; most other formats have neither convention. A format with no file-type field uses FatFS's convention
(`Sources/FileSys/FatFS/c/name`): a full stop in a stored name is shown as `/`
(`notes.txt` is `notes/txt` to RISC OS); a name ending in a comma and three
hexadecimal digits carries a file type (`Prog,ff8` is `Prog`, type &FF8); a name
without that suffix gets its type from a short list of extensions, else &FFD
(no type, written as no suffix). NTFS, ExtFS and UFS use the same convention and
only regular files are typed. A format that does record the RISC OS half (ADFS)
does not need it.

### Attributes: say what the disc really holds

`get_attr` fills `vfs_attr_t`. Fill `kind`, `access`, `load`, `exec` and `size`
always. Fill the POSIX half (`mode`, `uid`, `gid`, `links`, `mtime`, `ctime`,
`atime`, `btime`) only if the disc has it, and set the matching bits in `have`
(`VFS_ATTR_MODE`, `OWNER`, `LINKS`, `TIMES`, `BTIME`). The kernel derives what
is missing and leaves the bit clear. ExtFS and UFS hold the POSIX half exactly
and derive the RISC OS access bits from the mode (ADFS G's rule); FatFS and
RAMFS hold the RISC OS half. Never derive `btime`. In `set_attr`, `have` says
which fields the caller means to change; creation time is never changed.

### Probing: what each driver tests

The kernel does not arbitrate between drivers. Every format driver's service
handler runs for every device, so the probe must be an exact test that reads
only what the format makes certain, and must say nothing about a device that is
not its own: ExtFS and UFS write to the log only when a volume was recognised
and then refused (`e != &ext_err_not_ext`). In the tree:

| Driver | What it checks | Source |
|---|---|---|
| FatFS | jump byte (`EB .. 90` or `E9`), signature `55 AA` at 510, then BPB sanity (sector size a power of two, cluster size, FAT size); exFAT: `"EXFAT   "` at byte 3 | `c/fat` `fat_mount`, `c/exfat` |
| NTFS | `"NTFS    "` at byte 3 and `55 AA` at 510 | `c/volume` |
| ExtFS | superblock magic `&EF53` (offset 56 of the superblock), then features: unknown incompatible features refuse the mount, unknown read-only ones mount read only | `c/volume` `parse_sb` |
| UFS | the superblock looked for at byte 65536, 8192, 0 and 256 KB, in either byte order (`&011954` UFS1, `&19540119` UFS2), then sizes checked | `c/volume` (`sb_places`) |
| ADFS | an old map first (its checks), then a disc record in the boot block or zone 0 with its zone check byte, then the root directory's format | `c/adfs` `adfs_mount` |

A new driver should choose a magic number and at least one structural check,
as these do, because two drivers that both mounted one device would race for
the same `FS::Disc` name (`&445`).

### Mounting

```c
e = _swix(OS_VFS, _INR(0, 8) | _OUT(0), (long)VFS_Mount, &ext_driver, v, "ExtFS",
          (long)EXT_NUMBER, name, (uint64_t)EXT_ROOT_INO,
          (long)((v->writable ? 0 : VFS_MOUNT_READ_ONLY) | VFS_MOUNT_DEVICE), device, &mount);
```

(`ExtFS/c/module`, `mount_device`.) R1 the table, R2 `disc` (the driver's own
pointer, given back to every operation), R3 and R4 the filing system's name and
number, R5 the disc's name, R6 the root ino, R7 the `VFS_MOUNT_` flags, R8 the
block device (with `VFS_MOUNT_DEVICE`, so the kernel can tell which discs share
a card). Add `VFS_MOUNT_READ_ONLY` if the device is read only
(`info.flags & BLOCK_READ_ONLY`) or the driver mounts read only; then the
kernel itself refuses anything that would change the disc and the driver need
not provide those operations (`Sources/Lib/KernelLib/h/vfs`). The disc's name
is the volume label if there is one, else the device's name (`SD0/2`); clean it
into something the kernel will accept (the drivers replace space, `.`, `:`, `$`
and `/`, and ExtFS and UFS `#` and `*`; the kernel's own test for NameDisc is
wider: see [chapter 0](00-Storage-Architecture.md#naming)). Finally tell the
Discs page what kind of volume it is by setting `Disc$Variant$<FS>$<disc>` with
`OS_SetVarVal` (ExtFS `ext2`/`ext3`/`ext4`; UFS its variant text), and clear it
when the disc goes.

At module start the driver must also mount what is already there: loop over
`OS_VFS 35` (NextBlock) calling the same probe for every device (`mount_everything`
in ExtFS, UFS, NTFS), because `Service_BlockDeviceAdded` has already been sent
for them. `*ExtFSMount` and `*UFSMount` do the same on demand.

### Going away

- **The device has gone** (`Service_BlockDeviceRemoved`, R2 the device): for
  each disc on it call `OS_VFS 44` (DismountGone), free the volume, clear the
  variable, and issue `Service_DiscDismounted` (`&7D`) with `"FS::Disc"` via
  `OS_ServiceCall`. Do not wait for the disc to be unused, and never write to
  the device again (ExtFS sets `device = NULL`).
- **A dismount request** (`dismount` in the table, from `OS_VFS 52`): write back
  what the volume keeps, call `OS_VFS 3` (Dismount), which refuses (`&447`)
  while the disc is in use, free the volume, issue `Service_DiscDismounted`.
- **Module end**: dismount every disc (directory mounts first, as ExtFS does with
  `mounted_at_directory`), then `OS_VFS 1` (RemoveDriver); if either refuses,
  return its error, so the module is not removed while the kernel could still call
  into it. Deregister from the Free module (`Free_Register` is `&444C0` and
  `Free_DeRegister` `&444C1`, `Sources/Lib/KernelLib/h/swinums`), as `ext_final` does.

### Disc operations

If the driver sets `VFS_DRIVER_DISC_OPS` it gives `dismount` and `name_disc`;
with `VFS_DRIVER_FORMAT_OPS`, `check` and `format` too. They are what the Discs
page and the Filer call through `OS_VFS 52` to `55`; the kernel does the
permission test (administrator, `&46F`) and refuses `format` while anything on
the device is mounted. `format(device, name, flags, report, size)` makes the
volume on a device that nothing has mounted, variant in the low byte of `flags`
(FatFS: 0 FAT32, 1 exFAT), writes what it did into `report`, and then mounts it
by the same call as a probe would (ExtFS `ext_module_format` calls
`mount_device`). `check(disc, flags, report, size)` fills `report` with lines of
text; with `VFS_CHECK_REPAIR` it dismounts and mends the disc; with
`VFS_CHECK_AT_MOUNT` the repair is asked for and done at the next mount (ADFS,
for the disc the machine is running from). A driver with no checker says so and
returns an error: ExtFS's `check` writes "ExtFS has no checker: run e2fsck on a
Linux computer" (`ext_module_check`); UFS's checks the group counts against the
maps and, with `VFS_CHECK_REPAIR`, only marks the volume clean (`ufs_mark_clean`; [Doc/Plans/UFS](../../Plans/UFS.md) says when).

### Reaching the disc

A format driver reads and writes its device with `OS_VFS 37` (BlockRead) and `38`
(BlockWrite): sector number, count, buffer, in the device's sector size; the
kernel bounds-checks a partition, keeps the sector cache and handles read-ahead
and write-back. After writing something that must be on the disc, call
`OS_VFS 43` (BlockFlush) on the device (ExtFS `ext_block_flush`). The kernel asks
for `flush` (with `VFS_DRIVER_FLUSH`) from `OS_VFS 45` and close. ExtFS and UFS
keep every operation as one transaction in memory and write it together, file
data before the metadata that reaches it, so a failed operation changes nothing.

### Not on a block device

A filing system with no device (RAMFS, PipeFS, ProcFS, ResourceFS, the remote
filing systems of [chapter 8](08-Remote-Filing-Systems.md)) calls `OS_VFS 2` at its own
initialisation with no `VFS_MOUNT_DEVICE`. Extra flags: `VFS_MOUNT_NO_DISC_NAME`
(one unnamed disc, `/Resources`), `VFS_MOUNT_POSIX_ONLY`, `VFS_MOUNT_OWN_OPENS`
(PipeFS). Do not set `VFS_DRIVER_NAME_CACHE` if names change behind the VFS's
back (ProcFS, ResourceFS, any network disc).

## Service calls

| Service | Number | Direction | Use |
|---|---|---|---|
| Service_BlockDeviceAdded | `&81C40` | received, R2 device, R3 whole device | probe and mount |
| Service_BlockDeviceRemoved | `&81C41` | received, R2 device | `OS_VFS 44`, then `Service_DiscDismounted` |
| Service_DiscDismounted | `&7D` | issued, R2 `"FS::Disc"` | the Filer closes the disc's windows |
| Service_PreReset | `&45` | received | write back before the machine restarts (ADFS) |

Numbers from `Sources/Lib/KernelLib/h/services`.

## SWI calls

A format driver calls only OS_VFS (`&80`): reasons 0 (AddDriver), 1
(RemoveDriver), 2 (Mount), 3 (Dismount), 26 (Renumber), 35 (NextBlock), 36
(BlockInfo), 37 (BlockRead), 38 (BlockWrite), 43 (BlockFlush), 44
(DismountGone), 46 (Changed). Their registers are in [chapter 1](01-VFS.md).

## * Commands

By convention `*<FS>` selects the filing system (`OS_FSControl 14`) and
`*<FS>Mount` probes again. A driver may add others (RAMFS's `*RAMDiscAdd`).

## Programmer notes

- **Do not call a block driver, FileSwitch, or take the RISC OS lock** in a table
  entry. Entries run on any CPU, several at once.
- **A driver in a table keeps its flags honest.** A flag that is set with a
  `NULL` member is a crash; a member present with its flag clear is ignored.
- **`VFS_DRIVER_NAME_CACHE`** is only correct if every ino a `lookup` gave is
  answered by `get_attr` until it is removed and forgotten, and names change
  only through `create`, `remove`, `rename`, `link` and `symlink`.
- **Image filing systems.** A 5.30 image filing system module (`OS_FSControl 35`)
  still works: FileSwitch mounts the image's contents with `VFS_MOUNT_IMAGE`
  ([chapter 2](02-FileSwitch.md)). A module may instead write a native driver as
  here.
- **Test on the host.** ExtFS and UFS keep everything but `c/module` and
  `c/free` free of RISC OS and run the same code against disc images on the host
  with an independent checker (`Sources/FileSys/ExtFS/test`, `UFS/test`).

## Related

[Storage architecture](00-Storage-Architecture.md), [The VFS core](01-VFS.md),
[Writing a block driver](13-Writing-a-Block-Driver.md),
[ExtFS and UFS](14-ExtFS-UFS.md), [Driver modules](11-Driver-Modules.md),
[RAMFS](06-RAMFS.md).
