# Btrfs

State at 15/12/2026: Built: the Btrfs module (Sources/FileSys/Btrfs), read
and write; see PRM 4.17.

Andy, 11/12/2026: Btrfs support as a filing system.  A format driver
module on the VFS core, beside ExtFS, UFS, FatFS and NTFS
(`Sources/FileSys/Btrfs`).  Filing system name **Btrfs**, number **165**
(&A5; free in 5.30's hdr.FSNumbers, where 162 is TFTP's, and in every
branch: 163 is ExtFS's, 164 UFS's), errors &1A5xx, module title Btrfs.

## Licence and sources

Apache 2.0, as ExtFS.  Nothing is copied or adapted from the Linux kernel
or btrfs-progs (both GPL-2.0).  The format is a fact and is written from
these, each structure below citing where it is described:

* [D] btrfs.readthedocs.io, "On-disk Format" (dev/On-disk-format), the
  project's own description of every item.
* [U] the kernel's `include/uapi/linux/btrfs_tree.h` and `btrfs.h` (the
  user-space API headers, "GPL-2.0 WITH Linux-syscall-note"): structure
  layouts, key types, object ids and flag values, read as facts.  The
  host's copies (`/usr/include/linux/btrfs_tree.h`, linux-libc-dev) were
  used to check every offset.
* [K] the kernel's `fs/btrfs/ctree.h`, `volumes.c`, `compression.c`,
  `lzo.c`, `zlib.c`, `zstd.c`, `disk-io.c`: read for behaviour (how a
  logical address is mapped, how a compressed extent is framed), never
  copied.
* [P] btrfs-progs (`mkfs.btrfs`, `btrfs check`, `btrfs inspect-internal
  dump-tree`, `dump-super`), used only as programs on the host: the oracle
  in tests, as e2fsprogs is for ExtFS.
* Compression: RFC 1950/1951 (zlib) and RFC 8878 (Zstandard), decoded by
  the upstream zlib and zstd libraries already in the tree
  (`Sources/FileSys/ArchiveFS/upstream`, zlib and BSD licences); LZO1X
  from the kernel's `Documentation/staging/lzo.rst` description of the
  stream, decoded by our own code (LZO's own library is GPL).
* Checksums: CRC-32C (Castagnoli, RFC 3720 appendix B), xxHash64 (the
  xxHash specification, `doc/xxhash_spec.md`), SHA-256 (FIPS 180-4) and
  BLAKE2b-256 (RFC 7693), all ours.

## The format, as this driver reads it

### Superblock and its mirrors [D "Superblock", U struct btrfs_super_block]

4096 bytes at 64 KiB, with mirrors at 64 MiB and 256 GiB where the device
is that large.  Magic `_BHRfS_M` (0x4D5F53665248425F) at +0x40; checksum
over +0x20..+0x1000 at +0x00 in the volume's checksum type (+0xC4);
+0x30 holds the copy's own byte offset, which must match where it was
read.  Every copy that is valid is read and **the one with the highest
generation (+0x48) is used**, as the kernel does on a mount that finds
the primary damaged.  Fields used: fsid (+0x20), root (+0x50), chunk_root
(+0x58), log_root (+0x60), total_bytes (+0x70), bytes_used (+0x78),
num_devices (+0x88), sectorsize (+0x90), nodesize (+0x94),
sys_chunk_array_size (+0xA0), the three feature words (+0xAC, +0xB4,
+0xBC), csum_type (+0xC4), root_level, chunk_root_level, the device item
(+0xC9, 98 bytes: devid first), label (+0x12B, 256 bytes),
metadata_uuid (+0x23B) and sys_chunk_array (+0x32B, 2048 bytes).

### Tree blocks [D "Tree blocks", U btrfs_header, btrfs_item, btrfs_key_ptr]

A 101-byte header (checksum 32, fsid 16, bytenr 8, flags 8, chunk tree
uuid 16, generation 8, owner 8, nritems 4, level 1), then in a leaf
25-byte items (17-byte key, data offset from the end of the header, data
size) and in a node 33-byte key pointers (key, block, generation).  Every
block read is checked: checksum, its own bytenr, the fsid (or
metadata_uuid with that incompat feature), a level that is the one the
parent promised, and every item's offset and size inside the block.
Keys are (objectid u64, type u8, offset u64), compared in that order.

### Chunk tree and logical to physical [D "Chunk tree", U btrfs_chunk, btrfs_stripe; K volumes.c]

Every address in the trees is logical.  The superblock's sys_chunk_array
gives the chunks of the SYSTEM block group (key, then a chunk item of 48
bytes plus 32 a stripe), enough to read the chunk tree (tree 3), whose
CHUNK_ITEM (228) entries map the rest.  All are held in memory, sorted.
A chunk's profile is in its type's bits [U BTRFS_BLOCK_GROUP_*]:

| profile | reading |
|---|---|
| single | stripe 0: physical = stripe offset + (logical - chunk start) |
| DUP | two stripes on one device: the first, the second if the first fails its checksum |
| RAID1, RAID1C3, RAID1C4 | any stripe on a device we have; the others if one fails |
| RAID0, RAID10, RAID5, RAID6 | need several devices: refused |

So one device holds single and DUP volumes, and one device of a RAID1
pair is read in full (degraded, read only).

**Multi-device** (num_devices > 1) would need: every device of the fsid
found (a scan of every block device's superblock, matched by fsid and
devid), the device items of the chunk tree (DEV_ITEM 216) mapped to
those, striped reads for RAID0/10, parity reconstruction for RAID5/6, and
a mount that waits for the set or mounts degraded.  Not in P1 or P2: a
volume of several devices mounts read only if every chunk it uses has a
copy on the device we have, and is refused otherwise, saying why.

### Root tree, FS trees and subvolumes [D "Root tree", U btrfs_root_item, btrfs_root_ref]

The root tree (tree 1) holds a ROOT_ITEM (132) for each tree: extent (2),
device (4), FS tree (5, the top-level subvolume), checksum (7), and one
for every subvolume and snapshot (ids from 256).  A root item is an inode
item (160 bytes) then generation (+160), root_dirid (+168), bytenr
(+176), flags (+208, bit 0 BTRFS_ROOT_SUBVOL_RDONLY), level (+238).  The
item with the highest key offset for an id is the current one.

A subvolume appears inside its parent as a directory entry whose
location key is (subvolume id, ROOT_ITEM, -1) rather than an inode; its
root directory is objectid 256 in its own tree.

### Inodes, directories, names [D "Inode items", "Directory items"; U btrfs_inode_item, btrfs_dir_item]

INODE_ITEM (1), 160 bytes: size (+16), nlink (+40), uid, gid, mode
(+44, +48, +52), rdev, flags (+64), then atime, ctime, mtime, otime (each
8-byte seconds and 4-byte nanoseconds, from +112).  A directory has
DIR_ITEM (84) entries keyed by the name's hash (CRC-32C of the name with
seed ~1 and no final inversion) and DIR_INDEX (96) entries keyed by an
increasing index, each a 30-byte header (location key 17, transid 8,
data_len 2, name_len 2, type 1) then the name.  Listing walks DIR_INDEX,
which is the order the names were made in; finding a name tries its
hash first and walks the index only when RISC OS's case-insensitive or
typed name does not hash to it.  INODE_REF (12) and INODE_EXTREF (13) give
the way back.  XATTR_ITEM (24) is a DIR_ITEM-shaped entry with a value.

### File data [D "Extent data", U btrfs_file_extent_item]

EXTENT_DATA (108) items, keyed by the file offset: generation,
ram_bytes (+8), compression (+16), encryption (+17), other_encoding,
type (+20): **inline** (0: the data follows at +21, compressed or not),
**regular** (1) and **prealloc** (2: reads as zeros) with disk_bytenr
(+21; 0 is a hole), disk_num_bytes (+29), offset into the decoded extent
(+37), num_bytes (+45).  Gaps between items are holes (NO_HOLES volumes
have no hole items at all).  Encryption or other encodings are refused
(a read error on that file, never wrong data).

### Compression [K compression.c, lzo.c, zlib.c, zstd.c]

The extent on disc (disc_num_bytes, at most 128 KiB) is decoded whole to
ram_bytes, then offset and num_bytes are taken from it.

* 1, zlib: one zlib stream (RFC 1950).
* 2, LZO: a 4-byte little-endian total length, then segments, each a
  4-byte length and an LZO1X stream that decodes to one sector; a segment
  length never straddles a sector boundary (when fewer than 4 bytes are
  left in a sector, the next starts in the next sector).
* 3, zstd: one Zstandard frame (window at most 128 KiB), followed by
  padding to the sector.

The last decoded extent is kept, since a file read in pieces asks for it
again and again.

### Checksums [D "Checksum tree", U BTRFS_CSUM_TYPE_*]

Type 0 CRC-32C (4 bytes), 1 xxHash64 (8), 2 SHA-256 (32), 3 BLAKE2b-256
(32), stored at the start of the 32-byte field.  Metadata: every tree
block and superblock.  Data: the checksum tree (tree 7) holds
EXTENT_CSUM items (objectid -10, type 128, offset a logical address), each
an array of one checksum per sector from that address.  Every sector of
file data read is checked against it, except for files with NODATASUM
(bit 0 of the inode flags) and prealloc or inline extents (which have
none); a compressed extent's checksums cover its bytes on disc.  A
mismatch on a mirrored profile tries the other copy; with no good copy
the read fails with "Checksum error" (&1A5xx), never wrong data.

### What is refused [U BTRFS_FEATURE_INCOMPAT_*, COMPAT_RO_*]

Incompat features read: MIXED_BACKREF, DEFAULT_SUBVOL, MIXED_GROUPS,
COMPRESS_LZO, COMPRESS_ZSTD, BIG_METADATA, EXTENDED_IREF, SKINNY_METADATA,
NO_HOLES, METADATA_UUID, RAID1C34.  Refused: RAID56 (several devices),
ZONED, EXTENT_TREE_V2, RAID_STRIPE_TREE, SIMPLE_QUOTA and anything newer.
Compat-ro features (free space tree, block group tree, verity) do not
stop a read-only mount.  A volume with a log tree (log_root not 0: it was
not unmounted after an fsync) is mounted read only and the log is **not**
replayed: what was fsynced since the last commit is not seen, and the log
says so; Linux replays it at its next mount.

## How RISC OS sees it

* **Names and types**: as ExtFS (Doc.Plans.ExtFS): "notes.txt" is
  "notes/txt"; a name ending ",xxx" carries the file type; else the type
  comes from a short list of extensions, else &FFD.  Only regular files are
  typed.  Names are compared without regard to case; an exact match wins.
  The rules are a copy of ExtFS's (c.riscos in each module); the two must
  be kept the same, and moving them into KernelLib would end the copying.
* **POSIX**: mode, owner, group, link count, the three times to the
  nanosecond and the creation time (otime, `VFS_ATTR_BTIME`) are given
  exactly; RISC OS's access bits are derived from the mode (ExtFS's rule);
  FIFOs and sockets keep their kind; devices are empty files; symbolic
  links are read (`VFS_DRIVER_LINKS`); extended attributes are listed and
  read (`VFS_DRIVER_XATTRS`).
* **Subvolumes are directories.**  The disc's root is the top-level FS
  tree (5), so every subvolume (Ubuntu's `@`, `@home`, openSUSE's
  `@/.snapshots`) is a directory under it.  The VFS's ino is 64 bits: the
  top 16 bits index the volume's table of subvolumes, the low 48 the
  objectid (an objectid above 2^48 is refused, which no real volume
  reaches).
* **Snapshots and read-only subvolumes** are shown locked (no write bits)
  and refuse every change.
* The disc is named by its label, else the device's name.  The Discs page
  says "Btrfs (single)", "Btrfs (DUP)" and so on from
  `Disc$Variant$Btrfs$<disc>`, with its own colour in the key.

## Writing (P2)

Andy, 12/12/2026: "Btrfs must be READ/WRITE, on by default" (decision 1
below reversed: no switch to turn writing on; *Configure BtrfsReadOnly On
turns it off).  A volume is mounted to be written unless something in it
cannot be kept consistent, when it is mounted read only and the log says
why (btrfs_writable, c.tree):

* a log tree (log_root not 0): it would have to be replayed first;
* more than one device (RAID1 with a device missing, or any multi-device
  volume): every copy would have to be written;
* an incompat feature outside MIXED_BACKREF, DEFAULT_SUBVOL, COMPRESS_LZO,
  COMPRESS_ZSTD, BIG_METADATA, EXTENDED_IREF, SKINNY_METADATA, NO_HOLES and
  METADATA_UUID, or a compat-ro one outside FREE_SPACE_TREE,
  FREE_SPACE_TREE_VALID and BLOCK_GROUP_TREE;
* a free space tree without its VALID bit;
* a sector size other than 4096;
* quotas (a quota tree): qgroups are not maintained;
* any chunk that is not single or DUP.

How it is written (c.tree, the engine; c.write, files and directories;
c.compress):

* **Copy on write.**  Every tree block a change touches is copied to a new
  place, up to a new root; nothing a committed superblock names is ever
  overwritten.  A block a snapshot may share (its generation not after
  the tree's last_snapshot) has its references counted first and is
  copied the way the kernel's update_ref_for_cow does: its children given
  references from the copy, or from the old block by address
  (FULL_BACKREF), as the count says.
* **References** are queued (the kernel's delayed refs) and run at the
  commit: extent items (skinny METADATA_ITEMs where the volume has them),
  inline and keyed TREE_BLOCK_REF, SHARED_BLOCK_REF, EXTENT_DATA_REF
  (hashed as the kernel's hash_extent_data_ref) and SHARED_DATA_REF;
  block groups' used bytes and the superblock's bytes_used follow.
* **Space**: each block group's free space is worked out from the extent
  tree and checked against the free space tree (or, without one, the v1
  cache is invalidated by setting cache_generation to all ones, so that
  Linux rebuilds it; the two are never left disagreeing).  The free space
  tree is kept as extents or bitmaps, as each block group already is, its
  counts with it.  When a profile is full a new chunk is made (single or
  DUP, data up to 1 GB, metadata up to 256 MB, never more than a tenth of
  the device) in the largest hole the device extents leave, with its
  CHUNK_ITEM, DEV_EXTENTs, BLOCK_GROUP_ITEM, free space info and the
  device item's bytes_used.
* **Data**: written in new extents (up to 128 MB, or 128 KB compressed
  pieces), never over old ones; CRC-32C or the volume's own checksum for
  every sector (except NODATASUM files); the old extents' references
  dropped as the kernel's four overlap cases do; holes as explicit extents
  unless the volume has NO_HOLES.  Small files are kept inline as Linux
  does.  Compression follows the inode's flags, then the btrfs.compression
  property (inherited by new files and directories, as Linux does), and is
  kept only where it saves a sector: zlib (level 3), zstd (level 3) and
  our own LZO1X encoder in Btrfs's framing; writing LZO or zstd sets the
  volume's incompat bit.
* **Commit**: the references, the free space tree, the block groups and
  the root items are run until nothing more changes; the root tree's root
  is always made new (the kernel takes a root tree root older than the
  superblock as damage); the new blocks are written, the device flushed,
  every superblock copy the device holds written (generation, roots,
  bytes_used, chunk_root_generation when the chunk tree moved, compat_ro,
  incompat, uuid_tree_generation, backup root slot), and flushed again.
  A failure part way leaves the old superblock's trees untouched: the
  transaction is dropped and the volume read only until mounted again.
* **When**: a namespace change (create, delete, rename, link, attributes,
  xattrs, the disc's name) commits at once, after anything waiting;
  writes and truncations wait in the open transaction until the file is
  closed or flushed (VFS_FLUSH), the next namespace change, a transaction
  grown past its limit, or dismount.  A power cut therefore loses at most
  the writes not yet closed, and never leaves a mix.
* **SMP**: every operation holds the volume's lock (a fair ticket lock
  that sleeps), so one transaction is open at a time per volume.

## Subvolumes, snapshots, compression (P3)

Made as Linux makes them (ioctl.c create_subvol, transaction.c
create_pending_snapshot, inode.c btrfs_delete_subvolume, read from the
result of the real thing): a subvolume's ROOT_ITEM (offset 0; a
snapshot's offset is its transid), ROOT_REF and ROOT_BACKREF, a directory
entry whose location is the ROOT_ITEM (offset 0, or all ones for a
snapshot), its UUID in the UUID tree, and in the root item's embedded
inode BTRFS_INODE_ROOT_ITEM_INIT, without which the kernel clears the
root's flags (and so its read-only bit) when it loads it.  A snapshot is
a copy of the source's root block with every child given a reference, the
source's root made this transaction's first and both last_snapshots set,
so that either side copies what it changes.  Deleting one is what the
kernel does before its cleaner runs: the name and references go, the
root item's refs become 0 and an orphan item is added; Linux frees the
dead tree's blocks the next time it mounts the volume.  The default
subvolume and one with subvolumes in it are refused.  Read only is the
root item's flag.  A directory's compression is its btrfs.compression
property, which new files and directories under it inherit.

## Checking and scrubbing (P3)

c.check holds a volume to what btrfs check (its original mode) holds it
to: every superblock copy; every tree block reachable from the superblock
and the root tree (dead roots included), its checksum, key order, first
key and generation against its parent; every extent item's reference
count against the references found and its backrefs; nothing used without
an extent item, nothing in the extent tree unused; each block group's
used bytes, the superblock's, the device's; the free space tree against
the extent tree, block group by block group, with its counts; chunks
against device extents and block groups; in every file tree each name's
DIR_ITEM, its object and the object's INODE_REF back, link counts,
directory sizes and nbytes; checksum items only for data that is there.
Repair mends only what needs no guessing: the superblock copies, block
groups' and the superblock's and device's used bytes, a block group's
free space tree (rebuilt from the extent tree), a directory's size and a
file's nbytes, in one transaction; anything else is reported for Linux's
btrfs check --repair, or a backup.  Scrub reads every copy of every
extent in use, checks it against its checksum (a tree block's own, data's
in the checksum tree) and writes a good copy over a bad one where there
is one.

## Formatting (P3)

c.mkfs is our own (mkfs.btrfs is GPL): what mkfs.btrfs 6.6 makes on one
device, read from its output: the nine trees at generation 1 (root,
extent, chunk, device, FS, checksum, UUID, free space, data relocation),
the ROOT_TREE_DIR and its "default" entry, a SYSTEM chunk of 8 MB, a
metadata chunk of a tenth of the device (32 MB to 256 MB, 1 GB above 50
GB) and a data chunk the same way (8 MB to 1 GB), each halved until they
fit, DUP or single as asked, tree blocks clear of the superblock copies,
the free space tree with VALID, every superblock copy the device holds,
version 4 UUIDs from SHA-256 of the clock, the device and a count.
Options are the variant byte (Doc.Interface.Discs).

## The tools

Each is a * command and in Configure, Discs (the disc manager):

* **Format**: *BtrfsFormat <device> [<name>] [-Data single|DUP] [-Metadata
  single|DUP] [-Checksum crc32c|xxhash|sha256|blake2] [-Compress
  none|zlib|lzo|zstd] [-NodeSize 4K|16K|32K|64K] [-Boot]; Discs: Format...,
  "Btrfs" with its own group of options (data and metadata profiles,
  checksum, compression and node size pop-ups).
* **Check**: *BtrfsCheck [<disc>] [-Repair]; Discs: Check... (check only,
  or check and repair, an administrator's).
* **Scrub**, **properties**, **subvolumes and snapshots**, **default
  compression**: *BtrfsScrub, *BtrfsInfo, *BtrfsSubvolume Create |
  Snapshot [-ReadOnly] | Delete | ReadOnly On|Off | List,
  *BtrfsCompression <directory> [none|zlib|lzo|zstd|Default]; Discs:
  the disc's menu, Btrfs..., a window with the profiles, checksum, usage
  and mode, the compression of new files (a pop-up), the subvolumes (a
  pop-up), each made read only or writable or deleted, new subvolumes and
  snapshots (read only if ticked), and Scrub.
* **Name disc**: the disc manager's Name..., which every filing system has
  (OS_VFS 53; the label in the superblock).
* **Read only**: *Configure BtrfsReadOnly On|Off, kept in
  Choices:Btrfs.ReadOnly, applied at once to the volumes mounted.

The page and the prompt do the same thing: the page runs the commands,
with their output redirected to a scrap file it reads back.  A command is
the module's own work (OS_VFS 61, VFS_OwnWork, as FileSwitch's calls into
a filing system are): run by a program, as the page runs them, its stack
buffers would otherwise be checked as the program's memory and refused,
"No writable memory at this address", though the same command at the *
prompt works.
Subvolume changes and compression need the directory to be writable by
whoever asks (FileSwitch's W, as the kernel derives it for them).

## Phases

1. **P1, read only**: done 11/12/2026 (fba889c7a, 61df57f05).
2. **P2, read and write**: done 12/12/2026 (above).
3. **P3, the tools**: done 12/12/2026 (above).

## Decisions for Andy

1. ~~Write support off by default~~: reversed by Andy, 12/12/2026: read
   and write by default; *Configure BtrfsReadOnly On to turn it off.
2. **The root is the top level (5), not the default subvolume.**  Linux
   mounts the default subvolume; showing the top level instead makes every
   subvolume visible, which suits a disc manager.  Recommended: top level.
3. **A volume with an unreplayed log** mounts read only without replaying
   it (above).  Recommended: as is; Linux replays it.
4. **Multi-device volumes** are out of scope until asked for.
5. **Number 165 and the name Btrfs** (Doc.Plans.Allocations 8).
6. **mkfs and the checker are our own** (btrfs-progs is GPL and stays on
   the host, as the tests' oracle).
7. **A deleted subvolume's space comes back when Linux next mounts the
   volume** (its cleaner drops the tree), as after `btrfs subvolume
   delete` on Linux without waiting.  Dropping the tree here is the next
   step if wanted.

## Not done

Multi-device and RAID0/1/10/5/6 writing (RAID1 is read), log tree replay,
quota maintenance (volumes with quotas are read only), dropping deleted
subvolumes' trees, reflink copies, encryption, verity, zoned devices,
extent tree v2 and the raid stripe tree, sector sizes other than 4096 for
writing.

## Testing

* **Host, reading** (Sources.FileSys.Btrfs test, `gmake test`,
  test.btrfstest): the driver's sources built for Linux with
  AddressSanitizer, against images made by mkfs.btrfs and filled by Linux,
  walked by our driver and by Linux and compared object by object, then
  `btrfs check --readonly`: compression, 4 KiB nodes, every checksum,
  DUP with a copy flipped, single, mixed block groups, RAID1 each device
  alone, `--rootdir` images, damage, a zeroed image.
* **Host, writing** (test.writetest, a model of what the volume should
  hold): scenarios on volumes made by mkfs.btrfs (the defaults, DUP data,
  4 KiB nodes, xxHash64, SHA-256 and BLAKE2b, no free space tree, the
  block group tree, holes without NO_HOLES, and a Linux-filled volume
  with a snapshot sharing every block): every kind of change, every
  compression, files across leaf splits and extent boundaries, then
  btrfs check, our read and Linux's against the model, btrfs scrub;
  Linux changes it and we read Linux's changes; we write again and
  everything is checked again (the reverse round trip).  Power cuts: the
  writes stopped after the nth block write, sixty-odd points across a
  run, every one checking clean and holding the state before or after a
  transaction (or the last commit, for writes still open).  A fuzz of
  random operations against the model (40 rounds of 60 by default,
  BTRFS_FUZZ for more, btrfs check every tenth round).  Subvolumes and
  snapshots made, written on both sides, made read only and deleted, with
  Linux agreeing both ways.  Our mkfs: twelve variants pass btrfs check,
  mount and work in Linux, and are scrubbed clean, at 100 MB to 300 GB.
  The checker: both it and btrfs check say a good volume is good and both
  find each of nine kinds of damage (counts, sizes, links, a reference
  count, the free space tree, a dangling name, a flipped tree block); its
  repair leaves both saying good.  Scrub mends a damaged DUP data copy
  and Linux's scrub agrees.  A volume with quotas is refused writing.
* **QEMU** (Images.BCM2837 test.btrfs): a card from test.mkbtrfscard,
  read as before, then written at the prompt: files copied in (into a zstd
  directory, and into one given zstd by *BtrfsCompression), renamed,
  retyped, re-accessed, deleted; a directory made; a subvolume made and
  written, a read-only snapshot of it (writing into it refused), a
  snapshot of Linux's subvolume made and deleted; *BtrfsInfo, *BtrfsCheck
  (and -Repair), *BtrfsScrub; the card's second partition formatted by
  *BtrfsFormat (DUP data, zstd) and written.  Then test.checkbtrfscard
  reads both partitions back in Linux: btrfs check, every file byte for
  byte, the types, subvolumes, read-only flags and properties, btrfs
  scrub.

### On the board (a USB stick)

The read test below, then the write test after it.

On Linux, with the stick as /dev/sdX (check with `lsblk`; this destroys it):

    sudo parted -s /dev/sdX mklabel gpt mkpart data btrfs 1MiB 100%
    sudo mkfs.btrfs -f -L STICK -m dup -d single /dev/sdX1
    sudo mount -o compress=zstd /dev/sdX1 /mnt
    sudo mkdir /mnt/zlib /mnt/lzo /mnt/zstd
    for c in zlib lzo zstd; do sudo btrfs property set /mnt/$c compression $c; done
    for c in zlib lzo zstd; do sudo cp -r /usr/share/doc/bash /mnt/$c/; sudo cp /usr/bin/bash /mnt/$c/bash,ffc; done
    sudo btrfs subvolume create /mnt/home
    sudo cp -r /usr/share/common-licenses /mnt/home/
    sudo btrfs subvolume snapshot -r /mnt/home /mnt/snap
    sudo ln -s home/common-licenses /mnt/licences
    (cd /mnt && sudo find . -type f -exec md5sum {} + | sort -k2) > stick.md5
    sudo umount /mnt

Then on the board, with the new Image running:

1. Plug the stick in.  The serial log (and *Devices) must show
   "Btrfs: ... is Btrfs (single/DUP) on ..., as Btrfs::STICK, read only (...)".
2. The Filer shows a Btrfs::STICK icon; open it: zlib, lzo, zstd, home,
   snap and licences are there; `bash,ffc` shows as `bash`, file type
   &FFC (Utility); licences opens home.common-licenses.
3. Configure, Discs: the stick's row is Btrfs in the Btrfs key colour,
   format "single/DUP"; the key shows Btrfs.
4. Copy the whole stick to a RAM disc or ADFS (Filer drag), bring the copy
   back to Linux and run `md5sum -c` against stick.md5 (with the RISC OS
   names mapped back: "/" to "."); every file must match.
5. Try to save into Btrfs::STICK: the error must say the volume is read
   only, and the stick must still pass `btrfs check --readonly /dev/sdX1`
   on Linux afterwards.
6. Remove the stick: the icon goes and the log says it was dismounted.
7. Optionally a two-stick RAID1 (`mkfs.btrfs -m raid1 -d raid1 /dev/sdX1
   /dev/sdY1`): each stick alone must mount and read the same files.

Then writing, with the same stick (keep a copy of anything on it):

8. Plug it in: the log must say "as Btrfs::STICK, read/write", and
   Configure, Discs must show its state as "Mounted, read/write".
9. Copy a directory of files onto it with the Filer, rename one, retype
   one, delete one, make a directory; then *BtrfsCheck STICK must say "No
   problems found".
10. Configure, Discs, the stick's menu, Btrfs...: the profiles and usage
    are shown; set New files to zstd; make a subvolume "work", copy files
    into it, snapshot it read only as "work1"; saving into work1 must be
    refused; Scrub must find no errors.
11. Take the stick out (dismount first), on Linux: `sudo btrfs check
    --readonly /dev/sdX1` must find no error, `btrfs subvolume list`
    shows work and work1 (work1 read only), and every file copied matches
    by md5sum.
12. Format: Configure, Discs, select the stick, Format..., Btrfs, DUP data,
    zstd: it must mount again as Btrfs::<name>, read/write; on Linux
    `btrfs check` must find no error and `btrfs filesystem df` show DUP.
