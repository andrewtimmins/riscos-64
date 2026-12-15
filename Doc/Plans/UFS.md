# UFS: UFS1 and UFS2

State at 15/12/2026: Built: the UFS module (Sources/FileSys/UFS); see PRM
4.14.

Andy, 10/12/2026: "can we add UFS to our filing system support please?
UFS - can we support all versions of UFS... !configures disc will need to
be updated too... oh and make sure its been updated for ext as well please."

A format driver module on the VFS core, beside ExtFS, FatFS and NTFS
(`Sources/FileSys/UFS`), modelled on ExtFS (Doc.Plans.ExtFS).  Filing
system name UFS, number 164 (Doc.Plans.Allocations 8), errors &1A4xx.

## Licence

Apache 2.0.  No BSD, Linux or Solaris source was read into or copied into
this: the format is written from the public layouts (struct fs, struct cg,
the two dinodes, struct direct, the disklabels).  NetBSD's `makefs` (BSD
licence) is a host tool in the tests, the oracle, and is not distributed.
If BSD code is ever adapted, its notice stays in that file and goes in
Doc.Licences.NOTICES.  The Linux ufs driver (GPL) and Solaris code (CDDL)
are not to be used.

## Layout

| file | what |
|------|------|
| h.ufs | structures, constants, the API between the files |
| c.volume | superblock search and checks, variants, mount, block cache, transactions, commit, unmount |
| c.inode | the two inode layouts, either byte order, times, owners |
| c.alloc | fragment and inode maps; the group sums, worked out from the maps at commit |
| c.map | direct, indirect, double and triple indirect blocks; tails of fragments; truncation |
| c.file | read, write, truncate, symbolic links |
| c.dir | directories (both entry layouts), adding and removing |
| c.xattr | UFS2 extended attributes, read only |
| c.riscos | the vfs_driver_t operations; names, types (the `,xxx` suffix) |
| c.mkfs, c.check | Format as UFS2; Check (read only) |
| c.module, c.free, cmhg | the module, mounting, the Free module's entry |
| test | host build (c.host), makefs images, ufschk, ufstest |

The core has no RISC OS in it: it reads and writes through
`ufs_block_read`, `ufs_block_write` and `ufs_block_flush`, as ExtFS does.

## Variants

The superblock is looked for at 64 KB, 8 KB, 0 and 256 KB, in either byte
order (magic &011954 for UFS1, &19540119 for UFS2).  What is told apart is
what the superblock says:

| variant | how it is recognised | read | write |
|---------|---------------------|------|-------|
| UFS2, FreeBSD / NetBSD, little- or big-endian | magic, `fs_sblockloc` | yes | yes |
| UFS1, 4.4BSD layout (FreeBSD, NetBSD, OpenBSD), either order | `fs_old_inodefmt` = 2 | yes | yes |
| UFS1, 4.3BSD inode layout (SunOS, NeXTSTEP, HP-UX, old BSD) | `fs_old_inodefmt` -1 | yes | no |
| UFS1, Solaris layout (SPARC big-endian, x86 little-endian) | old layout, ids at 116 | yes | no |
| Apple UFS (Mac OS X) | UFS1, big-endian, `LABL` label at 3584 | yes | no |

FreeBSD's UFS2 cannot be told from NetBSD's by the superblock, nor
OpenBSD's UFS1 from FreeBSD's; the Discs page says "FreeBSD/NetBSD" and so
on.  Directory entries in the 4.3 layout (a 16 bit name length where 4.4
has the type and an 8 bit length) are read; so is the old UFS1 group with
its tables at fixed places (read only, untested).  Not supported: the 4.2BSD
rotational table layouts beyond what is read, NeXT's own disk label (the
volume itself reads when it has a partition of its own), journalled
(WAPBL, gjournal) and unclean volumes (read only, below), snapshots.

## Reading

Superblock and groups checked before anything is believed (every offset
and count is bounds-checked: a damaged volume gives an error, never a
fault); inodes of 128 and 256 bytes; direct, single, double and triple
indirect blocks; fragments (tails); fast and slow symbolic links (fast:
the inode has no blocks); hard links; FIFOs and sockets; devices shown as
empty files (the VFS has no kind for them); owners, groups, modes into
POSIX (`VFS_ATTR_*`; RISC OS's access bits are derived); the times, with
UFS2's nanoseconds and birth time; UFS2 extended attributes (read only,
written from the layout as remembered and not checked against a FreeBSD
volume).  A name ending `,xxx` carries a RISC OS type, as ExtFS and FatFS
do; &FFD is no type.

## Writing

FreeBSD/NetBSD UFS1 (4.4 layout) and UFS2: create, write, extend (holes),
truncate (with the tail zeroed), remove, rename, mkdir, rmdir, link,
symlink, chmod, chown, utimes, FIFOs.  Every operation is one transaction:
the metadata it changes (groups, inodes, indirect blocks, directories) is
held in memory and written together, file data before it; a failed
operation changes nothing in memory and the volume is left as it was.

* **Sums are derived.**  The fragment and inode maps are the truth; a group's
  counts, its runs of free fragments, its cluster bitmap and sums, the
  summary area and the superblock's totals are worked out from them for
  every group a transaction changed (`ufs_cg_finish`), so no change can leave
  a count that disagrees with its map.
* **Only changed fragments are written.**  A block of fragments may hold
  several files' data, which is written directly, so a block that was staged
  is written fragment by fragment where it differs from when it was read.
* **Unclean volumes are never written.**  A volume is written only if
  `fs_clean` is 1 and its flags say nothing is pending: unclean, needs
  fsck, a soft updates journal (SU+J) with work pending (`fs_sujfree`),
  gjournal, NetBSD's WAPBL (the same flag bit as FreeBSD's "unclean") or
  check-hashes this driver does not write (superblock, indirect blocks,
  directories) make it read only, with the reason in the log and on the
  Discs page's message.  Soft updates itself is fine on a clean volume.
  UFS2 cylinder group and inode check-hashes are kept right if enabled,
  after the first group's hash has been checked to come out as this driver
  computes it (otherwise read only).
* **Clean flag.**  Mounted for writing: `fs_clean` is cleared and written at
  once; let go (dismount, `*RMKill`): the removed-while-open inodes are freed,
  the totals written and `fs_clean` set.  A crash while mounted therefore
  leaves the volume not clean, and the next mount of it is read only (the
  host test stops the power at nine places and checks this).  There is no
  journal here, so a stop part way through one operation's writes is for
  fsck_ffs to mend; the volume says so by not being clean.
* **Free space.**  The `minfree` reserve (5 to 8%) is kept, as FFS keeps it
  for non-root users: Free and `x_space` show what is usable.
* Solaris, NeXT, HP-UX, Apple and 4.3 layouts are read only.

## Partition containers

Shared code, not in the module: `Sources/Kernel/c.partsub` (h.partsub), used
by the block layer's scan (c.block), so the slices are block devices
(`SD0/1a`, flagged `BLOCK_SLICE`) every format driver and the Discs page
see:

* MBR type &A5 (FreeBSD), &A6 (OpenBSD), &A9 (NetBSD): the BSD disklabel
  (sector 1, or sector 0 at offset 64 or 128), slices a to p; slice c (the
  whole) and d (whole disc) skipped.  Offsets are the partition's own on
  FreeBSD (slice c at 0) and the disc's elsewhere (c at the partition's
  start); the rule is in c.partsub.  GPT's "FreeBSD" (BSD label) type is
  read the same way.
* GPT FreeBSD-UFS (516E7CB6-6ECF-11D6-8FF8-00022D09712B), NetBSD-FFS
  (49F48D5A-B10E-11DC-B99B-0019D1879648) and Apple UFS partitions are
  already devices; UFS finds the superblock in them, and the Discs page
  names them.
* The Sun SMI label (sector 0 of a SPARC Solaris or SunOS disc, 8 slices,
  checksummed), and the Solaris x86 VTOC (sector 1 of an MBR partition of
  type &82 or &BF, 16 slices).
* The Apple partition map (Apple_UFS and Apple_HFS partitions, with the
  map's block size).

Not done: NeXT's disk label; extended-partition (logical) BSD or Solaris
containers; slice letters past what a label holds.

## The Discs page (c.discmgr)

* UFS volumes have a colour (12, cream), a key entry "UFS", and the format
  column says "UFS (UFS2)"; the state says "FreeBSD/NetBSD, little-endian"
  and why a volume is read only.  The variant comes from a system variable
  the module sets, `Disc$Variant$UFS$<disc>`, and clears when the disc goes.
* ExtFS volumes say "ExtFS (ext4)" (ext2, ext3 or ext4, from the features),
  set the same way by ExtFS (`Disc$Variant$ExtFS$<disc>`).
* Unmounted partitions say what their type is (Linux, FreeBSD, OpenBSD,
  NetBSD, Solaris, GPT's FreeBSD UFS, NetBSD FFS, Apple UFS) instead of
  `type &A5`; slices are boxes of their own in place of their container, with
  "BSD slice, FFS (UFS)", "swap slice" and so on; a disc with only a Sun or
  Apple label says so.
* Format: "ext4" and "UFS2" beside FAT32, exFAT and ADFS G, behind the same
  confirmation (the volume's name and what is lost; the device's name typed
  for the boot device) and the same administrator check, which the kernel
  makes (OS_VFS 55).  The drivers' `format` operations make the volume and
  mount it.
* Check: UFS reports the volume's state and checks every group's counts
  against its maps (read only; it repairs nothing); ExtFS says it has no
  checker (run e2fsck elsewhere).

### Format as ext4 (ExtFS c.mkfs)

ext4 as mke2fs -t ext4 makes it less what a small driver should not have to
keep right: 1 KiB blocks under 512 MB, 4 KiB above; extents, huge_file,
dir_nlink, extra_isize, sparse_super, large_file, filetype, dir_index and
ext_attr; a root directory, lost+found and a journal (version 2 superblock,
empty, 1024 to 8192 blocks); **no** checksums (no metadata_csum, no
uninit_bg), no flex_bg, no resize inode, no 64bit (so 16 TB at most).
`e2fsck -fn` accepts it, ExtFS mounts and writes it, and Linux mounts it.

### Format as UFS2 (UFS c.mkfs)

Block and fragment sizes grow with the volume as FreeBSD's newfs's do (8 KB
and 1 KB under 128 MB, 16 KB and 2 KB under 1 GB, 32 KB and 4 KB above), the
superblock at 64 KB with a copy in each group, one inode for every 4
fragments' worth of data, the sums by the driver's own commit.  ufschk
accepts it and UFS writes it; it has not been through FreeBSD's fsck_ffs
or mounted by a BSD, which the host does not have.  Fragments before a
group's superblock copy are marked used rather than free as newfs leaves
them: harmless, and fsck_ffs may say so.

## Tests

`gmake -C Sources/FileSys/UFS/test test` (needs `makefs`: `apt-get
download makefs`, unpack, set `UFS_MAKEFS`).  The oracle is NetBSD's makefs
for images (UFS1 and UFS2, both byte orders, block sizes 4 to 32 KB, up to 24
groups, populated from a tree), and **ufschk**, a checker written for the
test (it shares no code with the driver): link counts, sizes, block counts,
tails, every fragment in the maps against what files use, the groups' counts
and clusters, the summary area, the totals.  It accepts makefs's images and
sees changes made on purpose.  fsck_ffs is not on the host; ufschk is the
judge of consistency, and it was written by the same hand as the driver, so
a shared misreading of the format would not be found by it (what makefs makes
is the check on that for what makefs makes).

## Not done, not tested

* No real FreeBSD, NetBSD, OpenBSD, Solaris, NeXT, HP-UX or Apple disc was
  available: only makefs's (NetBSD's) UFS1 and UFS2.  FreeBSD-only fields
  (SU+J, check-hashes, extended attributes), the Solaris and 4.3 inode
  layouts, Apple UFS and the label layouts are written from the formats and
  tested on images this tree makes, which proves the code reads what it was
  told, not that it agrees with the systems.  Variants other than NetBSD's
  are therefore **read only or untested**, as the table says.
* Not run on a real board.
