# 13. Writing a block driver

**New in RiscOS-64.** In 5.30 each disc filing system had its own low-level
driver module with its own SWI numbers (ADFS's, SCSIDriver, SDIODriver). In
RiscOS-64 the hardware half of storage is a **block driver**: a module that can
read and write numbered sectors of something and gives the kernel one table,
`block_driver_t`. The kernel names the device, finds its partitions, caches its
sectors and announces it. No format driver knows which driver is underneath.
The formats are [chapter 9](09-Writing-a-Filing-System.md); the layers are in
[chapter 0](00-Storage-Architecture.md); the SWIs are in [chapter 1](01-VFS.md).

## Introduction

A block driver does four things: it fills in a `block_driver_t`, adds the device
with `OS_VFS 32` (AddBlock), serves `read` and `write` calls from any CPU, and
removes the device with `OS_VFS 33` (RemoveBlock) when the hardware goes. The
block layer does everything else, in the kernel (`Sources/Kernel/c/block`,
`c/blockcache`, `c/parttable`, `c/partsub`).

The drivers in the tree:

| Driver | Source | Kind (name prefix) | Flags |
|---|---|---|---|
| SD card | `Sources/HWSupport/SDCard` (`c/sd`) | `SD` (`SD0`) | `BLOCK_REMOVABLE` |
| eMMC | `Sources/HWSupport/SDCard` (`c/sd`, `emmc_driver`) | `eMMC` | read only if the part says so |
| USB mass storage | `Sources/HWSupport/USB` (`c/storage`) | `USB` | `BLOCK_REMOVABLE` |
| NVMe | `Sources/HWSupport/NVMe` (`c/module`) | `NVMe` | none |
| VirtIO block | `Sources/HWSupport/VirtioBlk` (`c/module`) | `VirtIO` | none |
| RAID array | `Sources/HWSupport/RAID` ([chapter 16](16-RAID.md)) | `MD` | `BLOCK_UNCACHED` |
| Loop (an image file) | in the kernel (`block_add_loop`, `OS_VFS 39`) | `Loop` | none |

## Overview

```mermaid
sequenceDiagram
  participant D as Block driver module
  participant K as Block layer (kernel)
  participant C as Sector cache
  participant F as Format drivers
  D->>K: OS_VFS 32 AddBlock(block_driver_t)
  K->>K: validate, name SD0, scan partitions
  K->>F: Service_BlockDeviceAdded (whole device, then each partition)
  F->>K: OS_VFS 37 BlockRead
  K->>C: read through the whole device's cache
  C->>D: read(handle, sector, count, to)
  D-->>C: NULL or an error
  D->>K: OS_VFS 33 RemoveBlock (medium gone)
  K->>F: Service_BlockDeviceRemoved
```

## Technical details

### The table

`block_driver_t` and its flags are in `Sources/Lib/KernelLib/h/vfs`
(`BLOCK_DRIVER_VERSION` 3):

| Member | Meaning |
|---|---|
| `version` | `BLOCK_DRIVER_VERSION`. The kernel accepts 1 to 3: a version 1 table has no `identify`, version 1 and 2 no `flush` or `discard` |
| `flags` | `BLOCK_READ_ONLY` 1 (`write` is NULL or the medium is protected), `BLOCK_REMOVABLE` 2, `BLOCK_UNCACHED` 4 (see below). `BLOCK_SLICE` 8 is set by the kernel only |
| `name` | the kind, which becomes the device name's prefix: `"SD"`, `"USB"`, `"Loop"` |
| `handle` | the driver's own pointer, passed back to every call |
| `sectors`, `sector_size` | size and sector size (a power of two) |
| `read(handle, sector, count, to)` | fills `to`; returns `NULL` or a pointer to a `_kernel_oserror` |
| `write(handle, sector, count, from)` | likewise; may be `NULL` for a read-only device |
| `identify(handle, to)` (version 2) | fills a `block_identity_t` (maker, model, revision, serial and `Label\tvalue\n` detail lines) for the Discs page's Info window from what was read when the device came: it must not talk to the hardware. Returns true, or the member is `NULL` |
| `flush(handle)` (version 3) | asks the device to put its own write cache on the medium; called by `OS_VFS 45` (Sync) after the sector cache has written back |
| `discard(handle, sector, count)` (version 3) | TRIM (`OS_VFS 60`) |

The table must stay valid while the device is added. `block_add` refuses a table
that has a version outside 1 to 3, no `read`, no `name`, or a sector size that is
not a non-zero power of two, with "BlockDriver:Not a block driver this kernel
knows" (`&449`, `c/block`).

### Rules for `read` and `write`

- They are called from any CPU and any thread, with no lock of the kernel's held
  except the sector cache's `io` lock. A driver takes its own lock and may wait
  (VirtioBlk uses a compare-and-swap lock that yields with `OS_Thread 4`
  while it spins).
- They **must not call the block layer** (`OS_VFS 37`, `38`, `43`) because the
  cache's `io` lock is held across the call and the nested call would wait for
  itself. The one exception is a `BLOCK_UNCACHED` driver.
- Sectors are numbered from 0 on the whole device. A driver never sees a
  partition: the kernel adds the partition's start and checks the bounds
  (`block_read`, `within`: "BlockRange:That is outside the device or partition",
  `&44B`).
- `count` may be many sectors. When the device is cached the buffer is the
  cache's staging area: physically contiguous pages of 256 KB, so a driver that
  does DMA can use it. When it is not cached (see below) the buffer is the
  caller's and need not be contiguous: copy through a bounce buffer, as
  VirtioBlk's 64 KB one does.
- Return an error pointer (a `_kernel_oserror` whose lifetime lasts until the
  caller has used it) for a failed transfer. A failed write-back is tried again
  five times in all over about two seconds and only then given up and reported to
  the next sync (`WRITE_TRIES`, `c/blockcache`), so an error that clears on its
  own need not be hidden by the driver.
- Return `NULL` after a medium has been taken out only if the transfer really
  worked: after `OS_VFS 33` the layer refuses everything with "Disc not present"
  (`&4D5`) before it reaches the driver.

### Sector sizes and the cache

The sector cache works in buffers of eight 512-byte sectors. A device whose
`sector_size` is not 512 is not cached and goes straight to its driver
(`blockcache_init`: `cached = cached && driver->sector_size == SECTOR_SIZE`).
The partition scan (`block_scan`) reads sector 0 into a 512-byte buffer and
gives up if the sector is larger, so **a device with a sector size over 512 has
no partitions found**: it is one volume. The RAID module accepts only 512-byte
members (`Doc/Plans/RAID` section 8) and VirtioBlk presents its device in 512-byte
units whatever its block size.

A write goes into the cache and reaches the driver about a second later in runs
of up to 256 KB. A driver that returns from `write` has therefore only been asked
to write what the cache decided to write back: expect bursts. Data that must be
on the medium when a call returns is forced through `OS_VFS 45` (Sync) or `43`
(BlockFlush), then your `flush`.

### BLOCK_UNCACHED: drivers that are clients of the layer

A driver that itself reads and writes other block devices (RAID reads its
members through `OS_VFS 37` and `38`) sets `BLOCK_UNCACHED`. The cache sends one
command at a time to any driver under its `io` lock; if the array were cached, its
write-back would hold that lock and wait on it again for the member (the hang
found on 09/12/2026, `Doc/Plans/RAID` section 1). An uncached device goes
straight to the driver and the members are cached as any device is.

### Adding and removing

Add the device when the medium is present:

```c
d->driver = (block_driver_t){ BLOCK_DRIVER_VERSION, 0, "VirtIO", d, d->sectors, 512, 0,
                              b_read, b_write, b_identify, b_flush, NULL };
e = _swix(OS_VFS, _INR(0, 1) | _OUT(0), (long)VFS_AddBlock, &d->driver, &dev);
```

(`Sources/HWSupport/VirtioBlk/c/module`, `add_disk`; the positional fields are
`version, flags, name, handle, sectors, sector_size, reserved` then the four
functions.) R0 on return is the device handle; keep it for removal. `block_add`
(`c/block`):

1. validates the table;
2. names the device `<kind><n>` with the **lowest free number** of that kind
   (`SD0`, `USB0`), so the first USB disc is `USB0` on every machine and a stick
   put back gets its old name; up to 100 of one kind (&44D "TooManyBlocks");
3. logs it on the serial console;
4. applies a pending "grow the card" marker (`c/growdisc`);
5. scans partitions (below);
6. announces the whole device and then each partition with
   `Service_BlockDeviceAdded` (`&81C40`, R2 device, R3 whole device), in partition
   order, from the adding thread, outside the layer's lock, so a format driver
   may read the device in the call.

On removal call `OS_VFS 33` from the driver's hot-plug handler
(`umass_detach` in `USB/c/storage`) and from module finalisation
(`vblk_final`). It is never refused. The layer sends `Service_BlockDeviceRemoved`
(`&81C41`) for each partition and then the device, while the device can still be
named; then it refuses new requests, waits for those already inside the driver
(up to 30 s, `REMOVE_WAIT_CS` 3000 centiseconds), writes back what the cache
holds if the driver will still take it, and frees the device. After `OS_VFS 33`
returns the driver may free its handle.

### Partitions and slices

A partition is a device of its own: name `<device>/<n>`, bounded and offset by
the kernel. `block_scan` (`c/block`):

1. a GPT first (a GPT disc also has a protective MBR, which must not hide the
   real partitions);
2. else an MBR, whose four entries are taken in order and whose extended
   partition (types `&05`, `&0F`, `&85`) is followed as a chain, stopped after 64
   steps;
3. a partition whose MBR type is `&A5` (FreeBSD), `&A6` (OpenBSD) or `&A9`
   (NetBSD), or the GPT BSD-label type, is searched for a BSD disklabel; `&82` and
   `&BF` for a Solaris x86 VTOC. Each slice becomes a device flagged
   `BLOCK_SLICE`, named `<partition><letter>` (`SD0/1a`);
4. a disc with no PC table: a Sun SMI label, then an Apple partition map;
5. else the device is one volume.

At most 64 partitions or slices are kept (`PARTITIONS_MAX`), and an entry whose
start or length runs off the device is ignored (`sensible`). Nothing in a table
is trusted. The label parsers are `Sources/Kernel/c/partsub` and the table
reader/writer `c/parttable` (also used by the Discs page, `OS_VFS 56`, `57`),
both pure C with host tests. A new partition scheme is code in one of these files
with a host test.

To rescan after the medium changed (a new table written, a stick rewritten) call
`OS_VFS 40` (BlockScan): old partitions are announced as removed and retired, new
ones announced as added.

### Statistics and identity

The layer counts requests that reach the driver, after the cache, per device and
per partition, in Linux's `/proc/diskstats` layout (`OS_VFS 47`, `50`;
`block_stats_t`); nothing is merged by the layer, so the merged counts are 0.
`OS_VFS 49` lists every device with its mount state for the Discs page.

### Loop devices

A file on any disc can be a block device: `OS_VFS 39` (AddLoop, R1 a VFS file)
returns a device made of it, kind `Loop`, 512-byte sectors, not cached (the file's
own device is). The file is held open while the device exists. A file under 512
bytes is refused (`&44B`).

## Service calls

| Service | Number | Direction | Meaning |
|---|---|---|---|
| Service_BlockDeviceAdded | `&81C40` | issued by the layer, R2 device, R3 whole device | probe and mount |
| Service_BlockDeviceRemoved | `&81C41` | issued by the layer, R2 device, R3 whole device | dismount |

## SWI calls

A block driver calls OS_VFS reasons 32 (AddBlock), 33 (RemoveBlock) and, when it
also needs to reach other devices, 34 to 38 and 43. See [chapter 1](01-VFS.md).

## * Commands

Block drivers add their own information commands, for example `*VirtioBlkInfo`
(`VirtioBlk/cmhg/VirtioBlkHdr`). The kernel's `*Devices` lists every device.

## Programmer notes

- **Everything is SMP-safe and takes no RISC OS lock** ([chapter 11](11-Driver-Modules.md)).
  Use your own locks and `OS_Thread`/futexes, not busy loops with interrupts off.
- **Log every step on the serial console** (modlog): the project requires that
  nothing is started or skipped silently. VirtioBlk says what it found and its
  size.
- **Do not rely on the cache's buffer alignment** for uncached or odd-sector
  devices; do rely on it for the staged case only if you set no flags that disable
  the cache.
- **A medium that goes away mid-request:** make the pending transfers fail or time
  out at once, so that `block_remove`'s wait is short; USB mass storage cancels
  its transfers when the stick is unplugged.
- **Error numbers:** the block layer's `&449`, `&44B`, `&44C`, `&44D` share numbers
  with the link errors in `Sources/Kernel/SWIs` (&449 NoLinks, &44B LinkDirectory,
  &44C TooManyLinks, &44D IsLink); test the SWI that failed, not only the number.
- **Test without hardware:** a loop device on an image file exercises the whole
  path (`OS_VFS 39`); the VirtIO driver does so under QEMU.

## Related

[Storage architecture](00-Storage-Architecture.md), [The VFS core](01-VFS.md),
[Writing a filing system](09-Writing-a-Filing-System.md), [Driver modules](11-Driver-Modules.md),
[RAID](16-RAID.md), [USB](12-USB.md).
