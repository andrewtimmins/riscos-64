# RAMFS and RAM discs

**Changed from RISC OS 5.30.** The filing system is `RAM`, number 23,
as in 5.30. RAMFS's SWIs, the support for several RAM discs, links,
FIFOs and tmpfs are new.

Source: `Sources/FileSys/RAMFS/` (`ReadMe`, `c/module` disc table, SWIs
and commands; `c/driver` the format driver; `c/store` dynamic areas;
`c/selftest`; `h/ramfs`).

## Overview

- **RamDisc0.** The machine's RAM disc. It exists only while a RAM
  disc size is configured: dynamic area 5 ("RAM disc"), `RamFSSize`,
  `*ChangeDynamicArea -RamFsSize`. This matches 5.30, where RAMFS
  starts only with a size configured.
- **No fixed size.** The disc grows as files are written, in 4 KB
  blocks, up to the limit. Area 5's size is RamDisc0's limit, and 0
  means no limit. The data lives in its own dynamic area, "RamDisc0
  files". That area starts small and is recreated at twice the size
  each time it fills.
- **Several RAM discs.** Up to eight, RamDisc0 among them (**New**).
  Each has its own dynamic area ("RAM disc \<name\>") and its own
  limit, and appears as its own disc (`RAM::Build`) with its own icon.
  Names are up to 10 characters.
  - A **person's** disc is owned by its maker: the root directory is
    mode 0700. It goes when the owner logs off
    (`Service_UserLoggedOff`, &81C44), unless it is kept. All of one
    person's discs together are limited by an allowance, which is a
    quarter of RAM unless an administrator sets it.
  - A **machine** disc is root's, mode 1777. Only an administrator may
    make one.
- **Links and FIFOs.** The driver keeps names and objects apart, so it
  has `VFS_DRIVER_LINKS` (hard links except to directories, and
  symbolic links) and `VFS_DRIVER_FIFOS`. An object's ino is its
  address.
- **tmpfs.** A second, POSIX-only disc uses the same code under a
  second driver table (`ramfs_tmpfs_driver`). It provides `/dev/shm`
  and, outside the desktop, `/tmp`, both mode 1777. Its blocks are in
  a dynamic area of its own, "tmpfs", which no one else may resize.

## SWI calls (New)

Chunk `&81F40` (RiscOS-64's own). Errors are numbered from `&81F40`.
The module is SMP-safe (`module-is-smp-safe`), and the SWIs may be
called by programs and modules from any thread. Every SWI except
SelfTest and Save takes the disc-table mutex. Rights are those of the
caller's task (owner or administrator).

### RAMFS_Create (&81F40)

Makes a RAM disc.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | disc name (ends at the first control character or space) |
| | X1 | limit in bytes (0: none; a person's disc needs one) |
| | X2 | flags: `KEEP` 1, `MACHINE` 2, `BOOT` 4, `LOGIN` 8, `OWNER` 16 (X3 names the owner; administrator only), `IFABSENT` 32 (no error if the caller's disc of that name exists) |
| | X3 | owner uid, with `OWNER` |
| On exit | X0 | slot |

### RAMFS_Remove (&81F41)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | disc name |
| | X1 | bit 0: force (remove even if it holds files) |

Refused while anything has a file open on the disc.

### RAMFS_Enumerate (&81F42)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | slot to start from (0 first) |
| | X1 | pointer to a 64-byte block |
| On exit | X0 | the next slot to ask for, or -1 at the end |

The block:

| Offset | Size | Field |
|---|---|---|
| +0 | 16 | name |
| +16 | 8 | bytes in use |
| +24 | 8 | limit (0 none) |
| +32 | 4 | owner uid |
| +36 | 4 | flags (as Create, plus `FIRST` 256 for RamDisc0 and `DOOMED` 512 for a disc waiting to go) |
| +40 | 8 | objects |
| +48 | 4 | slot |
| +52 | 8 | the area's maximum |

### RAMFS_SetLimit (&81F43)

X0 is the disc name and X1 the limit in bytes.

### RAMFS_Rename (&81F44)

X0 is the disc name and X1 the new name. Refused while anything has a
file open on the disc.

### RAMFS_SetFlags (&81F45)

X0 is the disc name, X1 the flags to clear and X2 the flags to set.

- A person's disc may change `KEEP` and `LOGIN`.
- A machine disc may change only `BOOT`, and only by an administrator.
- RamDisc0 cannot be changed.

### RAMFS_Allowance (&81F46)

| | Register | Meaning |
|---|---|---|
| On entry | X0 | 0 to read, 1 to set (administrator only) |
| | X1 | the new allowance in bytes, for X0 = 1 |
| On exit | X1 | allowance |
| | X2 | what the caller's discs' limits add up to |
| | X3 | 1 if the caller is an administrator |

### RAMFS_Save (&81F47)

Writes the machine discs, the boot discs and the allowance to
`Choices:Boot.PreDesk.RAMSetup`. Administrator only.

### RAMFS_SelfTest (&81F48)

Runs the self-test on discs of its own. Returns X0 = result. Called
by `*SelfTest` (`Sources/Kernel/c/testramfs`).

## * Commands

| Command | Status |
|---|---|
| `*Ram` | **5.30**: selects RAM |
| `*RAMDiscs` | **New**: lists the discs (name, use, limit, owner, keeping) |
| `*RAMDiscAdd <name> [-limit <size>] [-keep] [-machine] [-boot] [-login] [-ifabsent]` | **New**: sizes in MB unless they end in K, M or G |
| `*RAMDiscRemove <name> [-force]` | **New** |
| `*RAMDiscLimit <name> <size>\|None` | **New** |
| `*RAMDiscName <name> <new name>` | **New** |
| `*RAMDiscAllowance [<size>]` | **New** |
| `*RAMDiscSave` | **New** |

## Service calls

| Service | Use |
|---|---|
| Service_UserLoggedOff (&81C44, **New**) | R2 uid, R3 user name: that person's unkept discs are removed |
| Service_MemoryMoved (**5.30**) | Area 5 resized: RamDisc0's limit follows |

## Related

[The VFS core](01-VFS.md), [POSIX files](03-POSIX-Files.md). The
Configure Discs page's RAM discs section uses these SWIs.
