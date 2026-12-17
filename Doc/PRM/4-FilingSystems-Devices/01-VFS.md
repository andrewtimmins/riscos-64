# The VFS core (OS_VFS) and the block layer

**New in RiscOS-64.** There is no equivalent in RISC OS 5.30, where
FileSwitch, FileCore and each filing system module shared the work.

## Introduction

The kernel holds one **virtual file system (VFS) core**. Every file,
whether reached through RISC OS names (FileSwitch) or POSIX names
(OS_Path, OS_Descriptor), is a kernel object reached through it. The
kernel keeps:

- the **mounts** (one per disc);
- the **nodes** (one per object in use);
- the **open files**;
- the **block layer**: block devices, partitions and a sector cache.

It does not know any on-disc format. Formats are **format driver
modules** (ADFS, FatFS, NTFS, RAMFS and others), which hand the kernel
a table of C operations. Hardware is handled by **block driver
modules** (SDCard, NVMe, USB mass storage), which hand the kernel a
sector read/write table.

The front ends sit on top of the VFS:

- **FileSwitch**, a module, gives RISC OS's interface. The kernel
  passes it OS_File, OS_Args, OS_BGet, OS_BPut, OS_GBPB, OS_Find and
  OS_FSControl through the file vectors. See [FileSwitch](02-FileSwitch.md).
- **OS_Path** and **OS_Descriptor**, in the kernel, give the POSIX
  interface. See [POSIX files](03-POSIX-Files.md).

Sources: `Sources/Kernel/c/vfscore`, `c/vfsfile`, `c/osvfs`,
`c/block`, `c/blockcache`, `c/parttable`, `c/namecache`,
`c/bootpart`; the interface header `Sources/Lib/KernelLib/h/vfs`; the
SWI definitions `Sources/Kernel/SWIs` (`swi &80 VFS`).

## Overview

```mermaid
flowchart TB
  P1[RISC OS program] -->|OS_File, OS_Find ... via FileV etc.| FS[FileSwitch module]
  P2[POSIX program] -->|OS_Path, OS_Descriptor| K
  FS -->|OS_VFS| K[Kernel VFS core: mounts, nodes, open files, name cache, page cache]
  K -->|vfs_driver_t C calls, any CPU, no RISC OS lock| FD[Format drivers: ADFS, FatFS, NTFS, RAMFS, PipeFS, ProcFS, ResourceFS, network FSs]
  FD -->|OS_VFS BlockRead/Write| BL[Block layer + sector cache + partition tables]
  BL -->|block_driver_t read/write| BD[Block drivers: SDCard, NVMe, USB mass storage, Loop]
```

### Format drivers

A format driver fills a `vfs_driver_t` (`VFS_DRIVER_VERSION` 4). It
registers with `OS_VFS 0` (AddDriver) and mounts each disc with
`OS_VFS 2` (Mount). The kernel calls the operations directly as C
functions, on any CPU, **never holding the RISC OS lock**. A driver
sees only its own disc handle and its own object numbers (inos, never
0).

The kernel's locking rules for drivers (from the header of
`Sources/Lib/KernelLib/h/vfs`):

- A disc's directory operations (`lookup`, `create`, `remove`,
  `rename`, `read_dir`) are called **one at a time**.
- An object's data operations (`read`, `write`, `truncate`, `set_attr`)
  are called one at a time **for that object**. They can run alongside
  other objects' data operations and alongside directory operations.
- `get_attr` may be called under either.
- `open` and `close` are called under the object's data lock.
- After `remove`, the object must stay readable until `forget` is
  called for its ino. The kernel calls `forget` once nothing has the
  object open.

Names are single components of at most 255 bytes (`VFS_NAME_MAX`).
They are matched case-insensitively and keep the case they were
created with, as RISC OS does.

### Capability flags

`vfs_driver_t.flags`:

| Flag | Value | Meaning |
|---|---|---|
| `VFS_DRIVER_LINKS` | 1 | Has `link`, `symlink`, `read_link` (hard and symbolic links). Without it the kernel refuses links with EPERM. |
| `VFS_DRIVER_STREAMS` | 2 | Files may be streams whose reads wait for writes (PipeFS). The kernel does not hold the object lock across read/write. |
| `VFS_DRIVER_FIFOS` | 4 | Can hold FIFOs (`VFS_FIFO`) and socket nodes (`VFS_SOCKET`). Without it, mkfifo gives &4BF. |
| `VFS_DRIVER_XATTRS` | 8 | Has the four xattr operations. Without it xattr calls give &495 (ENOTSUP). |
| `VFS_DRIVER_POSIX_ONLY` | 16 | Not shown to RISC OS (ProcFS). Reached only by POSIX names. |
| `VFS_DRIVER_DISC_OPS` | 32 | Has `dismount` and `name_disc` (OS_VFS 52, 53). |
| `VFS_DRIVER_FORMAT_OPS` | 64 | Has `check` and `format` (OS_VFS 54, 55). |
| `VFS_DRIVER_NAME_CACHE` | 128 | The kernel may cache lookups (`Kernel/h/namecache`). Only for drivers whose names change through the VFS alone. |
| `VFS_DRIVER_FLUSH` | 256 | Has `flush(disc, ino, how)` after the format operations (so the disc, xattr and format members must be present, NULL where their flag is clear). Called under the object's data lock with `VFS_FLUSH_SYNC` (0, from OS_VFS 45 Sync) before the device's cache is written, or `VFS_FLUSH_CLOSE` (1) when a file opened for writing is closed. ADFS keeps a written length in memory until then. |
| `VFS_DRIVER_KEEPS_REMOVED` | 512 | The format keeps an object that has lost its last name usable by its ino until `forget`, and finishes it itself, also after a power cut (ExtFS's orphan list). The kernel then leaves an open file where it is instead of moving it to a directory of its own to be removed at the last close. |

### Object kinds

| Value | Kind | Notes |
|---|---|---|
| 0 | not found | |
| 1 | file | |
| 2 | directory | |
| 3 | image | a file that holds a filing system |
| 4 | symbolic link | FileSwitch always sees what it leads to |
| 5 | FIFO | FileSwitch sees an empty file that cannot be opened |
| 6 | socket node | AF_UNIX bind; as for FIFO |

### Attributes: both halves, neither derived

`vfs_attr_t` carries both RISC OS's description and POSIX's:

- **RISC OS half**: `access`, `load`, `exec`, `size`.
- **POSIX half**: `mode`, `uid`, `gid`, `links`, and `mtime`, `ctime`,
  `atime`, `btime` in nanoseconds since 1970 UTC.

`have` says which POSIX fields the disc really holds: `VFS_ATTR_MODE`
1, `OWNER` 2, `LINKS` 4, `TIMES` 8, `BTIME` 64; plus the stream flags
`STREAM` 16 and `MORE` 32. Where a format holds only RISC OS's half
(every format except ADFS G), the kernel derives the POSIX half and
leaves the bits clear, so callers can tell the values were derived.
**Creation time (`btime`) is never derived**: it is present only where
the format records it.

### Error numbers for disc objects

Errors about a disc's objects are numbered as FileCore numbered them:
`&10000 + fs_number × 256 + FileCore code` (`VFS_ERROR_NUMBER`). So
"Disc full" on a disc mounted as filing system 23 is `&117C6`.

### Mounts and their flags

`VFS_MOUNT_` flags, given in R7 to Mount and returned by MountInfo and
MountNames:

| Flag | Value | Set by | Meaning |
|---|---|---|---|
| `READ_ONLY` | 1 | driver | The kernel refuses anything that changes the disc. |
| `NO_DISC_NAME` | 2 | driver | One unnamed disc (`Resources:$`). |
| `SPECIAL` | 4 | driver | Takes special fields (`fs#special:`). |
| `DEVICE` | 8 | driver | R8 is the block device the disc is on. |
| `AT_DIRECTORY` | 16 | kernel | Mounted at a directory of another disc (the Loader partition at `$.!Boot.Loader`). In no disc list. |
| `OWN_OPENS` | 32 | driver | FileCore's exclusive-open rule is not applied (PipeFS). |
| `IMAGE` | 64 | FileSwitch | The contents of an image file. Reached only through the file. |
| `POSIX_ONLY` | 128 | driver | In no RISC OS disc list (`/proc`). |
| `HIDDEN` | 256 | kernel | Another system's boot or firmware partition. Mounted and reachable by name, but not on the icon bar. |
| `NOSUID` | `&20000000` | kernel | Reported by OS_Path Space. |

### The block layer

A block driver fills a `block_driver_t` (`BLOCK_DRIVER_VERSION` 3).
The kernel calls the `read` and `write` operations from any CPU and
any thread. No kernel lock is held except the block cache's mutex, so
a driver may wait but must not call the block layer itself. The
optional operations are:

- `identify` (version 2): used by the Discs page's Info window.
- `flush` (version 3): asks the device to write out its own cache.
- `discard` (version 3): TRIM.

The flags a driver may set are `BLOCK_READ_ONLY` 1, `BLOCK_REMOVABLE` 2 and `BLOCK_UNCACHED` 4 (the driver is itself a client of the block layer, so the sector cache is not put in front of it: RAID). The kernel sets `BLOCK_SLICE` 8 on a slice of a BSD, Sun or Apple label. See [Writing a block driver](13-Writing-a-Block-Driver.md).

Block-layer errors in `Sources/Kernel/c/block`: &449 BlockDriver ("Not a block driver this kernel knows", "Not a block device", "Not a partition", "Not a whole device"), &44B BlockRange, &44C BlockReadOnly, &44D TooManyBlocks, and &4D5 (Disc not present) for a device that has gone. Several of these numbers are also used by the link errors in `Sources/Kernel/SWIs` (&449 NoLinks and NoOwners, &44B LinkDirectory, &44C TooManyLinks, &44D IsLink); the clash is recorded in the volume 4 README.

When a device is added (`OS_VFS 32`), the kernel reads its partition
table (MBR or GPT, `Kernel/c/parttable`) and adds one device per
partition, named `SD0`, `SD0/1` and so on. It then issues
`Service_BlockDeviceAdded`, and format drivers mount what they
recognise.

The sector cache writes back one second after the last write.
`*ShutDown` and `OS_Reset` call `OS_VFS 43` (BlockFlush).

### Partition attributes

Each entry of `vfs_partition_table_t` (`OS_VFS 56` and `57`) carries
`attributes`, GPT's 64 bits as the disc holds them (UEFI 2.10, 5.3.3),
and `flags`, whose `VFS_PART_BOOTABLE` (1) is MBR's active flag (&80).
`OS_VFS 57` writes both back unchanged, with its usual checks. The bits
with names:

| Bit | Name | Meaning |
|---|---|---|
| 0 | Required | Required by the platform: a partitioning tool must not delete it |
| 1 | NoBlockIO | Firmware should not offer the partition as a block device |
| 2 | Bootable | Legacy BIOS bootable (the kernel treats it as MBR's &80, `Kernel/c/bootpart`) |
| 48-63 | | The type's own. On Microsoft basic data (EBD0A0A2-B9E5-4433-87C0-68B6B72699C7) only: 60 ReadOnly, 62 Hidden, 63 NoDriveLetter |

`*DriveAttributes <partition> [[+|-]<attribute> ...] [-Confirm <drive>]`
shows a partition's attributes or sets (`+`, or no sign) and clears (`-`)
them by name or as `Bit<n>` (GPT, 0 to 63); on MBR only `Bootable`.
Changing them is an administrator's, with nothing on the drive mounted;
the drive the computer started from needs `-Confirm` and that drive's
name, as `VFS_FORMAT_BOOT_OK`. It reads the table back after writing and
shows what the disc now holds:

```
*DriveAttributes Loop0/1 +Bootable +Hidden
Loop0/1: GPT attributes &4000000000000004
  Bootable (bit 2)
  Hidden (bit 62)
```

The Discs page's Partitions window does the same (Edit..., or a double
click on a partition), and lists the attributes in its State column.

### Mount points and boot partitions

- A disc may be mounted at a directory of another disc
  (`VFS_MOUNT_AT_DIRECTORY`). Looking up that directory gives the
  mounted disc's root. This is how the Loader (firmware) partition
  appears at `$.!Boot.Loader`.
- Removing or renaming such a directory, and renaming between discs,
  gives &B0 (Bad rename).
- Another system's EFI or boot partition is mounted `VFS_MOUNT_HIDDEN`
  (`Kernel/c/bootpart`).

## SWI calls

### OS_VFS (&80)

The VFS core, for format drivers and front ends.

- **Callers.** Modules only. A program's call gives &44E (NotPrivileged).
  The exceptions are reasons 42, 48 to 58, 64 to 66, 77 and 78, which copy data out
  rather than hand back kernel pointers. They are listed under
  [Reasons a program may call](#reasons-a-program-may-call).
- **Re-entrancy.** SMP-safe. Runs without the RISC OS lock (`safety SAFE`),
  with interrupts enabled.
- **Handles.** Every mount, node and file handle given out is counted
  and must be released.
- **Buffers.** Read and Write check the caller's buffer as the program
  on whose behalf they run sees it, unless `VFS_IO_OWN` is given.

R0 is the reason code. Registers are X0-X8 for native callers (64-bit
values in full).

| R0 | Name | Entry | Exit |
|---|---|---|---|
| 0 | AddDriver | R1 `vfs_driver_t*` (must stay valid) | |
| 1 | RemoveDriver | R1 driver | once none of its discs is mounted, else &444 |
| 2 | Mount | R1 driver, R2 disc (driver's value), R3 filing system name ("RAM"), R4 its number, R5 disc name, R6 root ino, R7 `VFS_MOUNT_` flags, R8 block device if R7 has `DEVICE` | R0 mount |
| 3 | Dismount | R1 mount | refused (&447) while in use |
| 4 | FindMount | R1 filing system, R2 disc or 0 for the first | R0 mount (counted) or 0 |
| 5 | NextMount | R1 mount or 0 (released) | R0 next (counted) or 0 |
| 6 | ReleaseMount | R1 mount | |
| 7 | MountInfo | R1 mount | R0 FS name, R1 disc name, R2 FS number, R3 root node (counted), R4 flags |
| 8 | Lookup | R1 directory node, R2 one name component | R0 node (counted) or 0 |
| 9 | HoldNode | R1 node | |
| 10 | ReleaseNode | R1 node | |
| 11 | GetAttr | R1 node, R2 `vfs_attr_t*` to fill | |
| 12 | SetAttr | R1 node, R2 `vfs_attr_t*` (load, exec, access) | |
| 13 | Create | R1 directory node, R2 name, R3 `vfs_attr_t*` (kind, load, exec, access) | R0 node (counted). Error if the name is taken. |
| 14 | Remove | R1 directory node, R2 name, R3 `VFS_REMOVE_NOT_OPEN` (1) to refuse an open object | Directories only if empty |
| 15 | Rename | R1 dir, R2 name, R3 new dir, R4 new name | On one disc only; target must not exist |
| 16 | ReadDir | R1 dir node, R2 index (0 first), R3 `vfs_entry_t*` | R0 1 if read, 0 at end; R2 next index |
| 17 | Open | R1 node, R2 `VFS_OPEN_` flags (READ 1, WRITE 2, EXCLUSIVE 4, PATH 8; bits 8-15 FileSwitch handle), R3 special field or 0 | R0 file |
| 18 | Close | R1 file | |
| 19 | Read | R1 file, R2 offset, R3 buffer, R4 length, R5 `VFS_IO_OWN` | R4 bytes read |
| 20 | Write | R1 file, R2 offset, R3 data, R4 length, R5 `VFS_IO_OWN` | extends the file as needed |
| 21 | Extent | R1 file | R2 size |
| 22 | SetExtent | R1 file, R2 size | zero-fills past the old end |
| 23 | Space | R1 mount | R2 free bytes, R3 size |
| 24 | NodeMount | R1 node | R0 mount (not counted) |
| 25 | FileNode | R1 file | R0 node (not counted) |
| 26 | Renumber | R1 mount, R2 old ino, R3 new ino | For drivers whose numbers are disc addresses (old-map ADFS) |
| 32 | AddBlock | R1 `block_driver_t*` | R0 device |
| 33 | RemoveBlock | R1 device | Announced (`Service_BlockDeviceRemoved`), then removed |
| 34 | FindBlock | R1 name ("SD0", "SD0/1") | R0 device or 0 |
| 35 | NextBlock | R1 device or 0 | R0 next or 0 |
| 36 | BlockInfo | R1 device, R2 `block_info_t*` | |
| 37 | BlockRead | R1 device, R2 sector, R3 count, R4 buffer | |
| 38 | BlockWrite | R1 device, R2 sector, R3 count, R4 buffer | |
| 39 | AddLoop | R1 VFS file | R0 a block device made of the file |
| 40 | BlockScan | R1 device | Partitions scanned again |
| 41 | FilingSystem | R1 0 or previous R0 | R0 next or 0, R1 name, R2 number. A filing system exists as soon as its driver is registered, with or without a disc. |
| 42 | MountNames | R1 index, R2 FS-name buffer, R3 disc-name buffer, R4 size of each | R0 next or 0, R2 FS number, R3 flags. **Program-callable.** |
| 43 | BlockFlush | R1 device or 0 for all | Writes the sector cache back now |
| 44 | DismountGone | R1 mount | A disc that has been removed: off the list at once; later use gives &4D5 |
| 45 | Sync | R1 file | Data on the disc, or a deferred write's error, once |
| 46 | Changed | R1 mount, R2 ino | Object changed behind the kernel; cached pages dropped |
| 47 | BlockStats | R1 device, R2 `block_stats_t*`, R3 its size | R0 kernel's size. `/proc/diskstats` layout. |
| 48 | MountDevice | R1 disc index, R2 `block_info_t*` | R0 1 if on a block device. **Program-callable.** |
| 49 | DeviceNames | R1 index, R2 `block_info_t*`, R3 `vfs_device_use_t*` or 0 | R0 next or 0. **Program-callable.** |
| 50 | DeviceStats | R1 device name, R2 `block_stats_t*`, R3 size | R0 kernel's size or 0. **Program-callable.** |
| 51 | DeviceIdentity | R1 device name, R2 `block_identity_t*` | R0 1 if described. **Program-callable.** |
| 52 | DismountDisc | R1 FS, R2 disc | Driver's `dismount`. Anyone for a removable non-SD device; otherwise administrator only. |
| 53 | NameDisc | R1 FS, R2 disc, R3 new name | Administrator only. Name: 1-31 characters, none of control characters, space or `. : $ / & @ ^ % \ # * "` or `\|`; Mount cleans a name by the same rule. |
| 54 | CheckDisc | R1 FS, R2 disc, R3 `VFS_CHECK_` (REPAIR 1, AT_MOUNT 2), R4 report buffer, R5 size | Anyone may check; repairing needs an administrator |
| 55 | FormatDevice | R1 device, R2 FS, R3 disc name, R4 flags (variant in bits 0-7; `VFS_FORMAT_BOOT_OK` `&100`), R5 report buffer, R6 size | Administrator only. Refused while anything on the device is mounted, and on the boot device unless `BOOT_OK`. |
| 56 | ReadPartitions | R1 whole device, R2 `vfs_partition_table_t*`, R3 size | R0 kernel's size. **Anyone.** |
| 57 | WritePartitions | R1 whole device, R2 table, R3 flags (`BOOT_OK`) | MBR, or GPT with both copies and the protective MBR. Administrator only. The Loader partition's extent may never change (&514). |
| 58 | Sectors | R1 device, R2 flags (WRITE 1, SYNC 2, RESCAN 4, `BOOT_OK`), R3 first sector, R4 count (at most 1 MB), R5 buffer | Raw sector I/O for disc images. Administrator only. |
| 59 | Lock | R1 node (0 for all with R2 2/3), R2 what (0 set, 1 test, 2 release, 3 release all), R3 type (READ 0, WRITE 1, UNLOCK 2), R4 first byte, R5 last byte (all ones: to the end), R6 owner, R7 domain | Byte-range locks for file servers, shared with POSIX `fcntl` locks. Set never waits (&4DC). |
| 60 | Discard | R1 device, R2 first sector, R3 count | TRIM. Privileged callers only. |
| 61 | OwnWork | R1 1 start, 0 end | While it lasts, buffers the module hands the kernel are checked as its own, not the calling program's. Nests. FileSwitch brackets each filing system entry with it |
| 62 | GrowQuery | R1 a partition's device | R0 1 if the "grow to fill the card" marker means this partition: its driver grows the filing system before mounting it for writing |
| 63 | GrowDone | R1 a partition's device | The marker is taken out |
| 64 | GrowRequest | R1 a whole device's name | Marker set: the next start grows its last partition. Administrator only. **Program-callable.** |
| 65 | DeviceDescribe | R1 device name, R2 `vfs_device_node_t*`, R3 size | R0 kernel's size, or 0 if no such device. The record is cut to R3. Version 2 (R3 at least `sizeof (vfs_device_node_t)`) adds a partition's `attributes` (GPT's 64 bits; for MBR bit 2 if active) and `part_name` (GPT's name, UTF-8); R3 of `VFS_DEVICE_NODE_V1_SIZE` gets version 1, the same bytes as before. `version` says which. **Program-callable.** |
| 66 | DeviceControl | R1 device name, R2 operation (`BLOCK_OP_`), R3 block, R4 size | The drive's driver does it (health, self-test, eject, lock); &566 NoDriveOp if it cannot. **Program-callable**; self-tests are an administrator's, eject and lock as DismountDisc |
| 67 | MediaChanged | R1 whole device, R2 its sectors now | For a driver: the medium was changed; announced removed and added again |
| 68 | MountFacts | R1 disc index, R2 buffer for the driver's name, R3 size | R0 next or 0, R1 `VFS_DRIVER_` flags, R2 driver version |
| 69 | KeepStore | R1 mount, R2 store directory node, R3 excluded nodes, R4 how many | The Bin: where a disc keeps removed objects. Privileged |
| 70 | KeepEvents | R1 buffer, R2 size, R3 flags | R0 records copied, R1 lost, R2 still waiting. Privileged |
| 71 | KeepRules | | What programs' removals are not kept. Privileged |
| 72 | KeyAdd | | Gives the kernel's key store a disc's or home's key; R0 a handle. Counted |
| 73 | KeyRemove | R1 handle | One use given back; the last wipes the key |
| 74 | KeyCrypt | R1 handle, data units | Encrypts or decrypts in place |
| 75 | KeyFind | R1 name | The handle of a key held |
| 76 | KeyEvict | R1 account | Every key of an account wiped (its last log-out) |
| 77 | KeyList | | Steps through the keys held, without the keys. **Program-callable** |
| 78 | QuotaGet | R1 "FS::Disc", R2 account (&FFFFFFFF own, &FFFFFFFE new accounts'), R3 `vfs_quota_t*` | R0 1 if quotas are on. **Program-callable** |
| 79 | QuotaSet | R1, R2, R3 limits | Administrator only |
| 80 | QuotaEnable | R1, R2 1 on (counted afresh) or 0 off | Administrator only |
| 81 | QuotaList | R1, R2 0 or last, R3 `vfs_quota_t*` | R0 next. Administrator only |
| 82 | PolicySet | R1 directory's full name, R2 24-byte policy | Encrypts an empty directory's tree from now on |
| 83 | PolicyGet | R1, R2 24 bytes | R0 1 if encrypted, R1 1 if its key is held |
| 84 | KeepUsage | | Bytes a disc's store holds, and the answer to a write that found it full |
| 85 | XAttrGet | | A node's extended attribute, for a module |
| 86 | XAttrList | | Lists a node's extended attributes |
| 87 | XAttrSet | | Gives a node an extended attribute |
| 88 | XAttrRemove | | Takes one away |
| 89 | ChangeFeed | R1 reason (READ, WAKE, MARK, CLOSE) | FileSwitch's queue of changes it did not make (POSIX programs, servers), for its upcalls |

Full register entries for every reason that `Sources/Kernel/SWIs` defines (0 to 26,
32 to 61 and 69 to 89) are in volume 1, chapter 11, generated from that file. Reasons
62 to 68 are defined only in `Sources/Lib/KernelLib/h/vfs`, the enumeration this table
follows; all are implemented in `Sources/Kernel/c/osvfs`. Encryption (72 to 77, 82,
83) and quotas (78 to 81) are described in chapter 15.

#### Reasons a program may call

The following reasons copy names and figures out and take no kernel
pointer, so a program (such as a Filer or the Discs page) may call
them:

- 42 MountNames
- 48 MountDevice
- 49 DeviceNames
- 50 DeviceStats
- 51 DeviceIdentity
- 52 DismountDisc
- 53 NameDisc
- 54 CheckDisc
- 55 FormatDevice
- 56 ReadPartitions
- 57 WritePartitions
- 58 Sectors
- 64 GrowRequest
- 65 DeviceDescribe
- 66 DeviceControl
- 77 KeyList
- 78 QuotaGet

Reasons 52, 53, 54 (repair), 55, 57, 58 and 64 then check administrator
rights (&46F). `h/vfs` says a program may call 68 MountFacts, but the test does not
let it through: a program's call gives &44E. The list is the test at the top of `swi_vfs` in
`Sources/Kernel/c/osvfs`.

#### Errors

All carry a POSIX errno for OS_Path/CLib (`Sources/Kernel/SWIs`).

| Number | Name | errno | Meaning |
|---|---|---|---|
| &440 | BadDriver | EINVAL | Not a filing system driver this kernel knows |
| &441 | DriverExists | EEXIST | That filing system driver is already added |
| &442 | TooManyDrivers | ENOMEM | Too many filing system drivers |
| &443 | NoSuchDriver | ENOENT | Filing system driver not known |
| &444 | DiscsMounted | EBUSY | The driver still has discs mounted |
| &445 | DiscExists | EEXIST | That disc is already mounted |
| &446 | NotMounted | ENODEV | Disc not mounted |
| &447 | DiscInUse | EBUSY | That disc is in use |
| &448 | NoMemory | ENOMEM | Not enough memory for the filing system |
| &44E | NotPrivileged | EPERM | OS_VFS is for modules, not programs |
| &44F | BadReason | EINVAL | Bad OS_VFS call |
| &46F | NotAdministrator | EPERM | Only an administrator can do that |
| &4D5 | DiscNotPresent | ENODEV | Disc not present |
| &50D | NoDiscOp | ENOTSUP | The filing system cannot do that to a disc |
| &50F | BootDisc | EBUSY | Cannot rename the disc the computer is running from |
| &510 | Running | ETXTBSY | The file is code a running program is using: write a new file and rename it over |
| &512 | BootDevice | EBUSY | Cannot format the device the computer is running from without typing its name |
| &513 | BadPartitions | EINVAL | The device's partitions cannot be written |
| &514 | LoaderPartition | EPERM | The Loader partition is never moved, resized or deleted, nor written over |
| &515 | BootPartitions | EBUSY | Cannot change the boot device's partitions without typing its name |

The file errors &113, &40F, &410, &411, &413, &0C1, &0B0 and &1EA
are as in 5.30. Disc errors use the `&100xx` form (&B4 directory not
empty, &C2 open, &C3 locked, &C4 exists, &C6 disc full, &CC bad name,
&E1 file too big).

## Service calls

| Service | Number | Status | Meaning |
|---|---|---|---|
| Service_BlockDeviceAdded | &81C40 | **New** | A block device or partition was added. Format drivers probe and mount. |
| Service_BlockDeviceRemoved | &81C41 | **New** | It is going. Format drivers call `OS_VFS 44` (DismountGone). |
| Service_DiscDismounted | &7D | **5.30** | Issued by a driver's `dismount` with "FS::Disc", as FileCore's `*Dismount` does |

Source of the numbers: `Sources/Lib/KernelLib/h/services`; the
register is `Doc/Plans/Allocations` section 5.

## Programmer notes

- **Writing a format driver.** Copy RAMFS (`Sources/FileSys/RAMFS/c/driver`)
  for a simple in-memory format, or FatFS for a block-device format
  with hot-plug. Claim `Service_BlockDeviceAdded`, probe the device
  with `OS_VFS 37`, then `OS_VFS 2` with `VFS_MOUNT_DEVICE`.
- **Never** call the block layer from inside a block driver's `read`
  or `write`.
- A driver that cannot keep its names stable under the VFS (a network
  disc, ResourceFS) must **not** set `VFS_DRIVER_NAME_CACHE`.
- **Replacing running code.** A program's image is mapped from the
  page cache, so writing over a file that a program is running from is
  refused with &510. Write a new file and rename it over the old one.

## Related

[FileSwitch](02-FileSwitch.md), [POSIX files](03-POSIX-Files.md),
[ADFS](04-ADFS.md), [Driver modules](11-Driver-Modules.md).
