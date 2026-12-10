# 0. How storage fits together

**New in RiscOS-64.** 5.30 stores files with FileSwitch and FileCore: FileCore is
one large module that every disc filing system (ADFS, SCSIFS, SDFS, RAMFS) is built
on. RiscOS-64 has **no FileCore**. It follows Linux instead: the kernel has a
small VFS core and a block layer, and everything that knows a disc format or a
piece of hardware is a module beside it. This chapter is the map. It says what
each layer is, where it lives, what happens to one request, how a disc comes to
be mounted, and which chapter to read to plug something in.

Status of the parts described here:

| Part | State |
|---|---|
| VFS core, block layer, sector cache, MBR and GPT scans, FileSwitch, POSIX files | in `main` |
| ExtFS, UFS, the BSD, Sun and Apple label scans (`c/partsub`), `BLOCK_SLICE`, `BLOCK_UNCACHED`, OS_VFS 54 and 55, RAID | in development (branch `tinst`, merged into this manual's branch `tprm` so the cited paths exist) |

## Overview

### The layers, top to bottom

```mermaid
flowchart TB
  APP["Applications, the Filer, the Discs page, shells and Linux programs"]
  subgraph FRONT["Front ends: two ways of naming the same files"]
    direction LR
    RO["RISC OS file SWIs: OS_File, OS_Find, OS_GBPB, OS_Args, OS_BGet, OS_FSControl<br/>FileSwitch module, claiming FileV, FindV, ArgsV, GBPBV, FSCV"]
    PX["POSIX: OS_Path (&88) and OS_Descriptor (&87)<br/>in the kernel, beside FileSwitch"]
  end
  VFS["Kernel VFS core, OS_VFS (&80): mount table, nodes, open files,<br/>name cache, page cache, inotify, byte-range locks"]
  subgraph FD["Format drivers: modules, each offering vfs_driver_t"]
    direction LR
    F1["ADFS (G and older)"]
    F2["FatFS, NTFS"]
    F3["ExtFS, UFS"]
    F4["RAMFS, ResourceFS, PipeFS, ProcFS, ArchiveFS"]
    F5["Remote: SMB, NFS, SFTPFS, WebDAV, CloudFS, ShareFS, MTPFS"]
  end
  BC["Block cache (sector cache): one per whole device, 512-byte sectors, write-back"]
  subgraph BL["Block layer in the kernel: block devices, partitions, slices"]
    direction LR
    PS["Partition scan: MBR, GPT (c/block); BSD, Sun, Apple labels (c/partsub)"]
    RD["RAID: stacked, a block driver that is also a client of the layer"]
  end
  subgraph BD["Block drivers: modules, each offering block_driver_t"]
    direction LR
    B1["SD card, eMMC"]
    B2["NVMe, VirtIO block"]
    B3["USB mass storage"]
    B4["Loop (image file)"]
    B5["RAID arrays (MD0 ...)"]
  end
  HAL["HAL and hardware: SD controller, PCIe, USB host, DMA"]
  APP --> RO
  APP --> PX
  RO -->|OS_VFS| VFS
  PX -->|vfs_* calls| VFS
  VFS -->|C calls, any CPU, no RISC OS lock| FD
  F2 -->|OS_VFS BlockRead, BlockWrite| BC
  F3 --> BC
  F1 --> BC
  BC --> BL
  BL -->|read, write, flush, discard| BD
  RD -.->|uses member devices as a client| BC
  BD --> HAL
```

RAMFS, ResourceFS, PipeFS and ProcFS keep their objects in memory (or compute
them) and never touch the block layer. The remote filing systems talk to the
network. Every format driver sits on the same VFS table whatever it stores.

| Layer | Where it lives | Source |
|---|---|---|
| Front end 1: RISC OS file SWIs | the FileSwitch module, which claims the file vectors | `Sources/FileSys/FileSwitch` (`c/module`, `c/osfile`, `c/fspath`) |
| Front end 2: POSIX files | kernel | `Sources/Kernel/c/ospath`, `c/osdescriptor` |
| VFS core and OS_VFS | kernel | `Sources/Kernel/c/vfscore`, `c/vfsfile`, `c/osvfs`, `c/namecache`, `c/pagecache` |
| Format drivers | modules | `Sources/FileSys/*`, `Sources/Networking/*` |
| Block cache | kernel | `Sources/Kernel/c/blockcache` |
| Block layer, partition scans | kernel | `Sources/Kernel/c/block`, `c/partsub`, `c/parttable` |
| RAID | module | `Sources/HWSupport/RAID` |
| Block drivers | modules | `Sources/HWSupport/SDCard`, `NVMe`, `USB` (`c/storage`), `VirtioBlk`; `Loop` is in the kernel (`block_add_loop`) |
| HAL | firmware-specific code under the kernel | [chapter 10](10-HAL.md) |

### What is in the kernel and what is a module, and why

The rule is Linux's: the kernel holds only what it needs to start itself and what
every filing system shares. Everything that knows one format or one piece of
hardware is a module.

**In the kernel:**

- *The VFS core* (`vfscore.h`, `vfsfile.h`). The kernel has to load programs and
  modules from discs itself, the page cache reads through it, and the mount
  table, nodes and open files must be shared by all front ends. Its locking
  rules are written down in the header: a mount's *names lock* covers the shape
  of its tree, each node's *lock* covers its data, names before node, and
  neither is the RISC OS lock.
- *The block layer and the sector cache* (`block.h`, `blockcache`), for the same
  reason: the kernel reads discs to boot, and the cache serves every format and
  every driver with no change to either (the header of `c/blockcache` says so).
  It also owns partition scanning, so a format driver is handed a device that is
  already bounded: a driver cannot read past the end of its partition.
- OS_Path and OS_Descriptor, because POSIX names and descriptors are needed by
  the kernel's own program loader.

**In modules** (all SMP-safe, see [chapter 11](11-Driver-Modules.md)):

- every format driver, including ADFS (there is no FileCore beneath it);
- every block driver, including SD, USB mass storage, NVMe and RAID;
- FileSwitch, which only turns RISC OS names and calls into VFS calls.

The reasons are the project's rulings: a format driver or block driver crash
or update must not need a new kernel; a new storage medium must be addable by
someone outside the project with only the headers `vfs.h`, `block.h`'s public
part and a module skeleton ([chapters 9 and 13](09-Writing-a-Filing-System.md));
and drivers must be SMP-safe, so they take no RISC OS lock.

### The life of a request: one OS_File load

`OS_File 255` (load) of `ADFS::HardDisc.$.Work.Prog` into memory, traced from the
program to the sectors. The same call on ExtFS or UFS differs only at step 7.

```mermaid
sequenceDiagram
  participant P as Program
  participant K as Kernel SWI dispatch
  participant FS as FileSwitch
  participant V as VFS core
  participant D as Format driver
  participant B as Block layer and cache
  participant S as Block driver
  P->>K: OS_File 255, name, address
  K->>FS: FileV (RISC OS vector)
  FS->>FS: parse the name, find the disc (fs_path_resolve)
  loop each directory in the path
    FS->>V: vfs_lookup_attr(dir node, name)
    V->>D: lookup(disc, dir ino, name), get_attr (unless the name cache answers)
    D-->>V: ino, attributes
  end
  FS->>V: vfs_open(node, READ)
  V->>D: open (if the driver has one)
  FS->>V: vfs_read(file, offset 0, buffer, size)
  V->>D: read(disc, ino, data, offset, buffer, length)
  D->>B: OS_VFS BlockRead (sector, count, buffer)
  B->>B: sector cache hit? else read ahead
  B->>S: read(handle, sector, count, to)
  S-->>B: data, or an error pointer
  B-->>D: sectors
  D-->>V: bytes
  V-->>FS: done
  FS->>V: vfs_close
  FS-->>P: R0 object type, load, exec, length, attributes
```

1. The program issues SWI OS_File with R0 = 255, R1 the name, R2 the load
   address. The kernel's SWI dispatcher passes file SWIs to the **FileV**
   vector; FileSwitch claims it (`Sources/FileSys/FileSwitch/c/module`,
   `{ FileV, fsv_file }`). FileSwitch's calls run on any CPU with no RISC OS
   lock.
2. `c/osfile` handles reason 255 (the `case 12: case 14: case 16: case 255`
   branch): it finds the object with `fs_object_find` and calls
   `fs_object_load`.
3. `fs_object_load` (`c/fsobject`) calls `fs_path_new`, which resolves the name
   (`c/fspath`, `resolve_one`) one component at a time. Each component is a
   `vfs_lookup_attr` on the directory's node. If the name is relative, `Prefix$`
   and `File$Path` are applied first, as 5.30 does.
4. `vfs_lookup_attr` (`Sources/Kernel/c/vfscore`) takes the mount's names lock,
   asks the **name cache** (`c/namecache`; only for drivers with
   `VFS_DRIVER_NAME_CACHE`) and otherwise calls the driver's `lookup` and
   `get_attr` through `VFS_CALL`. It returns a counted `vfs_node_t`.
5. `fs_object_load` then calls `vfs_open` (`c/vfsfile`) with
   `VFS_OPEN_READ | VFS_OPEN_EXCLUSIVE` and FileSwitch's handle packed in bits
   8 to 15, and `vfs_read` at offset 0 for the whole length. The buffer is the
   program's and is checked with `memcheck` as that program sees it.
6. `vfs_read` takes the node's lock and calls the driver's `read`. A disc whose
   driver has `VFS_DRIVER_NAME_CACHE`, no `open` and no `STREAMS` flag, on a
   block device, reads through the node's **page cache** (`read_cached`,
   `read_through_cache` in `c/vfsfile`: ADFS is such a driver); any other
   driver's `read` is called directly.
7. The driver finds the file's sectors (for UFS: `c/file` and `c/map`) and
   reads them with `OS_VFS 37` (BlockRead, `c/osvfs`), which is `block_read`.
8. `block_read` (`c/block`) checks the range against the device or partition,
   counts the request in, and calls `blockcache_read` on the **whole device's**
   cache with the sector number moved by the partition's start. The cache keeps
   4 KB buffers of eight sectors, reads ahead, and on a miss issues one command
   to the driver (`c/blockcache`).
9. The **block driver's** `read(handle, sector, count, to)` fills `to` (memory in
   the kernel's contiguous staging area, so DMA is safe) and returns `NULL` or an
   error.
10. Back up: bytes to the driver, to the VFS, to FileSwitch, which closes the file
    (`vfs_close`) and puts the object's type, load and exec addresses and length
    in R0 to R5.

A write takes the same path down but ends at the sector cache: the data goes into
dirty buffers, the block worker writes them back about a second after the last
write, and `OS_Find 0` (close) and OS_Args 255 ask for `VFS_Sync`, which makes
the data reach the disc before they return (`c/vfsfile`, `vfs_sync`; `c/blockcache`).

### Mount discovery

A disc is not mounted by a command. It is mounted because something added a
block device, and format drivers recognise what is on it.

```mermaid
sequenceDiagram
  participant H as Hardware or module
  participant BD as Block driver
  participant BL as Block layer
  participant FD as Format drivers
  participant VC as VFS core
  participant UI as Filer and Discs page
  H->>BD: card inserted, stick plugged in, image opened
  BD->>BL: OS_VFS 32 AddBlock(block_driver_t) -> device "USB0"
  BL->>BL: name it, scan partitions (MBR/GPT, then BSD, Sun, Apple labels)
  BL->>FD: Service_BlockDeviceAdded &81C40: whole device first, then each partition
  FD->>FD: probe: read the superblock, exact test, refuse if not theirs
  FD->>VC: OS_VFS 2 Mount (fs, name, root ino, flags, device)
  FD->>FD: set Disc$Variant$FS$name
  UI->>VC: OS_VFS 42 MountNames about once a second, 49 DeviceNames
  UI->>UI: icon on the bar, row on the Discs page
  H->>BD: card or stick removed
  BD->>BL: OS_VFS 33 RemoveBlock(device)
  BL->>FD: Service_BlockDeviceRemoved &81C41: partitions first, whole device last
  FD->>VC: OS_VFS 44 DismountGone
  FD->>UI: Service_DiscDismounted &7D "FS::Disc"
```

- **Adding.** `block_add` (`c/block`) validates the driver table, names the device
  `<kind><n>` with the lowest free number (`SD0`, `USB0`, `Loop0`), logs it, applies
  any pending "grow the card" marker, scans the partitions, and then announces the
  whole device and each partition with `Service_BlockDeviceAdded` (R2 the device,
  R3 the whole device), in partition order, from the adding thread and outside the
  layer's lock, so a driver may read the device inside the call.
- **Scanning.** GPT first, then MBR (with the extended-partition chain), and for a
  partition of a BSD or Solaris type a label inside it; if there is no PC table at
  all, a Sun SMI label, then an Apple partition map; else the device is one volume
  (`block_scan`). [Chapter 13](13-Writing-a-Block-Driver.md) gives the details.
- **Probing.** Every format driver's service handler runs for every device
  (modules are called in module order). Each one must decide with a cheap, exact
  test, mount only what is its own, and say nothing for the rest. The kernel does
  not arbitrate between drivers: it only refuses a second disc with the same
  `FS::Disc` name (`&445`). Two drivers recognising one device would both try to
  mount it, so a probe is a magic number plus structure checks.
  [Chapter 9](09-Writing-a-Filing-System.md) lists what each in-tree driver tests.
- **Mounting.** The driver calls `OS_VFS 2` with `VFS_MOUNT_DEVICE` and the device,
  and may set `VFS_MOUNT_READ_ONLY`. It then sets the system variable
  `Disc$Variant$<FS>$<disc>`, which the Discs page reads.
- **What the user sees.** The Filer scans `OS_VFS 42` (MountNames) about once a
  second and puts an icon on the bar for each listed disc (a disc mounted at a
  directory, a hidden boot partition, an image's contents and a POSIX-only
  mount are not listed; `Sources/Desktop/Filer/c/filer`). The Discs page
  (`Sources/SystemRes/DesktopBoot/Configure/c/discmgr`) lists every block device
  with `OS_VFS 49` (DeviceNames), mounted or not.
- **Removal.** The driver for the hardware calls `OS_VFS 33` (RemoveBlock), which is
  never refused. The layer announces `Service_BlockDeviceRemoved` (partitions
  first, then the whole device) while the device can still be named. Each format
  driver calls `OS_VFS 44` (DismountGone) on its discs there, whether or not
  anything is using them: what still holds a node or file gets "Disc not present"
  (`&4D5`). Then each driver issues `Service_DiscDismounted` (&7D) with `FS::Disc`;
  the Filer closes that disc's windows and the icon goes. The layer waits (up to
  30 s) for requests already inside the driver, writes back what the cache holds
  while the driver will still take it, and frees the device
  (`block_remove`, `REMOVE_WAIT_CS`).

### Naming

| Form | Example | Used by |
|---|---|---|
| `FS::Disc.$.dir.file` | `ADFS::HardDisc4.$.Work.Prog` | RISC OS names: FileSwitch resolves `FS` and `Disc` against the VFS mount table (`vfs_find_mount`, names are matched case-insensitively) |
| `FS:$.dir.file` | `ADFS:$.Work` | the filing system's first (or current) disc |
| `/FS/Disc/dir/file` | `/ADFS/HardDisc4/Work/Prog` | POSIX names: `/` has one directory per mount (`c/ospath`, `vfs_find_mount(component, NULL)`) |
| `/FS/dir/file` | `/Resources/Apps`, `/proc/mdstat` | a filing system whose one disc has no name (`VFS_MOUNT_NO_DISC_NAME`) |
| `SD0`, `SD0/1`, `SD0/2a`, `MD0` | | block devices: the plumbing underneath, never typed in a path; named with `OS_VFS 34` and shown by `*Devices` and the Discs page |

The mapping between the two file-name forms is one table: the mount's `fs` and
`name` are both the RISC OS pair and the POSIX path's first two components. RISC
OS's dot becomes `/` and the file-type suffix convention applies as in the RISC
OS name ([chapter 3](03-POSIX-Files.md)). Where a format has no dot-free
names (FatFS, ExtFS, UFS), the driver shows a name's extension after a slash and
a `,xxx` suffix as a file type ([chapter 9](09-Writing-a-Filing-System.md)).
Disc names given to OS_VFS 53 (NameDisc) are 1 to 31 characters with no control
character and none of space, `.`, `:`, `$`, `/`, `&`, `@`, `^`, `%`, `\`, `#`, `*`,
`"`, `|` (`c/vfscore`, `bad_disc_char`; the comment above it omits `|`). Mount does
not apply that test: each driver cleans the label it found by its own shorter rule
(ADFS, FatFS and NTFS replace only space, `.`, `:`, `$`, `/`; ExtFS and UFS also `#`
and `*`), so a disc can mount with a name that NameDisc would refuse to set. A filing
system name is at most 15.

### Concurrency

- Format drivers, block drivers and FileSwitch are SMP-safe modules: their entries
  run on any CPU, several at once, without the RISC OS lock. Never wait for
  hardware holding that lock ([chapter 11](11-Driver-Modules.md)).
- The VFS core serialises for the driver: a mount's directory operations
  (`lookup`, `create`, `remove`, `rename`, `read_dir`) one at a time; an object's
  data operations (`read`, `write`, `truncate`, `set_attr`) one at a time per
  object but alongside other objects' and alongside directory operations;
  `get_attr` under either. A driver keeps its own volume lock for what is shared
  between objects (a free map, a cache of blocks): UFS and ExtFS take a per-volume
  ticket lock in every entry (`ufs_lock`, `c/module`).
- The kernel's locks, in order: mounts lock (a spinlock, held for list work only),
  then a mount's names lock, then a node's lock. The block layer has one lock for
  the device list, never held while a driver's `read` or `write` runs. The sector
  cache has `lock` (buffers) and `io` (one command at a time to a driver; `io`
  before `lock`). A block driver's `read` and `write` must **not** call the block
  layer ([chapter 13](13-Writing-a-Block-Driver.md)), except a driver marked
  `BLOCK_UNCACHED`, which is RAID.
- The block cache writes back a second after the last write, in runs of up to
  256 KB, and a writer that is 4 MB ahead waits (`c/blockcache`, `FLUSH_DELAY_CS`,
  `DIRTY_LIMIT`).

### Where to plug in

| To add... | Read | What you provide |
|---|---|---|
| a new disc format (a filing system on blocks) | [9. Writing a filing system](09-Writing-a-Filing-System.md) | a module with a `vfs_driver_t`, probing on `Service_BlockDeviceAdded` |
| a new kind of storage hardware or image | [13. Writing a block driver](13-Writing-a-Block-Driver.md) | a module with a `block_driver_t`, `OS_VFS 32` and `33` |
| a new partition scheme or label | [13](13-Writing-a-Block-Driver.md), "Partitions and slices" | code in `c/block` (a scan) or `c/partsub` (a label inside a partition), with a host test |
| a remote filing system | [8. Remote filing systems](08-Remote-Filing-Systems.md), then 9 | a format driver with no device (`vfs_driver_t` with `VFS_DRIVER_DISC_OPS` only) and a `*_Client` SWI shape |
| a RAID level or a stacked device | [16. RAID](16-RAID.md) | a block driver that reads its members through `OS_VFS 37` and `38` and is `BLOCK_UNCACHED` |
| a 5.30-style filing system module | [2. FileSwitch](02-FileSwitch.md) | `OS_FSControl 12` registers the module as a VFS driver of its own |

### Differences from 5.30's FileCore model

| | 5.30 | RiscOS-64 |
|---|---|---|
| Shared disc code | FileCore: the map, directories, buffering and the whole disc-op entry set are in one module, which each filing system module (ADFS, SCSIFS, SDFS) wraps | none: each format driver owns its format; the kernel shares only the VFS core and the block layer |
| What a driver gives the system | a FileCore filing system's entries (about forty, called through FileSwitch with R-registers) | one `vfs_driver_t` of C function pointers, called directly on any CPU |
| Device access | a low-level driver module (ADFS's, SCSIDriver, SDIODriver) with its own SWI numbers | a block driver module and `OS_VFS 32` to 40; the kernel names, partitions and caches it |
| Partitions | FileCore's own (ADFS hard disc zone and boot block, one disc per drive) | MBR, GPT and labels, scanned by the kernel; a partition is a device like any other |
| Disc buffering | FileCore's per-filing-system buffers | one sector cache in front of every device |
| Names of objects | FileCore directories only (10-character names) | whatever the format holds: 255-byte names (VFS_NAME_MAX) matched without regard to case |
| Hot-plug | SCSIFS and SDFS react to their own service calls (`Service_SCSIAttached`, `Service_SDIOUnitAttached`) | the block layer's `Service_BlockDeviceAdded` and `Removed` for every device |
| Object identity | disc addresses (indirect disc addresses) | an `ino` of the driver's choosing, never 0 |
| Metadata | RISC OS only: access, load, exec | RISC OS half and POSIX half (`vfs_attr_t`); `have` says which half the disc really holds |
| Disc operations (format, check, dismount, name) | FileCore's `*Format`, `*Verify`, `*Dismount`, `*NameDisc` | OS_VFS 52 to 55, implemented by the driver |
| Image filing systems | `OS_FSControl 35` | still supported, mounts the image's contents as a hidden mount |
| Secondary filing systems | `OS_FSControl 17`, `30` | refused: "registers with the VFS" |

Sources for this chapter: `Sources/Kernel/h/vfscore`, `h/vfsfile`, `h/block`,
`c/vfscore`, `c/vfsfile`, `c/block`, `c/blockcache`, `c/osvfs`;
`Sources/Lib/KernelLib/h/vfs`; `Sources/FileSys/FileSwitch/c/osfile`, `c/fsobject`,
`c/fspath`, `c/module`; `Doc/Interface/Discs`.

## Related

[The VFS core](01-VFS.md), [FileSwitch](02-FileSwitch.md), [POSIX files](03-POSIX-Files.md),
[Writing a filing system](09-Writing-a-Filing-System.md),
[Writing a block driver](13-Writing-a-Block-Driver.md).
