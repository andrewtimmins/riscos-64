# ExtFS: ext2, ext3 and ext4

State at 15/12/2026: Built: the ExtFS module (Sources/FileSys/ExtFS); see
PRM 4.14.

Andy, 09/12/2026: "we need to support ext3/ext4 - can we implement ExtFS
please".  A format driver module on the VFS core, beside FatFS and NTFS
(`Sources/FileSys/ExtFS`).  Filing system name ExtFS, number 163 (free in
5.30's hdr.FSNumbers; Doc.Plans.Allocations 8), errors &1A3xx.

## Licence

Apache 2.0.  Nothing is copied or adapted from the Linux kernel,
e2fsprogs, lwext4 or any other GPL source.  The format is a fact and is
written from kernel.org's "ext4 Data Structures and Algorithms"; e2fsprogs
is used only as the oracle in tests (mke2fs, debugfs, e2fsck run as
programs on the host).

## Layout

| file | what |
|------|------|
| h.ext | structures, constants, the API between the files |
| c.crc | CRC-32C and CRC-16 |
| c.volume | mount, superblock, group descriptors, block cache, transactions |
| c.journal | jbd2: replay, and writing a transaction |
| c.alloc | block and inode bitmaps, counts |
| c.inode | inode fields, checksum, times, allocation of a new one |
| c.map | extent trees and indirect blocks |
| c.file | read, write, truncate, symbolic links |
| c.dir | directories (linear and htree), adding and removing entries |
| c.xattr | extended attributes, in the inode and in a block |
| c.riscos | the vfs_driver_t operations; names, types, attributes |
| c.module, c.free, cmhg | the module, mounting, the Free module's entry |
| test | host build (c.host), images and checks (extfstest) |

The core (everything but c.module and c.free) has no RISC OS in it: it reads
and writes through `ext_block_read`, `ext_block_write` and
`ext_block_flush`, so the host test runs the same code against images.

## Decisions

* **Features.** Read: ext2/3/4, 32 and 64 bit descriptors, all inode
  sizes, extra_isize, block maps and the full extent tree, linear and htree
  directories (an index is read as the plain list it also is), fast and slow
  symbolic links, xattrs in the inode and in blocks (and in EA inodes, read
  only), flex_bg, meta_bg, sparse_super, huge_file, dir_nlink, large_file,
  uninit_bg and metadata_csum (every checksum checked on read).
  **Unknown INCOMPAT features refuse the mount** (inline_data, encrypt,
  casefold, compression, an external journal, MMP and the rest);
  **unknown RO_COMPAT features mount read only**, as do bigalloc, quota,
  project, shared blocks, a volume marked in error and a device that is
  read only.
* **Names and types.** As FatFS: RISC OS has the full stop as its
  separator, so `notes.txt` is `notes/txt`; a name ending `,xxx` carries the
  file type (`Prog,ff8` is `Prog` of type &FF8); a name without one gets its
  type from a short list of extensions, else &FFD.  Only regular files are
  typed.  Our other drivers keep no xattr for it, and nor does this.
* **POSIX.** Mode, owner, group, links, the three times (nanoseconds, with
  the epoch bits) and the creation time are given exactly (`VFS_ATTR_*`);
  RISC OS's access bits are derived from the mode (ADFS G's rule).  FIFOs
  and sockets are kept; character and block devices are shown as empty
  files (the VFS has no kind for them).  Hard links, symbolic links and
  xattrs are `VFS_DRIVER_LINKS`, `VFS_DRIVER_XATTRS`.
* **Writing.** Every operation is one transaction: the blocks it changes
  are held in memory and written together; an operation that fails changes
  nothing.  New files use extents on a volume that has them, block maps
  otherwise.  Group descriptors, bitmaps, superblock counts and every
  checksum are kept right; `e2fsck -fn` must say the image is clean after
  any run.  File data is written before the metadata that reaches it
  (ordered mode).
* **Journal.** A volume with a journal (ext3, ext4) is only ever written
  through it.  On mount a journal holding transactions is replayed (three
  passes, revoke records, checksum v3 checked); the needs_recovery flag is
  set while the volume is mounted writable and cleared when it is
  dismounted.  Each operation's blocks are written to the journal as one
  transaction (descriptor, blocks, commit), flushed, written to their
  places, flushed, and the journal marked empty, so the journal holds a
  transaction only while it is being put in place.  A journal this cannot
  use (checksum v2, fast commits in use, an external one) leaves the volume
  read only if it is empty and refuses it if it is not.  Never written
  without it.
* **Orphans.** A file removed while open is on the superblock's orphan list
  until the VFS core says nothing has it (`forget`); a list left by a crash
  is finished at the next writable mount.
* **Adding to an htree directory** takes its index off (the flag; with
  checksums its index blocks are made ordinary leaves) rather than keep a
  tree this driver would have to rebalance.  Removing leaves it alone.

## Phases

1. Read only: mount, groups, inodes, maps, directories, symbolic links,
   xattrs, checksums; host tests against mke2fs images.
2. Write: allocation, extents and block maps, directories, links, xattrs,
   attributes; journal replay and journalled writing; host tests with
   `e2fsck -fn` after each run, crash and replay tests, corruption tests.
3. The module, the Discs page (ext partitions recognised and mounted),
   QEMU: mount, browse in the Filer, copy both ways, dismount, `e2fsck`.
   "Format as ext4" only if time allows.

## Not done

Inline data, encryption, casefolding, bigalloc and quota writing, fast
commit, external journals, MMP, htree insertion (an indexed directory that
is added to is de-indexed), ACL translation (POSIX ACL xattrs are shown as
stored), `mknod` of devices (the VFS has none), the lazy-init thread.

## Results (09/12/2026, branch textfs)

Host (`gmake -C Sources/FileSys/ExtFS/test test`, address and undefined
behaviour sanitisers, oracle mke2fs, debugfs and e2fsck 1.47.0): 431
checks, 0 failures.

* **Read**, 16 feature combinations (ext2, ext3, ext4; 1, 2 and 4 KiB blocks;
  inode sizes 128, 256, 512; 32 and 64 bit; with and without
  metadata_csum, uninit_bg, flex_bg, meta_bg, extents, journal, dir_index;
  many small groups) against a tree that mke2fs -d copied in (several
  thousand files, 2000 in one directory, sparse and large files, links,
  FIFOs, typed names): every name, size, mode, link count, mtime, type and
  content CRC. Indexed directories (e2fsck -fD) with and without
  checksums.
* **Write**, 15 combinations, a random workload of 250 operations each
  (create, write at and past the end, truncate, remove, rmdir, rename and
  move of files and directories, hard and symbolic links, chmod, chown,
  utimes, xattrs of every size, type changes, FIFOs): `e2fsck -fn` clean
  after the run and after a remount, the walk equal to the model, and
  debugfs (not this driver) reading sixty of the files back byte for byte.
  Adding to an indexed directory, a full volume (Disc full and no inodes
  left, then e2fsck clean).
* **Journal**, five volumes (ext4 with and without checksums, 1 KiB blocks,
  ext3, and a version 3 journal checksum): the machine stopped after each
  of about fifty places in a run of fifteen operations; the volume is then
  mounted (journal replayed) and e2fsck -fn is clean and the volume is one
  of the states between operations, never another; stopped just after a
  commit, the replay agrees with e2fsck's own; a journal made by debugfs
  (several transactions, revoke records, with and without checksums)
  replays to the same blocks as e2fsck's replay.
* **Damage**, 240 flipped-byte images of each of four volume kinds (read
  and written), and truncated images: no fault, no hang; a volume larger
  than its device, a bad superblock, group descriptor or inode checksum is
  refused or reported.

QEMU (Doc.Testing.QEMU, instance 3, RQ_HOME qemu-extfs, ext4 image attached
as a USB stick, the driver loaded with *RMLoad): mounted as ExtFS::ExtTest;
the Filer shows it with typed names; the Discs page lists it with the
ext2/3/4 key; a 3 MB file copied both ways with *Copy (byte for byte equal
by debugfs), files made by rd put, *CDir, *Rename, *SetType, *Delete and by
Dash (`/bin/sh`: redirections, `read`, `test`) through /ExtFS/ExtTest;
`*RMKill ExtFS` dismounts and clears needs_recovery; e2fsck on the host is
clean. Screenshots: /projects/riscos-64/qemu-extfs/shots (filer3, filer4,
discs4, discs9).

## Gaps

* Not run on a real board (the boards were away); USB timing, real-clock
  stamps (QEMU has no RTC, so new files there are stamped 1970 plus uptime).
* Added to the Pi and Pinebook image lists (Images/*/GNUmakefile) but those
  images were not built here; the module was loaded by hand.
* A file's RISC OS type is in its name; get_attr and a type change need the
  type cache (32768 entries, 4 ways) to still hold the file, and show &FFD
  or the extension's type if it does not. &FFD is "no type" and is written
  as no suffix; the type is then the extension's on the next read.
* Lookup in a big directory is a linear scan (an htree is read as a list).
* Deleting a block-mapped file of more than about 16 GB needs more blocks
  of change than one transaction holds (4096).
* A `check` operation: not done (the Check button says so and points at e2fsck).
* e2fsck's orphan_file feature: mounted if empty, read only if not.

## Format as ext4 (10/12/2026, branch tufs)

ExtFS gained `c.mkfs` (`ext_mkfs`), the driver's `format` operation and a
`check` operation that says there is no checker; the Discs page offers
"ext4" beside FAT32, exFAT and ADFS G.  What it makes: see Doc.Plans.UFS,
"Format as ext4".  Tested on the host: `gmake -C Sources/FileSys/ExtFS/test
test` runs `extfstest work mkfs`, which makes volumes of 16, 300 and 700 MB
(1 KiB and 4 KiB blocks) with the driver's own mkfs, checks them with
`e2fsck -fn`, mounts them, runs a random workload (120 operations), checks
again, reads sixty files back with debugfs, and remounts: 24 checks, 0
failures.  The module sets `Disc$Variant$ExtFS$<disc>` (ext2, ext3 or ext4,
from the features) for the Discs page.
