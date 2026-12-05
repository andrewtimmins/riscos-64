# FatFS (FAT and exFAT) and NTFS

**New in RiscOS-64.** These modules replace 5.30's DOSFS, which is an
image filing system. FatFS and NTFS mount whole partitions as discs.

## FatFS

| | |
|---|---|
| Filing system | `FatFS`, number 43 (`FAT_NUMBER`, `Sources/FileSys/FatFS/h/fat`) |
| Formats | FAT12, FAT16, FAT32 (`c/fat`, `c/dir`), exFAT (`c/exfat`, `c/exdir`) |
| Access | read and write; read only if the device is read only or the volume cannot be safely understood |
| Capabilities | `VFS_DRIVER_DISC_OPS`, `VFS_DRIVER_FORMAT_OPS` (no links, no xattrs, no FIFOs) |
| Source | `Sources/FileSys/FatFS/` (`c/module`, `c/name`, `c/time`, `c/fatcheck`, `c/exfatcheck`) |

### Behaviour

- **Mounting.** At start-up FatFS mounts every FAT partition on every
  block device. After that it follows `Service_BlockDeviceAdded` and
  `Service_BlockDeviceRemoved`. A disc is named by its volume label,
  or by its device if it has none.
- **File types.** These follow DOSFS's convention (`c/name`):
  - A name ending in `,xxx` (three hex digits) carries type `&xxx`.
    For example, `TestProg,e1f` is an ELF program.
  - A name with no suffix takes its type from a well-known extension
    (`txt` gives `&FFF`, and so on).
  - Anything else is data.
- **Creation time.** FAT's create timestamp is passed up as `btime`
  (`c/module`, around lines 246-260). OS_FSControl 64 and `statx` see
  it.
- **POSIX view.** The mode is derived from the RISC OS access bits. The
  owner is 0 and the link count is 1. `chown` gives EPERM.
- **Formatting.** `OS_VFS 55` with filing system FatFS: variant 0 is
  FAT32 and variant 1 is exFAT (`Sources/Lib/KernelLib/h/vfs`, the
  `format` comment).
- **Checking.** `OS_VFS 54` runs `c/fatcheck` or `c/exfatcheck`.
- **Firmware partitions.** On the Pi, the Loader (firmware) FAT
  partition is mounted at `$.!Boot.Loader` (`VFS_MOUNT_AT_DIRECTORY`).
  Another system's boot partition is mounted `VFS_MOUNT_HIDDEN`
  (`Sources/Kernel/c/bootpart`).

### * Commands

| Command | Meaning |
|---|---|
| `*FatFS` | Selects FatFS as the current filing system |
| `*FatFSMount` | Looks for FAT volumes and mounts any it finds |

## NTFS

| | |
|---|---|
| Filing system | `NTFS`, number 154 (`NTFS_NUMBER`, `Sources/FileSys/NTFS/h/ntfs`) |
| Access | **read only, deliberately**. Every disc is mounted `VFS_MOUNT_READ_ONLY`, and every changing operation also refuses itself. |
| Capabilities | `VFS_DRIVER_LINKS` (relative symbolic links), `VFS_DRIVER_DISC_OPS` |
| Source | `Sources/FileSys/NTFS/` (`c/volume`, `c/stream`, `c/lznt1`, `c/index`, `c/riscos`). This is the author's MultiFS NTFS code, relicensed Apache 2.0 for RiscOS-64. |

### Behaviour

From `c/riscos`:

- Files appear readable and locked, as FatFS shows a read-only volume.
- File types come from names, as on FatFS. Directories have no type.
- Hidden and system files are listed. The volume's own metadata files
  (records below 16) are not.
- Times go to the POSIX side to 100 ns. The data change, record change
  and access times all set `VFS_ATTR_TIMES`. Creation time is set as
  `btime`.
- **Reparse points.**
  - A symbolic link relative to its own directory becomes a VFS
    symbolic link.
  - Absolute links (to drive letters) and junctions are hidden.
  - Encrypted, deduplicated, WOF-compressed and cloud-placeholder
    files are listed but refuse to be read.

### * Commands

| Command | Meaning |
|---|---|
| `*NTFS` | Selects NTFS |
| `*NTFSMount` | Looks for NTFS volumes and mounts any it finds |

## Related

[The VFS core](01-VFS.md), [ADFS](04-ADFS.md), [POSIX files](03-POSIX-Files.md).
