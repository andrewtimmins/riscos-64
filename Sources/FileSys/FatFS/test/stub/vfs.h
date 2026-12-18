/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* vfs.h: the kernel's VFS core, as modules use it (Doc.Kernel.Architecture,
 * "Storage"; Doc.Reference.OS, OS_VFS).
 *
 * Two kinds of module use it, both SMP-safe, both at EL1 (OS_VFS refuses
 * a program):
 *
 *   - Format drivers, which know one on-disc format.  A driver gives the
 *     kernel a table of operations on its objects (vfs_driver_t) with
 *     OS_VFS AddDriver, then mounts each disc it has with Mount.  The
 *     kernel calls the operations directly, as C functions, on any CPU,
 *     never holding the RISC OS lock.  A driver sees only its own disc
 *     (the value it mounted it with) and its own numbers for objects
 *     (inos, never 0); the kernel keeps everything else.
 *
 *   - Front ends, such as FileSwitch, which give software its interface to
 *     files.  They work with the kernel's mounts, nodes (one for each
 *     object in use) and open files, as handles, through OS_VFS; every
 *     handle given out is counted, and must be released.
 *
 * Locking, as the kernel does it for drivers.  A disc's directory
 * operations (lookup, create, remove, rename, read_dir) are called one at
 * a time.  An object's data operations (read, write, truncate, set_attr)
 * are called one at a time for that object, but alongside other objects'
 * and alongside directory operations.  get_attr may be called under
 * either.
 *
 * Removal.  After remove, the object must stay readable until forget is
 * called for its ino, which the kernel does once nothing has it open.
 * forget is called for objects that were not removed too, when nothing
 * has them any more; a driver may ignore those.
 *
 * Names are one component, at most VFS_NAME_MAX bytes, and are matched as
 * RISC OS matches them: without regard to case, keeping the case they were
 * made with.
 *
 * Opening.  open, if a driver has it, is called for each file opened on
 * one of its objects, with the special field of the name it was opened by
 * (fs#special:, NULL if none) on a disc mounted VFS_MOUNT_SPECIAL; what it
 * sets *data to is given to read and write on that file, and to close
 * when the file is closed.  Without open, data is NULL.  open and close
 * are called under the object's data lock.
 *
 * Memory.  Read and Write check the buffer as the program on whose behalf
 * the call is made sees it (its application space, and memory it may
 * reach), so a front end passes callers' buffers straight through. */

#ifndef vfs_h
#define vfs_h

#include <stdbool.h>
#include <stdint.h>

#include "kernel.h"

#define VFS_DRIVER_VERSION 4u         /* 4: vfs_attr_t has btime (05/12/2026) */
#define VFS_NAME_MAX       255u

/* Object kinds, as OS_File gives them in R0. */
#define VFS_NOT_FOUND 0u
#define VFS_FILE      1u
#define VFS_DIRECTORY 2u
#define VFS_IMAGE     3u   /* a file a filing system is kept in */
/* Beyond RISC OS's kinds: a name that leads to another name.  Only a
 * driver that says VFS_DRIVER_LINKS gives one, and RISC OS's own names
 * (FileSwitch) see what it leads to, never the link itself. */
#define VFS_SYMLINK   4u
/* POSIX's FIFO (mkfifo): a named pipe.  Only a driver that says
 * VFS_DRIVER_FIFOS holds one; it keeps the object (its kind, access and
 * mode) and nothing else, as the data goes through a pipe the kernel
 * makes for it while it is open.  FileSwitch shows it as an empty file
 * that cannot be opened. */
#define VFS_FIFO      5u
/* POSIX's socket node (bind of an AF_UNIX socket to a name): kept as a
 * FIFO is, by a driver that says VFS_DRIVER_FIFOS, with its access and
 * mode and nothing else; the socket itself is the kernel's while it is
 * bound (Kernel c.mqueue).  FileSwitch shows it as an empty file that
 * cannot be opened, and so does a POSIX open (ENXIO, as Linux's). */
#define VFS_SOCKET    6u

/* The attribute bits (FileSys.FileSwitch hdr.HighFSI:206-210). */
#define VFS_ACCESS_READ         0x01u
#define VFS_ACCESS_WRITE        0x02u
#define VFS_ACCESS_LOCKED       0x08u
#define VFS_ACCESS_PUBLIC_READ  0x10u
#define VFS_ACCESS_PUBLIC_WRITE 0x20u

/* Errors about a disc's objects are numbered as FileCore's filing systems
 * number them, by the filing system the disc is mounted as: &10000 +
 * number * 256 + FileCore's code (FileSys.FileCore hdr.FileCoreErr).  A
 * driver should number its own errors the same way. */
#define VFS_ERROR_NUMBER(fs_number, code) (0x10000u + (fs_number) * 256u + (code))

/* What of POSIX's description of an object a disc actually holds.  On
 * the way out, a driver sets these in "have" to say which of the fields
 * below it filled in; on the way in, a caller sets them to say which it
 * means to change, and the driver leaves the rest alone.
 *
 * A format that holds none of it leaves have 0, and the kernel works
 * what it can out of RISC OS's half, as it did before any of this was
 * here: a mode out of the access bits, one time out of the timestamp,
 * one owner and one link.  That is a fair answer for a FAT card and it
 * is not an invented one, because the kernel says where it came from. */
#define VFS_ATTR_MODE   1u         /* mode */
#define VFS_ATTR_OWNER  2u         /* uid and gid together */
#define VFS_ATTR_LINKS  4u         /* links */
#define VFS_ATTR_TIMES  8u         /* mtime, ctime and atime together */
/* Not fields but what the object is: a stream (5.30's fsopen_Interactive,
 * PipeFS), whose reads FileSwitch passes to the driver wherever the file
 * pointer is, and whose driver ends a read at the end of the stream by
 * reading nothing; and, with it, MORE while something may still write to
 * it, so that it is not at its end yet whatever its size (OS_Args 5). */
#define VFS_ATTR_STREAM 16u
#define VFS_ATTR_MORE   32u
/* btime holds when the object was made (Doc.Plans.CreationTime).  Set by
 * a driver whose format keeps it (ADFS G, FAT, NTFS, an SMB server's);
 * clear means "not recorded", and nothing derives it from another time.
 * The driver sets it itself on create; the kernel never asks a driver to
 * change it, so set_attr ignores it. */
#define VFS_ATTR_BTIME  64u

/* An object's attributes, both systems' descriptions of it.
 *
 * Neither half is worked out from the other where a disc holds both: a
 * file type is not a mode and a mode is not a file type, and a system
 * that derived one would lose whichever it did not store.  Where a disc
 * holds only RISC OS's half, which is every format but ADFS G, the
 * kernel derives POSIX's and says so by leaving the bit clear in have
 * (Doc.Interface.Discs). */
typedef struct {
  uint32_t kind;
  uint32_t access;           /* RISC OS's attribute bits */
  uint32_t load, exec;       /* a file type and time, or two addresses */
  uint64_t size;

  uint32_t have;             /* VFS_ATTR_: which of the rest mean anything */
  uint32_t mode;             /* POSIX's permission bits; the kind is above */
  uint32_t uid, gid;
  uint32_t links;            /* how many names lead to the object */
  int64_t  mtime, ctime, atime;   /* nanoseconds since the start of 1970, UTC */
  int64_t  btime;            /* when it was made, with VFS_ATTR_BTIME; the same scale */
} vfs_attr_t;

/* A directory entry, as read_dir gives it. */
typedef struct {
  vfs_attr_t attr;
  char       name[VFS_NAME_MAX + 1];
} vfs_entry_t;

/* A format driver's operations. */
/* A driver's flags.  VFS_DRIVER_LINKS: the format can hold more than one
 * name for an object, or a name that leads to another name, so the driver
 * has link, symlink and read_link.  A format that cannot, as a RISC OS
 * disc cannot, leaves the flag clear and those operations NULL, and the
 * kernel refuses the calls with EPERM, which is what POSIX expects of a
 * filing system without links. */
#define VFS_DRIVER_LINKS 1u
/* VFS_DRIVER_STREAMS: the driver's files may be streams (VFS_ATTR_STREAM)
 * whose reads wait for writes, so the kernel does not hold an object's
 * lock across a read or a write of it; the driver keeps its objects
 * consistent itself (PipeFS). */
#define VFS_DRIVER_STREAMS 2u
/* VFS_DRIVER_FIFOS: the format can hold a FIFO (create with kind
 * VFS_FIFO) and a socket node (VFS_SOCKET).  Without it the kernel
 * refuses mkfifo with &4BF, which carries EPERM, as it refuses links on a
 * format without them, and bind of an AF_UNIX socket likewise. */
#define VFS_DRIVER_FIFOS 4u
/* VFS_DRIVER_XATTRS: the format holds extended attributes (ADFS G;
 * Doc.Interface.Discs, "Extended attributes"), so the driver has the four
 * xattr operations at the end of its table.  Without it the kernel never
 * looks at them, so a table built before they were there is still good,
 * and refuses the calls with &495, which carries ENOTSUP. */
#define VFS_DRIVER_XATTRS 8u
/* VFS_DRIVER_POSIX_ONLY: the filing system means nothing to a RISC OS
 * program (ProcFS, /proc), so it is in no list of filing systems
 * (VFS_FilingSystem) and FileSwitch never offers it; its discs are
 * reached by POSIX names alone, and mounted VFS_MOUNT_POSIX_ONLY. */
#define VFS_DRIVER_POSIX_ONLY 16u
/* VFS_DRIVER_DISC_OPS: the driver has dismount and name_disc at the very
 * end of its table (after the xattr operations, which it must then have
 * as members, NULL if it has not the flag for them): the disc manager's
 * and the Filer's Dismount and Name disc (OS_VFS 52 and 53; Doc.Plans.
 * DiscManager).  Without it the kernel never looks at them. */
#define VFS_DRIVER_DISC_OPS 32u
/* VFS_DRIVER_FORMAT_OPS: the driver has check and format after the disc
 * operations (it must have VFS_DRIVER_DISC_OPS's members too): OS_VFS 54
 * and 55, the disc manager's Check and Format (Doc.Plans.DiscManager). */
#define VFS_DRIVER_FORMAT_OPS 64u

/* VFS_DRIVER_NAME_CACHE: the kernel may remember what lookup said for a
 * name in a directory, that an ino is there or that nothing is, and
 * answer again from memory (Kernel h.namecache).  A driver says it only if
 * its directories change through the VFS alone (create, remove, rename,
 * link, symlink), any ino that moves is reported (OS_VFS 26, Renumber)
 * and get_attr answers for any ino lookup gave until it is removed and
 * forgotten.  Not for a driver whose names change by themselves (ProcFS,
 * ResourceFS) or from elsewhere (a network disc). */
#define VFS_DRIVER_NAME_CACHE 128u

/* VFS_DRIVER_FLUSH: the driver has flush after the format operations (it
 * must have VFS_DRIVER_FORMAT_OPS's members, and so the disc and xattr
 * ones, too, NULL where it has not their flags).  A driver that keeps
 * something of an object in memory to write later (ADFS keeps a length
 * written by write and writes its directory after the data: "Lengths
 * written later" in its c.module) writes it when flush is called:
 * VFS_FLUSH_SYNC from VFS_Sync (FileSwitch's close and flush, fsync),
 * before the device's cache is written out; VFS_FLUSH_CLOSE as a file
 * that was opened for writing is closed, which need not write anything
 * (POSIX's close does not sync).  Called under the object's data lock.
 * 26/11/2026 (tfileio). */
#define VFS_DRIVER_FLUSH 256u

#define VFS_FLUSH_SYNC  0u
#define VFS_FLUSH_CLOSE 1u

/* VFS_DRIVER_KEEPS_REMOVED: the format keeps an object that has lost its
 * last name usable (read, written, truncated, by its ino) until forget,
 * and finishes it off itself, also after a power cut: ExtFS's list of
 * orphaned inodes.  The kernel then simply removes an open file's name
 * and leaves the object where it is, instead of moving it to a
 * directory of its own to be removed at the last close (Kernel
 * c.vfscore, "Orphans").  10/12/2026 (trmiu). */
#define VFS_DRIVER_KEEPS_REMOVED 512u

typedef struct vfs_driver {
  uint32_t    version;       /* VFS_DRIVER_VERSION */
  uint32_t    flags;         /* VFS_DRIVER_ */
  const char *name;          /* the driver's own, for the log: "RAMFS" */

  /* The filing system this driver offers, which is not the same thing as
   * the driver's own name: RAMFS the module offers RAM the filing
   * system.  They are here rather than only in the mount because a
   * filing system exists as soon as a driver for it does, with no disc
   * in the machine: *ADFS selects ADFS on a RISC OS with an empty drive,
   * and then says "disc not found" when something is asked of it, which
   * is a far more useful answer than "there is no such filing system". */
  const char *fs;            /* "RAM", "ADFS", "FatFS" */
  uint32_t    fs_number;     /* its filing system number */

  /* *ino = 0 if dir has no object called name. */
  _kernel_oserror *(*lookup)(void *disc, uint64_t dir, const char *name, uint64_t *ino);
  _kernel_oserror *(*get_attr)(void *disc, uint64_t ino, vfs_attr_t *attr);
  /* Sets load, exec and access; kind and size are ignored. */
  _kernel_oserror *(*set_attr)(void *disc, uint64_t ino, const vfs_attr_t *attr);
  /* A new object in dir, of attr's kind, with its load, exec and access;
   * the kernel has checked there is none of that name. */
  _kernel_oserror *(*create)(void *disc, uint64_t dir, const char *name,
                             const vfs_attr_t *attr, uint64_t *ino);
  /* Takes ino, called name, out of dir; a directory only once it is empty
   * (the kernel checks). */
  _kernel_oserror *(*remove)(void *disc, uint64_t dir, const char *name, uint64_t ino);
  /* Moves ino from from_dir, called from, to to_dir, called to, where the
   * kernel has checked there is nothing else of that name. */
  _kernel_oserror *(*rename)(void *disc, uint64_t ino, uint64_t from_dir, const char *from,
                             uint64_t to_dir, const char *to);
  /* The entry at *index, in the directory's own order; *index is then the
   * next one's.  *end is set, and entry untouched, when there are no more. */
  _kernel_oserror *(*read_dir)(void *disc, uint64_t dir, uint64_t *index, vfs_entry_t *entry,
                               bool *end);
  /* Up to length bytes at offset; *done is how many there were.  data is
   * what open gave for the file. */
  _kernel_oserror *(*read)(void *disc, uint64_t ino, void *data, uint64_t offset,
                           void *buffer, uint64_t length, uint64_t *done);
  /* Writes, extending the file, with zeros over any gap, as needed. */
  _kernel_oserror *(*write)(void *disc, uint64_t ino, void *data, uint64_t offset,
                            const void *buffer, uint64_t length);
  /* Makes the file size bytes long, with zeros past its old end. */
  _kernel_oserror *(*truncate)(void *disc, uint64_t ino, uint64_t size);
  /* The disc's free space and size, in bytes. */
  _kernel_oserror *(*space)(void *disc, uint64_t *free, uint64_t *size);
  /* Nothing has ino any more (see the header). */
  void (*forget)(void *disc, uint64_t ino);
  /* A file opened on ino, as VFS_OPEN_ flags say, by a name with special
   * (NULL if none): *data for its reads, writes and close.  May be NULL. */
  _kernel_oserror *(*open)(void *disc, uint64_t ino, unsigned flags, const char *special,
                           void **data);
  /* The file open gave data for is closed.  May be NULL. */
  void (*close)(void *disc, uint64_t ino, void *data);

  /* With VFS_DRIVER_LINKS only; NULL without it.
   *
   * link: another name in dir for ino, which is never a directory (the
   * kernel checks), so that directories stay a tree.  The object goes
   * when the last name leading to it is removed and nothing has it open,
   * which is when forget comes for it.
   *
   * symlink: a new object in dir, called name, of kind VFS_SYMLINK,
   * leading to target, which is any string the kernel gives; it is a
   * name, which may be absolute or relative, and the kernel follows it.
   *
   * read_link: what symbolic link ino leads to, into buffer; *length is
   * its whole length, and what is put in buffer is cut short to size. */
  _kernel_oserror *(*link)(void *disc, uint64_t dir, const char *name, uint64_t ino);
  _kernel_oserror *(*symlink)(void *disc, uint64_t dir, const char *name,
                              const char *target, uint64_t *ino);
  _kernel_oserror *(*read_link)(void *disc, uint64_t ino, char *buffer, uint64_t size,
                                uint64_t *length);

  /* With VFS_DRIVER_XATTRS only (above); absent from a table without it.
   * The kernel checks names, sizes and who may (Doc.Interface.Discs) and
   * holds the object's lock across each call and the get it makes first,
   * so a driver only keeps them.  name is the whole name, "user.x".
   *
   * get_xattr: the value of name into buffer, cut short to size; *length
   * its whole length, and *found false (and *length 0) if ino has none
   * called name.
   *
   * list_xattr: every name ino has, each ended by a zero byte, into
   * buffer, cut short to size; *length the whole list's length.
   *
   * set_xattr: name given value, made or replaced.  A driver whose
   * object would grow past what it holds gives &499 (ENOSPC).
   *
   * remove_xattr: name taken away; the kernel has seen it is there. */
  _kernel_oserror *(*get_xattr)(void *disc, uint64_t ino, const char *name, void *buffer,
                                uint64_t size, uint64_t *length, bool *found);
  _kernel_oserror *(*list_xattr)(void *disc, uint64_t ino, char *buffer, uint64_t size,
                                 uint64_t *length);
  _kernel_oserror *(*set_xattr)(void *disc, uint64_t ino, const char *name,
                                const void *value, uint64_t length);
  _kernel_oserror *(*remove_xattr)(void *disc, uint64_t ino, const char *name);

  /* With VFS_DRIVER_DISC_OPS only.
   *
   * dismount: the disc let go of, as the driver lets go of it when its
   * module ends: what it keeps written back, VFS_Dismount (whose refusal
   * while something is using the disc it gives back, keeping the disc),
   * its memory freed, and Service_DiscDismounted issued with "FS::Disc",
   * as FileCore's *Dismount does.  The kernel holds nothing of the disc's
   * across the call.  NULL: the disc cannot be dismounted this way.
   *
   * name_disc: the disc's name on the disc set to name (already checked
   * by the kernel as a disc name: 1 to 31 characters, none of the control
   * characters or space . : $ / & @ ^ % \ # * " |: vfs_disc_char_bad);
   * the driver refuses a name its format cannot hold, saying what its
   * limit is (the kernel allows more than most formats do).  The kernel renames the mount after.  NULL: the
   * format's name cannot be changed (a read-only one). */
  _kernel_oserror *(*dismount)(void *disc);
  _kernel_oserror *(*name_disc)(void *disc, const char *name);

  /* With VFS_DRIVER_FORMAT_OPS only.
   *
   * check: the disc checked, its findings as lines of text into report
   * (cut short to size, ended by a zero).  With VFS_CHECK_REPAIR the
   * driver also mends what it can: it dismounts the disc first (refused
   * while it is in use), mends the device and mounts it again.  The
   * result is the driver's error, or NULL with the report saying whether
   * the disc was good.
   *
   * format: a new, empty disc of the driver's format made on device (a
   * block device, whole or a partition, which nothing has mounted; the
   * kernel has checked), called name (may be ""), the format's variant
   * in the low byte of flags (the driver's own: FatFS's 0 is FAT32, 1
   * exFAT), then mounted.  What it did as text into report.  uid and gid
   * are the new disc's maker (the kernel's choice, vfs_format_device: the
   * person at the console when an administrator's program, which runs as
   * root, formats it): a format that holds owners makes its root
   * directory theirs, so that they can make files in it; one that holds
   * none ignores them. */
  _kernel_oserror *(*check)(void *disc, uint32_t flags, char *report, size_t size);
  _kernel_oserror *(*format)(void *device, const char *name, uint32_t flags, char *report,
                             size_t size, uint32_t uid, uint32_t gid);

  /* With VFS_DRIVER_FLUSH only (above): what the driver keeps of ino to
   * write later, written; how is VFS_FLUSH_SYNC or VFS_FLUSH_CLOSE. */
  _kernel_oserror *(*flush)(void *disc, uint64_t ino, unsigned how);
} vfs_driver_t;

#define VFS_CHECK_REPAIR      1u     /* check's flags */
/* With VFS_CHECK_REPAIR: the repair asked for, not made: the driver
 * makes it when it next mounts the disc, before the kernel is given it
 * (ADFS: *CheckMap -Repair -AtBoot, the request a file in the disc's
 * root; Doc.Bugs.ADFSG G7).  For the disc the computer starts from,
 * which is always in use. */
#define VFS_CHECK_AT_MOUNT    2u
#define VFS_FORMAT_BOOT_OK    0x100u /* OS_VFS 55: the boot device's name was typed */

/* The most an extended attribute's name and value may be (Linux's
 * XATTR_NAME_MAX and XATTR_SIZE_MAX), and the error a driver gives when
 * an object's attributes would not fit. */
#define VFS_XATTR_NAME_MAX  255u
#define VFS_XATTR_SIZE_MAX  65536u
#define VFS_XATTR_FULL      0x499u

/* --- the block layer ------------------------------------------------------ */

/* What a block driver module gives the kernel (VFS_AddBlock).  It must
 * stay while the device is added, as a format driver's table must.
 *
 * read and write are called from any CPU and any thread, with no lock of
 * the kernel's held but the block cache's mutex (Kernel c.blockcache),
 * so a driver takes its own and must not call the block layer itself.  They may wait: a
 * driver that talks to hardware will.  Sectors are numbered from 0 and
 * are all of one size; a device whose size is not a power of two is not
 * something this layer describes. */
#define BLOCK_DRIVER_VERSION 3u

struct block_identity;

/* Flags. */
#define BLOCK_READ_ONLY  1u   /* write is NULL, or the medium is protected */
#define BLOCK_REMOVABLE  2u   /* the medium can be taken out */
/* BLOCK_UNCACHED: the driver is itself a client of the block layer (the RAID
 * module reads and writes its member devices), so the sector cache does not
 * sit in front of it: the cache sends one command at a time to any driver
 * (its io lock), and a driver that waited for another device's command
 * while holding it would wait for itself.  Reads and writes go straight to
 * it; the devices it uses have caches of their own. */
#define BLOCK_UNCACHED   4u
/* BLOCK_SLICE: set by the kernel on a device that is a slice of a BSD or Solaris
 * label, a Sun SMI label or an Apple partition map (c.partsub) rather than an
 * entry of an MBR or GPT; its info type is (scheme << 8 | the label's type). */
#define BLOCK_SLICE      8u

typedef struct {
  uint32_t    version;        /* BLOCK_DRIVER_VERSION */
  uint32_t    flags;          /* BLOCK_ */
  const char *name;           /* the kind: "SD", "USB", "Loop" */
  void       *handle;         /* the driver's own */
  uint64_t    sectors;        /* how many there are */
  uint32_t    sector_size;    /* bytes in each, a power of two */
  uint32_t    reserved;

  const void *(*read)(void *handle, uint64_t sector, uint32_t count, void *to);
  const void *(*write)(void *handle, uint64_t sector, uint32_t count, const void *from);

  /* Version 2 (Doc.Plans.DiscManager 5.2): what the device is, for the
   * Discs page's Info window (VFS_DeviceIdentity), or NULL.  Fills in
   * what the driver knows, from what it read when the device came (it
   * must not talk to the hardware here), and returns true.  A driver of
   * version 1 has no such member, and the kernel does not look for it. */
  bool (*identify)(void *handle, struct block_identity *to);

  /* Version 3 (Doc.Plans.NVMe 3.2), either may be NULL: flush asks the
   * device to put what its own write cache holds on the medium (called
   * after the block cache has written a sync's sectors back, VFS_Sync);
   * discard tells it the sectors' contents are no longer wanted (TRIM:
   * VFS_Discard), whole-device sector numbers. */
  const void *(*flush)(void *handle);
  const void *(*discard)(void *handle, uint64_t sector, uint64_t count);
} block_driver_t;

/* What VFS_DeviceIdentity fills in: who made the device and what it is,
 * as its driver knows it.  details is lines of "Label\tvalue\n" with
 * whatever else the bus says (an SD card's CID and CSD fields); every
 * string ends with a 0, and is empty if not known. */
typedef struct block_identity {
  char maker[32];             /* the maker, as the device names it, or its number */
  char model[48];             /* the product */
  char revision[16];
  char serial[40];
  char details[512];
} block_identity_t;

/* What VFS_BlockInfo fills in. */
typedef struct {
  char     name[16];          /* "SD0", or "SD0/1" for a partition of it */
  char     kind[12];          /* the driver's name */
  uint64_t sectors;
  uint32_t sector_size;
  uint32_t flags;             /* BLOCK_ */
  uint64_t start;             /* its first sector on the whole device */
  uint32_t partition;         /* 0 for the whole device, else which one */
  uint32_t type;              /* the partition type, as the table gives it */
} block_info_t;

/* What VFS_BlockStats fills in: a device's I/O since it was added, as
 * Linux's /proc/diskstats gives it (Documentation/admin-guide/iostats):
 * the requests the block layer gave its driver, after its sector cache,
 * so a read the cache answered is not one.  A partition's are the
 * requests that fell inside it, and are in its whole device's as well.
 * Sectors are of 512 bytes whatever the device's are; times are in
 * milliseconds.  Nothing is merged, discarded or flushed by this layer,
 * so those are 0. */
typedef struct {
  uint64_t reads, reads_merged, read_sectors, read_ms;
  uint64_t writes, writes_merged, write_sectors, write_ms;
  uint64_t in_flight, io_ms, queue_ms;
  uint64_t discards, discards_merged, discard_sectors, discard_ms;
  uint64_t flushes, flush_ms;
} block_stats_t;

/* The kernel's objects, as handles. */
typedef struct vfs_mount vfs_mount_t;
typedef struct vfs_node  vfs_node_t;
typedef struct vfs_file  vfs_file_t;

/* A disc's name: the one rule for it, which NameDisc (VFS_NameDisc)
 * refuses a name by and VFS_Mount cleans one by.  A character is bad if it
 * is a control character or space, or one of . : $ / & @ ^ % \ # * " |
 * (FileSwitch's own bad characters and the separators of a path).  A
 * driver that takes a disc's name from its label cleans it with
 * vfs_disc_name_clean before it mounts, so that the name it keeps is the
 * name the kernel has. */
static inline bool vfs_disc_char_bad(char c)
{
  const char *bad = ".:$/&@^%\\#*\"|";

  if ((unsigned char)c <= ' ')
    return true;
  for (; *bad != 0; bad++)
    if (*bad == c)
      return true;
  return false;
}

/* name with each bad character made an underline. */
static inline void vfs_disc_name_clean(char *name)
{
  for (; *name != 0; name++)
    if (vfs_disc_char_bad(*name))
      *name = '_';
}

/* Mounting: VFS_Mount's R7.  VFS_MOUNT_READ_ONLY: the kernel refuses
 * anything that would change the disc, so its driver need not provide
 * those operations.  VFS_MOUNT_NO_DISC_NAME: the filing system has one
 * disc, known without a name, as ResourceFS's is (Resources:$.X).
 * VFS_MOUNT_SPECIAL: the filing system takes special fields
 * (fs#special:), which open is given; without it, a file opened with one
 * is refused (&40F). */
#define VFS_MOUNT_READ_ONLY    1u
#define VFS_MOUNT_NO_DISC_NAME 2u
#define VFS_MOUNT_SPECIAL      4u
/* VFS_MOUNT_DEVICE: R8 is the block device the disc is on, so that the
 * kernel can tell which discs share a card (Kernel c.loaderdisc).
 * VFS_MOUNT_AT_DIRECTORY is the kernel's, never a driver's, and is in
 * VFS_MountInfo's R4: the disc is mounted at a directory of another, as
 * Linux mounts /boot, and is reached only through it, so it is in no list
 * of discs (Doc.Interface.Discs, "Mount points").  A driver dismounting
 * all its discs dismounts those first: the directory they are mounted at
 * keeps the other disc in use. */
#define VFS_MOUNT_DEVICE       8u
#define VFS_MOUNT_NAME_BACK      1024u   /* KernelLib h.vfs */
#define VFS_MOUNT_UTF8_NAMES     2048u   /* KernelLib h.vfs */
#define VFS_MOUNT_NAME_BACK_SIZE 24u
#define VFS_MOUNT_AT_DIRECTORY 16u
/* VFS_MOUNT_OWN_OPENS: the filing system keeps its own rule on objects
 * already open, and VFS_OPEN_EXCLUSIVE (FileCore's rule, below) is not
 * applied to it.  On 5.30 that rule is FileCore's own, not FileSwitch's:
 * PipeFS lets a pipe open for writing be opened for reading, which is
 * what a pipe is for, and refuses only what its own entries refuse
 * (FileSys.PipeFS s.PipeFS, ErrorBlock_PipeFS_FileOpen). */
#define VFS_MOUNT_OWN_OPENS    32u
/* VFS_MOUNT_IMAGE: what is in an image file, which FileSwitch mounts for
 * an image filing system (OS_FSControl 35) when its walk goes into the
 * file (FileSys.FileSwitch h.fsmodule).  Like a disc mounted at a
 * directory it is in no list of discs and found by no name: it is reached
 * only through the file, by FileSwitch, as 5.30's FileSwitch reached an
 * image only through its path (s.Ensure). */
#define VFS_MOUNT_IMAGE        64u
/* VFS_MOUNT_POSIX_ONLY: a disc of a VFS_DRIVER_POSIX_ONLY driver, reached
 * by its POSIX name (/proc) alone: in no list of discs that RISC OS's
 * front ends read (VFS_NextMount, VFS_MountNames), so neither FileSwitch
 * nor the Filer shows it (Doc.Plans.UnixEnv 2.3). */
#define VFS_MOUNT_POSIX_ONLY   128u
/* VFS_MOUNT_HIDDEN is the kernel's, never a driver's, and is in
 * VFS_MountInfo's R4 and VFS_MountNames' R3: the disc is another system's
 * boot or firmware partition (an EFI system partition, a bootable
 * partition on a device we did not boot from, a FAT volume holding a boot
 * loader's files there, or our own firmware partition when it could not
 * be mounted at !Boot.Loader: Kernel c.bootpart).  It stays mounted and
 * is found by its name (FatFS::BOOT_MNJRO.$) as any disc is, and the
 * Discs page lists it, but the icon bar does not show it, as RISC OS
 * shows a Pi's firmware partition nowhere but at !Boot.Loader
 * (Doc.Interface.Discs, "Boot partitions"). */
#define VFS_MOUNT_HIDDEN       256u

/* Opening: VFS_Open's R2.  VFS_OPEN_EXCLUSIVE asks for RISC OS's rule, as
 * FileCore kept it: a file open for writing may not be opened again, nor
 * one open at all opened for writing (FileSys.FileCore hdr.FileCoreErr
 * :110).  POSIX will not ask for it. */
#define VFS_OPEN_READ      1u
#define VFS_OPEN_WRITE     2u
#define VFS_OPEN_EXCLUSIVE 4u
/* VFS_OPEN_PATH: the object only, as POSIX's O_PATH opens it, to be named
 * by (fstat, the *at calls, readlinkat with an empty name): never read or
 * written, the driver's open and close not called, and a FIFO or a link
 * opened as itself. */
#define VFS_OPEN_PATH      8u
/* VFS_OPEN_SHARE_READ, with VFS_OPEN_WRITE and VFS_OPEN_EXCLUSIVE: the
 * file is written only by the opener's own filing system, as an image
 * file is by its image filing system (FileSwitch, h.fsmodule), and may
 * still be opened again to read, as on 5.30 an archive open in SparkFS
 * could still be copied.  An open to write is still refused while it is
 * open, and it is not opened while another has it open to write. */
#define VFS_OPEN_SHARE_READ 16u
/* Bits 8 to 15: FileSwitch's handle for the file being opened, 0 for none.
 * The VFS takes no notice of it; a driver that stands for a filing system
 * module passes it on as the module's open entry's R3, as 5.30's FileSwitch
 * gave it (s.LowLevel; PRM 2-525), and every other driver ignores it. */
#define VFS_OPEN_HANDLE_SHIFT 8
#define VFS_OPEN_HANDLE_MASK  0xFF00u

/* Reading and writing: VFS_Read's and VFS_Write's R5.  Without flags the
 * buffer is checked as the program on whose behalf the call is made sees
 * it, so a front end passes a program's buffer straight through.
 * VFS_IO_OWN: the buffer is the calling module's own memory (its stack,
 * its workspace), checked as the module sees it. */
#define VFS_IO_OWN 1u

/* Removing: VFS_Remove's R3.  VFS_REMOVE_NOT_OPEN refuses an object that
 * is open, as FileCore did; without it, as POSIX's unlink, the object goes
 * once the last file open on it is closed. */
#define VFS_REMOVE_NOT_OPEN 1u

/* OS_VFS's reasons, in R0 (Doc.Reference.OS). */
enum {
  VFS_AddDriver    = 0,      /* R1 driver */
  VFS_RemoveDriver = 1,      /* R1 driver: once none of its discs is mounted */
  VFS_Mount        = 2,      /* R1 driver, R2 disc, R3 filing system name, R4 its
                              * number, R5 the disc's name, R6 its root's ino,
                              * R7 VFS_MOUNT_ flags, R8 the block device if
                              * VFS_MOUNT_DEVICE
                              * -> R0 mount (not counted: it is the driver's) */
  VFS_Dismount     = 3,      /* R1 mount: once nothing is using it */
  VFS_FindMount    = 4,      /* R1 filing system, R2 disc or 0 for its first
                              * -> R0 mount, counted, or 0 */
  VFS_NextMount    = 5,      /* R1 mount or 0 (released) -> R0 the next, counted, or 0 */
  VFS_ReleaseMount = 6,      /* R1 mount */
  VFS_MountInfo    = 7,      /* R1 mount -> R0 filing system name, R1 disc name,
                              * R2 filing system number, R3 root node, counted,
                              * R4 VFS_MOUNT_ flags */
  VFS_Lookup       = 8,      /* R1 directory node, R2 name -> R0 node, counted, or 0 */
  VFS_HoldNode     = 9,      /* R1 node */
  VFS_ReleaseNode  = 10,     /* R1 node */
  VFS_GetAttr      = 11,     /* R1 node, R2 vfs_attr_t to fill */
  VFS_SetAttr      = 12,     /* R1 node, R2 vfs_attr_t: load, exec and access */
  VFS_Create       = 13,     /* R1 directory node, R2 name, R3 vfs_attr_t -> R0 node,
                              * counted; an error if the name is taken */
  VFS_Remove       = 14,     /* R1 directory node, R2 name, R3 VFS_REMOVE_ flags: not
                              * a directory with anything in it */
  VFS_Rename       = 15,     /* R1 directory, R2 name, R3 directory, R4 new name:
                              * on one disc, onto nothing else */
  VFS_ReadDir      = 16,     /* R1 directory node, R2 index (0 first), R3 vfs_entry_t
                              * -> R0 1 if an entry was read, 0 at the end; R2 next */
  VFS_Open         = 17,     /* R1 node, R2 VFS_OPEN_ flags, R3 special field or 0
                              * -> R0 file */
  VFS_Close        = 18,     /* R1 file */
  VFS_Read         = 19,     /* R1 file, R2 offset, R3 buffer, R4 length, R5 VFS_IO_
                              * flags -> R4 read */
  VFS_Write        = 20,     /* R1 file, R2 offset, R3 buffer, R4 length, R5 VFS_IO_
                              * flags */
  VFS_Extent       = 21,     /* R1 file -> R2 its size */
  VFS_SetExtent    = 22,     /* R1 file, R2 size: zeros past its old end */
  VFS_Space        = 23,     /* R1 mount -> R2 free bytes, R3 the disc's size */
  VFS_NodeMount    = 24,     /* R1 node -> R0 its mount, not counted: as long as the node */
  VFS_FileNode     = 25,     /* R1 file -> R0 its node, not counted: as long as the file */

  /* The block layer.  A block driver is a module that can read and write
   * numbered sectors of something: an SD card, a USB stick, a file.  It
   * adds a device; the kernel looks for partitions on it and adds one
   * device for each; a format driver mounts whichever it is given
   * (Doc.Kernel.Architecture, "Storage"). */
  VFS_Renumber     = 26,     /* R1 mount, R2 the number it had, R3 the one it has */
  VFS_AddBlock     = 32,     /* R1 block_driver_t -> R0 the device */
  VFS_RemoveBlock  = 33,     /* R1 device: announced (Service_BlockDeviceRemoved),
                              * so what is mounted on it dismounts, then removed */
  VFS_FindBlock    = 34,     /* R1 name ("SD0", "SD0/1") -> R0 the device, or 0 */
  VFS_NextBlock    = 35,     /* R1 device or 0 -> R0 the next, or 0 at the end */
  VFS_BlockInfo    = 36,     /* R1 device, R2 a block_info_t to fill in */
  VFS_BlockRead    = 37,     /* R1 device, R2 sector, R3 count, R4 buffer */
  VFS_BlockWrite   = 38,     /* R1 device, R2 sector, R3 count, R4 buffer */
  VFS_AddLoop      = 39,     /* R1 a VFS file -> R0 a device made of it */
  VFS_BlockScan    = 40,     /* R1 device: look for partitions on it again */
  VFS_FilingSystem = 41,     /* R1 from (0 first) -> R0 next or 0, R1 name, R2 number */
  /* R1 from (0 first), R2 a buffer for the filing system's name, R3 a
   * buffer for the disc's, R4 the size of each -> R0 the one after it or
   * 0, R2 the filing system's number, R3 the disc's flags.  The names
   * are copied rather than pointed at: the mounts are the kernel's and a
   * program cannot read them where they are, and a Filer that lists the
   * discs is a program (Doc.Interface.Desktop, step 12). */
  VFS_MountNames   = 42,
  /* R1 device, or 0 for every device: write back now what the block
   * layer's sector cache holds for it (Kernel c.blockcache).  Writes are
   * otherwise written back a second after the last one; *ShutDown and
   * OS_Reset call this. */
  VFS_BlockFlush   = 43,
  /* R1 mount: dismount a disc that has gone, a stick pulled out or a
   * card taken out, whether or not anything is using it.  It is off the
   * list at once; what still holds a node or a file on it gets "Disc not
   * present" (&4D5) from then on, and the format driver is never called
   * for it again (Doc.Interface.Discs, "Discs coming and going"). */
  VFS_DismountGone = 44,
  /* R1 file: what has been written to its disc is on the disc when this
   * returns, or the error that stopped a deferred write of it is given,
   * once, to this caller.  FileSwitch's close and flush (OS_Find 0,
   * OS_Args 255), which RISC OS promises put the data on the disc. */
  VFS_Sync         = 45,
  /* R1 mount, R2 ino: the object changed behind the kernel's back, or is
   * about to (ResourceFS deregistering a module's files, or registering
   * others at the same names).  A program running from it keeps a copy
   * read now, and the kernel's cached pages of it go, so the next read
   * or run sees the driver's data again.  Call it while the old data can
   * still be read. */
  VFS_Changed      = 46,
  /* R1 device, R2 a block_stats_t to fill in, R3 its size: its I/O so
   * far (/proc/diskstats, vmstat -d).  R0 the size the kernel's is, so
   * that a caller built against a shorter one is given what it knows. */
  VFS_BlockStats   = 47,
  /* R1 which disc, as VFS_MountNames's R1 (the first listed at or after
   * it), R2 a
   * block_info_t to fill in -> R0 1 if the disc is on a block device
   * (VFS_MOUNT_DEVICE), which R2 then describes ("SD0/2", "USB0/1",
   * "Loop0"), 0 if it is not or there is no such disc.  A program may
   * call it, as it may VFS_MountNames: it copies, and is how the
   * Configure Discs page says where each disc is. */
  VFS_MountDevice  = 48,
  /* The reasons below copy, as MountNames and MountDevice do, and a
   * program may call them: they are how the Discs page (Doc.Plans.
   * DiscManager) sees every device, mounted or not.
   *
   * R1 which device (0 first), R2 a block_info_t, R3 a vfs_device_use_t
   * or 0 -> R0 the one after it, or 0 at the end; R2 and R3 filled in.
   * Every block device, whole devices and their partitions, in the
   * order they were added, each followed by its partitions. */
  VFS_DeviceNames  = 49,
  /* R1 a device's name ("SD0", "USB0/1"), R2 a block_stats_t, R3 its
   * size -> R0 the kernel's size, or 0 if there is no such device. */
  VFS_DeviceStats  = 50,
  /* R1 a device's name, R2 a block_identity_t -> R0 1 if its driver
   * described it (a partition is described as its whole device is), 0
   * if there is no such device or its driver says nothing. */
  VFS_DeviceIdentity = 51,
  /* R1 filing system, R2 disc name: the disc dismounted by its driver
   * (dismount, above).  A program may call it: anyone for a disc on a
   * removable device that is not an SD card (a USB disc, an image),
   * otherwise an administrator only (Doc.Plans.DiscManager D4). */
  VFS_DismountDisc = 52,
  /* R1 filing system, R2 disc name, R3 the new name: the disc renamed on
   * the disc (name_disc) and in the kernel's list.  An administrator only. */
  VFS_NameDisc     = 53,
  /* R1 filing system, R2 disc name, R3 flags (VFS_CHECK_), R4 a
   * buffer for the report, R5 its size: the disc checked by its driver
   * (check).  A program may call it; repairing is an administrator's. */
  VFS_CheckDisc    = 54,
  /* R1 a block device's name, R2 the filing system to format it as, R3
   * the new disc's name, R4 flags (the format's variant in the low byte,
   * VFS_FORMAT_BOOT_OK), R5 a buffer for the report, R6 its size: a new
   * disc made on the device by that filing system's driver (format).  An
   * administrator's only; refused while anything on the device is
   * mounted, and on the device the computer runs from unless
   * VFS_FORMAT_BOOT_OK says its name was typed. */
  VFS_FormatDevice = 55,
  /* R1 a whole device's name, R2 a vfs_partition_table_t, R3 its size ->
   * R0 the kernel's size, R2 filled in from the table on the device
   * (read again, not remembered), with VFS_PART_ flags saying what each
   * partition is to this machine.  Anyone may read it. */
  VFS_ReadPartitions = 56,
  /* R1 a whole device's name, R2 a vfs_partition_table_t, R3 flags
   * (VFS_FORMAT_BOOT_OK): the table written (MBR, or GPT with both its
   * copies and the protective MBR), then the device's partitions found
   * again and announced.  An administrator's only; refused while any
   * disc on the device is mounted, on the boot device without
   * VFS_FORMAT_BOOT_OK, and outright if the Loader partition's extent
   * would change (Doc.Plans.DiscManager 4.4). */
  VFS_WritePartitions = 57,
  /* R1 a device's name (whole or a partition), R2 flags (VFS_SECTORS_
   * WRITE, VFS_FORMAT_BOOT_OK), R3 its first sector, R4 how many (at most
   * VFS_SECTORS_MAX bytes' worth), R5 a buffer: raw sectors read or
   * written, for disc images and the benchmark (VFS_SECTORS_SYNC: the
   * device's cache written back after, its error given).  An administrator's only
   * (every file's bytes are in them); writing is refused while a disc on
   * the device is mounted, on the Loader partition and the whole boot
   * device always, and on the boot device's other partitions without
   * VFS_FORMAT_BOOT_OK. */
  VFS_Sectors = 58,
  /* Byte-range locks for a module (Doc.Plans.FileSharing 7): a file
   * server's for its clients, POSIX record locks shared with programs'
   * (OS_Descriptor 5's fcntl locks on the same objects: each in the
   * other's way), owned by a lock owner the module names in a domain of
   * its own.  R1 the node (0 with R2 2 or 3: every node), R2 what:
   *   0 set: R3 VFS_LOCK_ type (VFS_LOCK_UNLOCK takes the range out),
   *     R4 the first byte, R5 the last (all ones: to the end, however far
   *     it goes), R6 the owner, R7 the domain -> &4DC if another's lock
   *     is in the way; never waits (ask again);
   *   1 test: R3 to R7 as set -> R0 1 if another's lock is in the way,
   *     with R3 its type, R4 and R5 its range, R6 its owner (a task's id
   *     for a program's, else the module's owner), R7 its domain (0 for a
   *     program's); R0 0 if none;
   *   2 release: R6's locks in R7's domain on the node (or every node) go;
   *   3 release all of R7's domain's (the module ending).
   * A module lets its locks on a node go before it releases the node. */
  VFS_Lock = 59,
  /* R1 a block device (as OS_VFS 34 gives it), R2 its first sector, R3 how
   * many: the sectors' contents are no longer wanted (TRIM, Doc.Plans.NVMe
   * 3.2): the device's cache is written back, then its driver is told;
   * nothing on a device whose driver cannot.  Privileged callers only
   * (filing systems, the disc manager's module side). */
  VFS_Discard = 60,
  /* R1 1: work the calling module does for itself starts on this thread,
   * 0: it ends.  While it lasts, the buffers the module hands the kernel
   * (its stack, its workspace) are checked as its own, not as the program
   * whose SWI the thread is in, however deep, sees them: FileSwitch
   * brackets each call to a filing system module's entries with it, as
   * 5.30's filing systems used their own stacks for their own reads
   * (07/12/2026: ArchiveFS read a ZIP's local header into its stack for
   * Filer_Action, "No writable memory at this address").  A SWI from a
   * program inside it is the program's again.  Calls nest; each 1 needs
   * its 0.  Privileged callers only. */
  VFS_OwnWork = 61,
  /* A card bigger than its image (Kernel h.growdisc, Doc.Interface.Discs
   * "Filling the card").
   * R1 a partition's device (as OS_VFS 34 gives it) -> R0 1 if the grow
   * marker is on its whole device and this is the partition it means (the
   * one that ends furthest on): its driver grows the filing system now,
   * offline, before mounting it for writing, and then calls GrowDone.  The
   * boot screen's status line says what is happening.  Privileged callers
   * only (filing systems). */
  VFS_GrowQuery = 62,
  /* R1 a partition's device: the driver has done what it can (grown the
   * filing system, or found it cannot be): the marker is taken out, so that
   * it never runs again.  Privileged callers only. */
  VFS_GrowDone = 63,
  /* R1 a whole device's name: the marker put on it, so that the next start
   * grows its last partition and the filing system on it.  The Discs page's
   * "Grow to fill the disc".  An administrator's only. */
  VFS_GrowRequest = 64
};

/* VFS_Lock's types (as fcntl's F_RDLCK, F_WRLCK and F_UNLCK on Linux). */
#define VFS_LOCK_READ   0u
#define VFS_LOCK_WRITE  1u
#define VFS_LOCK_UNLOCK 2u
#define VFS_LOCK_SET     0u
#define VFS_LOCK_TEST    1u
#define VFS_LOCK_RELEASE 2u
#define VFS_LOCK_RELEASE_ALL 3u

/* VFS_ReadPartitions and VFS_WritePartitions's table.  Sectors are the
 * device's.  A GPT's GUIDs are kept as the disc holds them (the first
 * three fields little-endian), its name as UTF-8.  On reading, number is
 * the partition's number in the kernel's name for it ("SD0/2"), 0 if no
 * device was made for it; on writing it is ignored, as are the flags but
 * VFS_PART_BOOTABLE.  An MBR is written with at most four primary
 * partitions; one read with an extended chain says so (VFS_PART_LOGICAL)
 * and cannot be written back as it is. */
#define VFS_PARTITIONS_MAX 32u
#define VFS_TABLE_NONE     0u
#define VFS_TABLE_MBR      1u
#define VFS_TABLE_GPT      2u
#define VFS_TABLE_BOOT_DEVICE 1u     /* the table's flags: the device the computer runs from */
#define VFS_PART_BOOTABLE  1u        /* MBR's active flag */
#define VFS_PART_LOGICAL   2u        /* in an MBR's extended chain */
#define VFS_PART_LOADER    4u        /* the Loader partition: never moved, resized or deleted */
#define VFS_PART_MOUNTED   8u        /* a disc on it is mounted */
#define VFS_PART_BOOT_DISC 16u       /* the disc the computer runs from is on it */
typedef struct {
  uint64_t start, sectors;
  uint64_t attributes;        /* GPT's */
  uint32_t mbr_type;          /* MBR's type byte; on a GPT disc 0 */
  uint32_t flags;             /* VFS_PART_ */
  uint32_t number;
  uint32_t reserved;
  uint8_t  type_guid[16];     /* GPT's; zero on an MBR disc */
  uint8_t  unique_guid[16];   /* GPT's; zero to have one made */
  char     name[72];          /* GPT's */
} vfs_partition_t;
typedef struct {
  uint32_t        scheme;     /* VFS_TABLE_ */
  uint32_t        count;
  uint64_t        sectors;    /* the device's, on reading */
  uint32_t        sector_size;
  uint32_t        flags;      /* VFS_TABLE_ */
  uint64_t        first_usable, last_usable;  /* on reading: where partitions may go */
  uint8_t         disk_guid[16];  /* GPT's; zero to have one made */
  uint32_t        disk_signature; /* MBR's, at &1B8; 0 to have one made */
  uint32_t        reserved;
  vfs_partition_t part[VFS_PARTITIONS_MAX];
} vfs_partition_table_t;

#define VFS_SECTORS_WRITE  1u        /* VFS_Sectors's R2 */
#define VFS_SECTORS_SYNC   2u        /* and the device's cache written back after */
#define VFS_SECTORS_RESCAN 4u        /* with WRITE, after: a whole device's partitions found
                                      * again, a partition announced again so its disc is
                                      * mounted (the end of restoring an image) */
#define VFS_SECTORS_MAX    (1024u * 1024u)

/* What VFS_DeviceNames says of the disc mounted on a device, if any:
 * one mounted at a directory (the Loader partition at $.!Boot.Loader)
 * included, which MountNames passes over. */
typedef struct {
  uint32_t mounted;           /* 1 if a disc is mounted on the device */
  uint32_t flags;             /* its VFS_MOUNT_ flags */
  char     fs[16];            /* its filing system, "FatFS" */
  char     disc[32];          /* its name */
  uint64_t free, size;        /* its free space and size (VFS_Space), 0 if not known */
} vfs_device_use_t;

#endif
