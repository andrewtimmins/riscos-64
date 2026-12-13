# 16. RAID

**New in RiscOS-64.** Software RAID is a module, `RAID`, that is both a client and
a driver of the block layer ([chapter 13](13-Writing-a-Block-Driver.md)): it reads
and writes member devices and presents each array as a block device of its own
(`MD0`, `MD1`, ...). No format driver knows about RAID: ADFS, FatFS, NTFS, ExtFS
and UFS mount an array as they mount any disc, and the array's partitions
(`MD0/1`) work. The on-disc format is md's version 1.2 superblock and write-intent
bitmap, so Linux's `mdadm` reads arrays made here and the other way round.

Source: `Sources/HWSupport/RAID` (`c/module`, `c/md`, `c/mdsuper`, `h/raid`,
`cmhg/RAIDHdr`), `Doc/Plans/RAID`. SWI chunk `&831C0`, registered in
`Doc/Plans/Allocations`. RAID is not a 5.30 module title.

## Introduction

Writing about this module needs three ideas:

- A **set** is the members that carry one array's UUID. The SWIs number sets from
  0; at most 8 sets exist (`MAX_SETS`, `c/module`). A set exists as soon as one of
  its members has been seen, running or not.
- An **array** is a running set: the module has added a block device `MD<n>` for it.
- A **member** is a block device (a whole device or a partition) holding md
  metadata. A member is `active` (a slot), a `spare`, `rebuilding` or `faulty`.

## Overview

```mermaid
flowchart TB
  FD["Format drivers: ADFS, FatFS, NTFS, ExtFS, UFS"]
  BL["Kernel block layer: OS_VFS 32 AddBlock kind MD, BLOCK_UNCACHED"]
  R["RAID module: levels, parity, bitmap, resync (worker thread)"]
  M1["member SD0, USB0, NVMe0, SD0/2 ... (cached as any device)"]
  FD --> BL
  BL -->|read, write, flush| R
  R -->|OS_VFS 37, 38, 43| M1
  PR["Service_BlockDeviceAdded / Removed, Service_PreReset"] --> R
```

The array's device is registered `BLOCK_UNCACHED`: the sector cache sends one
command at a time to a driver under one lock, and the array reads and writes its
members through the same cache, so a cached array would deadlock on itself
(`Doc/Plans/RAID` section 1). Members are cached normally, so reads and writes of
an array are still buffered and read ahead, one layer down.

### Levels

| Level | Members | Notes |
|---|---|---|
| RAID 0 | 2 or more, no spares | stripe, chunk 4 KB to 1 MB (default 512 KB); members cut to the smallest |
| RAID 1 | 2 or more | mirror; reads rotate over members in sync, writes go to all |
| RAID 5 | 3 or more | rotating parity, md's four layouts 0 to 3, default 2 (left-symmetric); one member may be missing |
| RAID 10 | 4 or more | 2 copies, md's near layout only (`0x102`); other layouts are refused |

Source: `c/md`, `md_create`. Not supported: reshape, RAID 4 and 6, linear and
multipath, far and offset RAID 10, write-behind, journal and PPL, bad block lists,
members whose sectors are not 512 bytes, v0.90 and v1.0/1.1 superblock placement,
partial re-add of a stale member (a stale member is rebuilt whole)
(`Doc/Plans/RAID` section 8).

### What a member must be

`member_refusal` (`c/module`) refuses a device that does not exist, cannot be
read, is itself an `MD` device, has sectors that are not 512 bytes, is read only,
is smaller than `MD_DATA_OFFSET` (2048 sectors) plus 4096 sectors, has a disc
mounted on it or on a device related to it (a partition or its whole device), or
is the Loader or boot partition.

### Format

md's version 1.2 superblock at sector 8 (4 KB) of the member, magic `0xA92B4EFC`,
data from `data_offset` (default 2048 sectors, 1 MB). The bitmap is md's: a
256-byte superblock (magic `"bitm"`) then one bit per bitmap chunk; the default
chunk is 1 MB, doubled until there are at most a million bits; on by default
for RAID 1, 5 and 10, not used for RAID 0. Every state change (a member
failing, being added, a clean stop) rewrites every member's superblock with
`events + 1`; a member whose events lag is stale and shows as a spare to be
rebuilt (`Doc/Plans/RAID` section 3).

### Behaviour

- **Assembly.** At module start and on each `Service_BlockDeviceAdded`, every
  device is read at sector 8; devices with one `set_uuid` form a set. A complete
  set starts at once. An incomplete set that could run degraded starts 20 seconds
  after its first member was seen (`WAIT_MS`), so a late USB disc is not left out;
  a member arriving later with current events joins in sync. `*RAIDAssemble` (or
  `RAID_Assemble`) starts sets now.
- **Degraded.** One log line and one notice ("Degraded array"). A member that
  errors, or is removed (`Service_BlockDeviceRemoved`), is marked faulty and the
  rest carry on; a write that fails on every member fails.
- **Spares.** `RAID_Add` writes the new member's metadata and, if the array is
  degraded, starts the rebuild at once; else it stays a spare and takes the next
  failure. A disc larger than the members is used up to the array's size.
- **Write hole.** Before a write touches a bitmap chunk whose bit is clear, the
  bit is set and the bitmap written to every member; only then does the data go.
  Bits are cleared lazily after the last write into the chunk and, with no write
  for `MD_IDLE_MS` (3000 ms), the array is marked clean. An unclean start resyncs
  only the dirty chunks (or everything with no bitmap) in the background; the array
  is usable at once. A RAID 5 both unclean and degraded cannot be mended by resync:
  it is assembled, a notice says so, and the owner checks it.
- **Background work** (resync, rebuild, scrub) runs in the module's worker thread
  (`OS_Worker`), 128 KB at a time (`MD_STEP_SECTORS` 256), sleeping between steps
  so the desktop stays responsive. `/proc/mdstat` shows progress.
- **Clean stop.** `Service_PreReset` (`&45`, sent by OS_Reset and `*Reboot`) stops
  every array: members flushed, bitmap cleared, superblocks marked clean.
  A power cut or a reset that sends no service leaves the array unclean and the
  next start resyncs it. `*RAIDStop` stops one: what is mounted on it is dismounted
  (the device is removed with `OS_VFS 33`), its data written and its discs marked
  clean.
- **Logging.** Every step is logged on the serial console (`say`, `c/module`).

### Who may change an array

Every call that changes anything requires an administrator: the caller's user id
is 0 or the caller is in group `wheel` (`caller_is_admin`, using `OS_Process 20`).
Others get &831C0 "Only an administrator may change RAID arrays". `RAID_Status`,
`RAID_Examine` and `RAID_Mdstat` are anyone's. The check is made inside each
operation (`NEED_ADMIN` in `do_create`, `do_assemble`, `do_stop_cmd`, `do_add`,
`do_remove`, `do_fail`, `do_scrub`, `do_delete`), not in the SWI dispatcher.

## Technical details

### Registers and structures

The definitions are in `Sources/HWSupport/RAID/h/raid` (the header Configure's
RAID page and ProcFS copy). All registers are 64 bits wide; strings are
zero-terminated.

```c
#define RAID_MAX_MEMBERS 24
#define RAID_NAME_MAX    36
#define RAID_FORCE          1u    /* RAID_Add: a disc holding another array's metadata */
#define RAID_CREATE_BITMAP  1u    /* raid_create_t.flags */

typedef struct {
  uint32_t level;                 /* 0, 1, 5 or 10 */
  uint32_t chunk_kib;             /* 4 to 1024; 0 the default (512; RAID 1 has none) */
  uint32_t layout;                /* RAID 5: 0 to 3; 0 the default (left-symmetric, 2) */
  uint32_t flags;                 /* RAID_CREATE_ */
  uint32_t ndisks, nspares;
  char     name[32];
  char     device[RAID_MAX_MEMBERS][16];   /* the active discs, then the spares */
} raid_create_t;
```

`raid_member_t`: `name[16]` (the block device), `state` (`RAID_M_NONE` 0, `SYNC` 1,
`REBUILD` 2, `SPARE` 3, `FAULTY` 4), `role` (slot, -1 for a spare), `sectors`,
`recovery` (sectors rebuilt), `errors`, `stale`.

`raid_info_t`: `number`, `flags` (`RAID_F_RUNNING` 1, `DEGRADED` 2, `BITMAP` 4,
`FAILED` 8, `CLEAN` 16, `STOPPED` 32, `WAITING` 64), `device[16]` (`"MD0"` while
running, else empty), `name[36]`, `state[24]` (`"clean"`, `"degraded"`,
`"rebuilding"` ...), `note[96]`, `level`, `chunk_kib`, `layout`, `raid_disks`,
`nmembers`, `action` (0 idle, 1 resync, 2 recover, 3 check, 4 repair), `sectors`,
`action_pos`, `action_total`, `mismatches`, `uuid[16]`, and `member[24]`.

### Errors

Numbered from the chunk's base (`h/raid`):

| Number | Name | Meaning |
|---|---|---|
| &831C0 | NotAdmin | Only an administrator may change RAID arrays |
| &831C1 | NoSuch | There is no (running) array, or it is already running |
| &831C2 | BadArg | Bad level, disc count, buffer too small, ... |
| &831C3 | Busy | A disc is already in an array or cannot be used (the text says why) |
| &831C4 | Failed | The engine refused; its reason is the text |
| &831C5 | NoDevice | No such disc |
| &831C6 | IO | An array that cannot be read or written (returned by the block device's `read`/`write`) |
| &831C7 | NoMemory | |
| &831C8 | BadSWI | No such RAID SWI |
| &831C9 | TooMany | Too many arrays (8) |

## Service calls

Handled by the module (`raid_service`, `RAIDHdr`):

| Service | Number | Use |
|---|---|---|
| Service_BlockDeviceAdded | `&81C40` | queue the device (R2) for a look at sector 8 by the worker |
| Service_BlockDeviceRemoved | `&81C41` | mark the member gone (`device_gone`) |
| Service_PreReset | `&45` | stop every live array cleanly |

## SWI calls

SWI chunk `&831C0`, `swi-decoding-table: RAID, Create Assemble Stop Add Remove
Fail Status Scrub Delete Examine Mdstat`. All new in RiscOS-64.

### RAID_Create (&831C0)

On entry R1 points at a `raid_create_t`. (R0 flags is not read.) On exit R0 is the
set number. Administrator only. The discs are erased. Refused (`&831C2`) unless
level is 0, 1, 5 or 10 and `ndisks` is at least 2 with at most 24 discs in all;
`&831C3` if a disc is already in a live array or `member_refusal` objects.
The array is made, registered with `OS_VFS 32` and announced like any device.

### RAID_Assemble (&831C1)

R1 set number, or -1 for every set not running. On exit R0 is how many were
started. With a set number, an error (`&831C4`, `&831C1`) if it could not be.
Administrator only.

### RAID_Stop (&831C2)

R1 set number. Stops the array cleanly and marks it stopped, so it is not
assembled again until asked. Administrator only.

### RAID_Add (&831C3)

R0 flags (`RAID_FORCE`), R1 set number, R2 pointer to a device name. Adds a spare
or the replacement for a failed member (rebuilt at once). The disc is erased.
Administrator only.

### RAID_Remove (&831C4)

R1 set number, R2 device name. Removes a failed member or spare and wipes its RAID
metadata. Administrator only.

### RAID_Fail (&831C5)

R1 set number, R2 device name. Marks a member failed; the array goes on degraded
and a spare takes its place if there is one. Administrator only.

### RAID_Status (&831C6)

R1 index (0 first), R2 buffer for a `raid_info_t`, R3 its size (at least
`sizeof(raid_info_t)`, else `&831C2`). On exit R0 is the set number of the first
set at or after R1, R1 the next index to ask for, or -1 at the end. R0 and R1 are
-1 if there was none. Anyone.

### RAID_Scrub (&831C7)

R0 mode: 0 check, 1 repair, 2 cancel; R1 set number. Compares every member
(mirrors against each other, RAID 5 parity against the data) and counts
mismatches; repair mends them. Needs a running array; administrator only.

### RAID_Delete (&831C8)

R1 set number. Stops the array and zeroes the RAID metadata (two sectors from
sector 8) of every member; the data cannot be found again. Administrator only.

### RAID_Examine (&831C9)

R1 device name, R2 buffer, R3 its size. On exit R0 is 1 if a superblock was found
and R3 the bytes of text written (an `mdadm --examine`-style description, or why
none was found). Anyone.

### RAID_Mdstat (&831CA)

R1 buffer, R2 its size. On exit R2 is the bytes written: `/proc/mdstat` in Linux's
format (Personalities, `md0 : active raid1 ...`, blocks, `[2/2] [UU]`, resync
progress). ProcFS calls it for `/proc/mdstat` (`Sources/FileSys/ProcFS/c/text`).
Anyone.

## * Commands

Defined in `cmhg/RAIDHdr`; every one that changes anything needs an
administrator. An `<array>` is the set number.

| Command | Syntax |
|---|---|
| `*RAIDStatus` | `*RAIDStatus [<array>]` |
| `*RAIDCreate` | `*RAIDCreate <level> <disc> <disc> [<disc> ...] [-Spare <disc>] [-Chunk <KB>] [-Name <name>] [-NoBitmap] -Yes` (without `-Yes` it says the discs will be erased) |
| `*RAIDAssemble` | `*RAIDAssemble [<array>]` |
| `*RAIDStop` | `*RAIDStop <array>` |
| `*RAIDAdd` | `*RAIDAdd <array> <disc> [-Force]` |
| `*RAIDRemove` | `*RAIDRemove <array> <disc>` |
| `*RAIDFail` | `*RAIDFail <array> <disc>` |
| `*RAIDScrub` | `*RAIDScrub <array> [-Repair \| -Cancel]` |
| `*RAIDDelete` | `*RAIDDelete <array> -Yes` |
| `*RAIDExamine` | `*RAIDExamine <disc>` |

## Programmer notes

- **Configure.** The Configure page "RAID" (`Sources/SystemRes/DesktopBoot/Configure/c/raidsetup`)
  uses these SWIs and reads state about every two seconds; non-administrators see
  everything and change nothing, and the module refuses them anyway.
- **Do not use an array's member devices directly** while it runs: the kernel does
  not stop you reading them, but writes to a member behind the module's back
  corrupt the array.
- **Dismount first.** A disc mounted on a device (or on a partition of it) cannot be
  made a member; `*RAIDStop` dismounts what is mounted on the array.
- **Linux interchange.** Arrays are md v1.2: `mdadm --examine` and `--assemble` read
  them and arrays made by `mdadm` are read here, including degraded
  (`Sources/HWSupport/RAID/test/interop`).
- **Journalling.** ADFS has no journal: a power cut mid-write leaves the volume
  half written even though the array resyncs (`Doc/Plans/RAID` section 9).
- **Status.** Proven on the host and in QEMU only (`Doc/Plans/RAID` section 9); not
  on a Pinebook Pro or a Pi board, and the view-only page for non-administrators
  was not clicked as one.

## Related

[Writing a block driver](13-Writing-a-Block-Driver.md), [Storage architecture](00-Storage-Architecture.md),
[Driver modules](11-Driver-Modules.md), [Other filing systems](07-Other-Filing-Systems.md) (ProcFS).
