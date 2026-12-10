# 14. ExtFS and UFS

**New in RiscOS-64.** Two format drivers for the file systems of Linux and the
BSDs, written as the other drivers are ([chapter 9](09-Writing-a-Filing-System.md)):
**ExtFS** (ext2, ext3 and ext4, filing system number 163) and **UFS** (UFS1 and
UFS2, number 164). Both read and write, offer links, FIFOs and extended
attributes, hold the POSIX half of an object's attributes exactly, and can format
a volume. Neither is in 5.30. This chapter says what they accept, how they name
and write, and what they do not do. Sources: `Sources/FileSys/ExtFS`,
`Sources/FileSys/UFS`, `Doc/Plans/ExtFS`, `Doc/Plans/UFS`, `Doc/Interface/Discs`.

Both were written from the published layouts and use no GPL or BSD source. The
tests use host tools (`mke2fs`, `debugfs`, `e2fsck`; NetBSD's `makefs`) as
oracles, not shipped.

## Introduction

| | ExtFS | UFS |
|---|---|---|
| Filing system name, module title | `ExtFS` | `UFS` |
| Filing system number | 163 (`EXT_NUMBER`) | 164 (`UFS_NUMBER`) |
| Error numbers | `&1A3xx` (`EXT_ERROR`) | `&1A4xx` (`UFS_ERROR`) |
| Root ino | 2 | 2 |
| Driver flags | LINKS, FIFOS, XATTRS, DISC_OPS, FORMAT_OPS, KEEPS_REMOVED | LINKS, FIFOS, XATTRS, DISC_OPS, FORMAT_OPS |
| Volumes at once | 8 (`VOLUMES`) | 8 |
| Commands | `*ExtFS`, `*ExtFSMount` | `*UFS`, `*UFSMount` |
| Variant variable | `Disc$Variant$ExtFS$<disc>`: `ext2`, `ext3` or `ext4` | `Disc$Variant$UFS$<disc>`: the variant text |
| Format makes | ext4 with a journal | UFS2 |
| Check | none: says so and points at `e2fsck` | read-only check of the group counts against the maps |

Sources: `c/riscos` (the tables), `c/module`, `cmhg/ExtFSHdr`, `cmhg/UFSHdr`.

## Overview

Each driver's core (everything but `c/module` and `c/free`) has no RISC OS code in
it: it reads and writes through `ext_block_read`/`ext_block_write`/`ext_block_flush`
(UFS: `ufs_block_*`), which the module wires to `OS_VFS 37`, `38` and `43`. The
host test runs the same code against images.

| File | What |
|---|---|
| `h/ext`, `h/ufs` | structures, constants, the API between the files |
| `c/volume` | mount, superblock, groups, block cache, transactions, unmount (UFS: superblock search, variants, commit) |
| `c/inode`, `c/alloc`, `c/map`, `c/file`, `c/dir`, `c/xattr` | inodes, allocation, extent trees and indirect blocks, data, directories, extended attributes |
| `c/journal` (ExtFS) | jbd2 replay and transactions |
| `c/mkfs` | Format |
| `c/check` (UFS) | Check |
| `c/riscos` | the `vfs_driver_t` operations: names, types, attributes |
| `c/module`, `c/free`, `cmhg/` | the module, mounting, the Free module's entry |

## Technical details

### Names, types and attributes

Both follow FatFS's convention ([chapter 9](09-Writing-a-Filing-System.md#names-and-file-types)):
a full stop in a name is shown as `/` to RISC OS (`notes.txt` is `notes/txt`); a
name ending in a comma and three hexadecimal digits carries a file type (`Prog,ff8`
is `Prog` of type &FF8); a name without one gets its type from a short list of
extensions, else &FFD (no type, written as no suffix). Only regular files are typed.
Neither driver keeps an extended attribute for the type. Because the type is part of
the name, `get_attr` and a type change need the driver's type cache (32768 entries,
4 ways) still to hold the file; if not, the file shows &FFD or its extension's type
(`Doc/Plans/ExtFS` gaps).

Attributes are the POSIX half exactly: mode, owner, group, link count, the three
times in nanoseconds (ext4 with its epoch bits, UFS2 with its nanoseconds) and the
creation time (ext4 inode `crtime`, UFS2 birth time), with `VFS_ATTR_MODE`, `OWNER`,
`LINKS`, `TIMES` and `BTIME` set. RISC OS's access bits are derived from the mode.
Character and block devices are shown as empty files (the VFS has no kind for
them); FIFOs and sockets are kept; hard links, symbolic links (fast and slow) and
extended attributes are offered.

### ExtFS: what it accepts

Mounted when the superblock's magic at offset 56 is `&EF53` (`parse_sb`,
`c/volume`). It reads ext2/3/4 with 32 and 64 bit descriptors, all inode sizes,
block maps and the full extent tree, linear and htree directories (an index is
read as the plain list it also is), xattrs in the inode and in blocks (EA inodes
read only), and flex_bg, meta_bg, sparse_super, huge_file, dir_nlink, large_file,
uninit_bg and metadata_csum (every checksum checked on read).

| Feature set | Result |
|---|---|
| unknown **incompatible** feature (inline_data, encrypt, casefold, compression, external journal, MMP and the rest) | mount refused |
| unknown **read-only-compatible** feature, bigalloc, quota, project, shared blocks, a volume marked in error, a read-only device, a journal it cannot use | mounted read only, reason in the log |

The kind shown on the Discs page is derived from the features (`kind_of`):
extents, 64bit or flex_bg incompatible features, or huge_file, dir_nlink or
metadata_csum read-only ones make it `ext4`; a journal alone `ext3`; else `ext2`.

**Writing.** Every operation is one transaction: the blocks it changes are held in
memory and written together; an operation that fails changes nothing. New files use
extents on a volume that has them. File data is written before the metadata that
reaches it (ordered mode). `e2fsck -fn` must say the image is clean after any run.

**Journal.** A volume with a journal is only ever written through it. On mount a
journal holding transactions is replayed (three passes, revoke records, checksum
v3 checked; the log says how many transactions were replayed). `needs_recovery`
is set while the volume is mounted writable and cleared when it is dismounted.
Each operation's blocks go to the journal as one transaction (descriptor, blocks,
commit), flushed, then to their places, flushed, and the journal is marked empty.
A journal that cannot be used (checksum v2, fast commits in use, an external one)
leaves the volume read only if the journal is empty and refuses it if not.

**Orphans.** The driver has `VFS_DRIVER_KEEPS_REMOVED`: a file removed while open
stays on the superblock's orphan list until `forget`, and a list left by a crash
is finished at the next writable mount.

**Adding to an htree directory** removes its index (with checksums, index blocks
become ordinary leaves) rather than rebalancing; removing leaves it alone. Lookup in
a big directory is a linear scan.

**Disc operations.** `name_disc` sets the label; a name over 16 bytes is refused
(`ext_err_bad_name`) although the kernel accepts up to 31 characters
(`x_name_disc`, `c/riscos`). `check` writes "ExtFS has no checker: run e2fsck on a
Linux computer" and returns an error. `format` (`ext_mkfs`, `c/mkfs`) makes
ext4: 1 KiB blocks under 512 MB and 4 KiB above; extents, huge_file, dir_nlink,
extra_isize, sparse_super, large_file, filetype, dir_index and ext_attr; a root
directory, lost+found and a journal (version 2, empty, 1024 to 8192 blocks); **no**
metadata_csum or uninit_bg, no flex_bg, no resize inode, no 64bit (so 16 TB at most).
`e2fsck -fn` accepts it, ExtFS mounts and writes it, and Linux mounts it.

### UFS: what it accepts

The superblock is looked for at byte 65536, 8192, 0 and 262144 (`sb_places`,
`c/volume`), in either byte order: magic `&011954` for UFS1, `&19540119` for UFS2.

| Variant | How recognised | Read | Write |
|---|---|---|---|
| UFS2, FreeBSD or NetBSD, either byte order | magic, `fs_sblockloc` | yes | yes |
| UFS1, 4.4BSD layout (FreeBSD, NetBSD, OpenBSD) | `fs_old_inodefmt` = 2 | yes | yes |
| UFS1, 4.3BSD layout (SunOS, NeXTSTEP, HP-UX, old BSD) | `fs_old_inodefmt` -1 | yes | no |
| UFS1, Solaris layout (SPARC and x86) | old layout, ids at 116 | yes | no |
| Apple UFS | UFS1 big-endian with a `LABL` label at 3584 | yes | no |

FreeBSD's UFS2 cannot be told from NetBSD's by the superblock, nor OpenBSD's UFS1
from FreeBSD's, so the Discs page says "FreeBSD/NetBSD" and so on. Superblock and
groups are checked before anything is believed (every offset and count is
bounds-checked: a damaged volume gives an error, never a fault).

**When a volume is read only** (`why_read_only`, `c/volume`; the reason is in the
log and on the Discs page): the device is read only; a layout that is not the
BSD one; Apple UFS; the volume was not shut down cleanly (`fs_clean` is not 1)
or is marked unclean or needing fsck (NetBSD's WAPBL shares that flag bit); a soft
updates journal (SU+J) with work pending; gjournal; check-hashes the driver does
not write (superblock, indirect blocks, directories); an old layout; or a
cylinder-group check-hash that does not come out as this driver computes it.
Soft updates itself is fine on a clean volume.

**Writing.** Every operation is one transaction, as in ExtFS. The fragment and
inode maps are the truth: a group's counts, its runs of free fragments, cluster
bitmap and sums, the summary area and the superblock's totals are worked out from
them for every group a transaction changed (`ufs_cg_finish`). A block shared by
several files' fragments is written fragment by fragment where it differs from when
it was read. The reserve `minfree` (5 to 8%) is kept, as FFS keeps it for
non-root users, and is what Free and `space` report.

**Clean flag.** Mounted for writing, `fs_clean` is cleared and written at the
first write (changed on 10/12/2026 from clearing at mount, so an untouched volume
survives a reboot clean; git log `f30d17a1e`). On dismount the removed-while-open
inodes are freed, the totals written and `fs_clean` set. A crash while mounted
leaves the volume not clean and the next mount is read only. There is no journal, so
a stop part way through one operation's writes is for `fsck_ffs` to mend; the volume
says so by not being clean. `check` with `VFS_CHECK_REPAIR` marks an unclean
volume clean only when its counts check out (`ufs_mark_clean`).

**Disc operations.** `check` (no repair) reports the volume's state and checks every
group's counts against its maps. `format` makes UFS2: block and fragment sizes
grow with the volume (8 KB and 1 KB under 128 MB, 16 KB and 2 KB under 1 GB, 32 KB
and 4 KB above), the superblock at 64 KB with a copy in each group, one inode for
every four fragments of data. Not run through FreeBSD's `fsck_ffs` (see below).

### Partition containers

BSD and Solaris systems put a label inside a partition, and SunOS and Apple discs
use no PC table. The kernel's scan (`Sources/Kernel/c/partsub`,
[chapter 13](13-Writing-a-Block-Driver.md#partitions-and-slices)) makes each slice a
block device flagged `BLOCK_SLICE`, so any format driver sees them as partitions:

| Container | Where | Slices |
|---|---|---|
| BSD disklabel | in an MBR partition of type `&A5` (FreeBSD), `&A6` (OpenBSD), `&A9` (NetBSD), or the GPT BSD-label type | up to 16, `a` to `p`, named `SD0/1a` |
| Sun SMI label | sector 0 of a SPARC Solaris or SunOS disc | 8 |
| Solaris x86 VTOC | sector 1 of an MBR partition of type `&82` or `&BF` | 16 |
| Apple partition map | blocks from 1, a disc with no PC table | Apple_UFS, Apple_HFS, others |

GPT's FreeBSD-UFS, NetBSD-FFS and Apple UFS partitions are already devices.
NeXT's disk label and BSD or Solaris containers in extended (logical) MBR partitions
are not read.

### The Discs page

The Discs page (`Sources/SystemRes/DesktopBoot/Configure/c/discmgr`) reads the
variant variables to show "ExtFS (ext4)" or "UFS (UFS2)", offers Format as ext4 and
UFS2 beside FAT32, exFAT and ADFS G behind the same confirmation and the
administrator check the kernel makes (`OS_VFS 55`), and names unmounted
partitions by type (Linux, FreeBSD, OpenBSD, NetBSD, Solaris, Apple UFS).

## Service calls

Both modules handle `Service_BlockDeviceAdded` (`&81C40`) by probing and mounting
the device in R2, and `Service_BlockDeviceRemoved` (`&81C41`) by `OS_VFS 44` on every
disc on it; on dismount they issue `Service_DiscDismounted` (`&7D`) with
`"ExtFS::<disc>"` or `"UFS::<disc>"` (`cmhg/ExtFSHdr`, `cmhg/UFSHdr`).

## SWI calls

None of their own. Files are reached through the ordinary file SWIs
([FileSwitch](02-FileSwitch.md)) and POSIX names `/ExtFS/<disc>` and `/UFS/<disc>`
([POSIX files](03-POSIX-Files.md)); disc operations through `OS_VFS 52` to `55`
([VFS](01-VFS.md)).

## * Commands

| Command | Meaning |
|---|---|
| `*ExtFS`, `*UFS` | select the filing system (`OS_FSControl 14`) |
| `*ExtFSMount`, `*UFSMount` | look again for volumes of that kind on every block device |

## Programmer notes

- **Tests are the reference.** `gmake -C Sources/FileSys/ExtFS/test test` and
  `UFS/test` run the host builds (UFS needs `makefs`, set `UFS_MAKEFS`). ExtFS: 431
  checks, 0 failures on 09/12/2026 (read of 16 feature combinations, write of 15
  with `e2fsck -fn` clean, journal stopped at about fifty places, 240 damaged images
  of each of four kinds). UFS's oracles are NetBSD's `makefs` images and `ufschk`,
  a checker written for the test and so by the same hand as the driver
  (`Doc/Plans/UFS`).
- **What was not proved.** No real FreeBSD, OpenBSD, Solaris, NeXT, HP-UX or Apple
  disc was available for UFS: variants other than NetBSD's are read only or untested,
  and the written FreeBSD-only fields (SU+J, check-hashes, UFS2 extended attributes
  are read only) are from the formats. Neither driver was run on a board when
  written (QEMU for ExtFS).
- **Not done (ExtFS):** inline data, encryption, casefolding, bigalloc and quota writing,
  fast commit, external journals, MMP, htree insertion, ACL translation (POSIX ACL
  xattrs are shown as stored), `mknod`, the lazy-init thread, a checker, and e2fsck's
  `orphan_file` feature (mounted if empty, read only if not). A block-mapped file of
  more than about 16 GB cannot be deleted in one transaction (4096 blocks of change).
- **Not done (UFS):** NeXT's disk label, journalled (WAPBL, gjournal) and unclean
  volumes for writing, snapshots, writing Solaris, 4.3BSD and Apple layouts.
- **Clock.** Times come from the machine's clock; QEMU has no real-time clock, so
  files made there were stamped 1970 plus uptime (`Doc/Plans/ExtFS`, gaps).

## Related

[Writing a filing system](09-Writing-a-Filing-System.md), [Storage architecture](00-Storage-Architecture.md),
[The VFS core](01-VFS.md), [FatFS and NTFS](05-FatFS-NTFS.md),
[Writing a block driver](13-Writing-a-Block-Driver.md).
