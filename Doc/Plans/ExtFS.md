# ExtFS: ext2, ext3 and ext4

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
