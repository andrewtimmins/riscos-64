# Btrfs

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

## Phases

1. **P1, read only** (this branch): mount from any block device the
   kernel gives (GPT and MBR partitions, whole devices, `*Loop` image
   files), the superblock mirrors, the chunk tree with single, DUP and
   RAID1 (one device of it), every tree, subvolumes and snapshots,
   directories, inline, regular, prealloc and hole extents, zlib, LZO and
   zstd, all four checksum types verified, symbolic links, xattrs; the
   module, the Free entry, the Discs page key; host tests against images
   made by mkfs.btrfs and filled by Linux.
2. **P2, write**, only after P1 is proven on the boards.  Btrfs is never
   written in place: every change copies the tree blocks it touches to
   new places (copy on write) up to new roots, and the superblock that
   points at the new roots is written last, after a flush, so that a
   power cut leaves the old or the new tree, never a mix.  What that
   needs: an allocator for metadata and data space (from the extent tree
   and the free space tree, which must both be kept right), B-tree insert,
   delete, split and merge with key fix-up in the parents, the extent
   tree's reference counts (skinny METADATA_ITEMs, EXTENT_DATA_REFs,
   shared blocks of snapshots), checksum items for every data sector
   written, block group items' used bytes, root items' new bytenr and
   generation, the superblock's bytes_used, generation and backup roots,
   and all three superblock copies.  A transaction is one VFS operation
   (as ExtFS's), committed as above.  Snapshots stay read only; writes
   into a subvolume that shares blocks with a snapshot must take the
   shared path (FULL_BACKREF), which is the hardest part and is why P2 is
   its own phase.  Tests: `btrfs check --readonly` clean after every run,
   Linux mounting the image and reading back every file byte for byte,
   and the power-failure test ExtFS has (stop after each write; the
   volume must mount and check clean at every point).
3. **P3**, Format as Btrfs in the disc manager (an own mkfs: single
   data, DUP metadata on one device, CRC-32C, the free space tree, a
   label) and a checker (`check` operation: the trees' structure and
   checksums, read only; repairs are for Linux's `btrfs check`).

## Decisions for Andy

1. **Write support (P2) off by default** when it comes: mounts read only
   unless *Configure BtrfsWrite (and a switch on the Discs page) is on,
   until it has run on both boards for a while.  Recommended: yes.
2. **The root is the top level (5), not the default subvolume.**  Linux
   mounts the default subvolume; showing the top level instead makes every
   subvolume visible, which suits a disc manager.  Recommended: top level.
3. **A volume with an unreplayed log** mounts read only without replaying
   it (above).  Replaying the log is P2 work.  Recommended: as is.
4. **Multi-device volumes** are out of scope until asked for.
5. **Number 165 and the name Btrfs** (Doc.Plans.Allocations 8).
6. **P3 mkfs is our own** (btrfs-progs is GPL and stays on the host).

## Not done

Write (P2), mkfs and the checker (P3), multi-device and RAID0/10/5/6,
log tree replay, encryption, verity checking, zoned devices, the extent
tree v2 and raid stripe tree formats, quotas.

## Testing

* **Host** (Sources.FileSys.Btrfs test, `gmake test`): the driver's own
  sources built for Linux with AddressSanitizer, against images made by
  mkfs.btrfs and filled by Linux through a loop mount: every scenario's
  tree walked by our driver and by Linux (test.linuxwalk) and compared
  object by object (name, type, size, mode, owner, links, times, CRC of
  the contents, link target, xattrs), then `btrfs check --readonly`.
  Scenarios: compress-force zstd with per-directory zlib, LZO and zstd;
  4 KiB nodes; XXH64, SHA-256 and BLAKE2b checksums; DUP (one copy
  flipped, read from the other); single; mixed block groups; RAID1, each
  device alone; `--rootdir` images with 512 and 4096 byte sectors and the
  first superblock destroyed; damage (a data byte flipped must give a
  checksum error, never wrong data; 120 damaged metadata copies must give
  an error or the right data, never a fault or a hang); a zeroed image
  refused.
* **QEMU** (Images.BCM2837 test.btrfs): a card made by
  test.mkbtrfscard, auto-mounted, catalogued, small and large files of
  each compression typed, dumped at their ends and copied whole (three
  compressed extents each), a subvolume and a snapshot read, and a Save
  refused as read only.

### On the board (a USB stick)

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
