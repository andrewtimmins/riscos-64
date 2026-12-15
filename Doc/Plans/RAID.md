Software RAID
=============

State at 15/12/2026: Built: the RAID module (Sources/HWSupport/RAID, SWIs
&831C0); see PRM 4.16.

Andy, 09/12/2026: "yeah lets implement software raid... add the required
changes to the !configure pages (for raid setup/management, etc)".
Written 09/12/2026 by traid.  Licence: Apache 2.0.  Written from the
published md v1 superblock and bitmap layouts (the kernel's public
md_p.h description of the on-disc format) and the RAID levels' own
definitions; no Linux md or mdadm code was read or copied.

1. Where it sits
----------------

RAID is a module (Sources.HWSupport.RAID, SMP-safe, drivers-are-smp-safe-
modules) that is both a client and a driver of the kernel's block layer
(Kernel c.block, OS_VFS 32 to 40):

    member block devices (SD0, USB0, NVMe0, SD0/2 ...)
              |  OS_VFS BlockRead / BlockWrite (the member's own cache)
          RAID module  (levels, parity, bitmap, resync)
              |  OS_VFS AddBlock, kind "MD": MD0, MD1 ...
    kernel block layer: partitions of MD0 found, Service_BlockDeviceAdded
              |
    ADFS, FatFS, NTFS, ExtFS mount an array as they mount any disc.

No format driver knows about RAID.  The array is a block device like any
other; its partitions (MD0/1) work.

The array's device is registered BLOCK_UNCACHED (Lib.KernelLib h.vfs, a flag
added for this: Kernel c.block).  The kernel's sector cache sends one command
at a time to any driver, under one lock (c.blockcache, io), and the array's
driver reads and writes its members through the same cache: with the array
cached, its write-back held that lock and waited on the lock again for the
member (found in QEMU on 09/12/2026: a format of an array hung the machine).
An uncached device goes straight to the driver; the members are cached as
any device is, so reads and writes of an array are still buffered and read
ahead, one layer down.

2. Levels
---------

  RAID 1   mirror of 2 or more members; reads rotate over the members in
           sync, writes go to all.
  RAID 0   stripe, chunk size 4 KiB to 1 MiB (default 512 KiB); members of
           unequal size are cut to the smallest (md's zones are not made;
           an md RAID 0 with unequal members is refused on assembly).
  RAID 5   3 or more members, rotating parity, md's four layouts (left and
           right, symmetric and asymmetric; default left-symmetric); one
           member may be missing.  Writes are read-modify-write when the
           array is whole and a few chunks are touched, reconstruct-write
           otherwise.
  RAID 10  4 or more members (2 copies, md's "near" layout n2; far and
           offset layouts are not made and are refused on assembly).

3. On-disc format
-----------------

md's version 1.2 superblock: 256 bytes plus a 16-bit role for each member
at 4 KiB from the start of the member (sector 8), magic 0xa92b4efc,
sb_csum the sum of the 32-bit words (with the carry folded in), the
data starting at data_offset (default 2048 sectors, 1 MiB).  An array
made here is read by Linux (mdadm --examine, --assemble) and the other way
round.  Fields used: set_uuid, set_name, ctime, level, layout, size,
chunksize, raid_disks, bitmap_offset, data_offset, data_size, super_offset,
recovery_offset, dev_number, device_uuid, utime, events, resync_offset
(all ones when clean), max_dev and dev_roles (role, 0xffff spare, 0xfffe
faulty).  feature_map bits 0 (bitmap) and 1 (recovery offset).

The write-intent bitmap is md's: a 256-byte bitmap superblock (magic
"bitm", version 4, uuid, events, events_cleared, sync_size, state,
chunksize in bytes) at bitmap_offset sectors from the member's superblock
with one bit per bitmap chunk from byte 256 (bit n of byte n/8).  The
default bitmap chunk is 1 MiB, doubled until there are at most a million
bits; it is on by default for RAID 1, 5 and 10 and not used for RAID 0.

Events: every state change (a member failing, a member added, clean stop)
rewrites the superblock on every member with events + 1.  A member whose
events lag the set's is stale: it is not used and shows as a spare to be
rebuilt.

4. Write hole and unclean starts
--------------------------------

Before a write touches a bitmap chunk whose bit is clear, the bit is set
and the bitmap sectors written to every member; only then does the data
go.  Bits are cleared lazily (the worker, a few seconds after the last
write into a chunk) and on a clean stop the bitmap is cleared and the
superblock marked clean (resync_offset all ones).  Assembly of an array
whose bitmap has bits set (or, without a bitmap, whose resync_offset is
not all ones) is an unclean start: the dirty chunks (or everything) are
resynced in the background (RAID 1 and 10: copy from the first member in
sync; RAID 5: parity recomputed from the data), the array usable at once.
A RAID 5 that is both unclean and degraded cannot be repaired by resync;
it is assembled, says so in the log and the notice, and is the owner's to
check (the same as md).

5. Behaviour
------------

* Assembly at boot and on hot plug: at start, and on every
  Service_BlockDeviceAdded, each block device is read at sector 8; devices
  with the same set_uuid form a set.  A complete set starts at once; an
  incomplete set that could run degraded starts 20 seconds after its
  first member was seen (so a late USB disc is not left out), and a
  member that arrives afterwards with current events joins in sync.
* Degraded: one log line and one notice ("MD0 is degraded: SD1 failed").
* A member that errors or is removed (Service_BlockDeviceRemoved) is marked
  faulty, the superblocks of the rest updated, and the array carries on.
  A write that fails on every member fails.
* Add a spare or replacement (RAID_Add): its metadata is written and, if
  the array is degraded, the rebuild starts at once; otherwise it stays a
  spare and takes the next failure.
* Resync, rebuild and scrub run in the module's worker thread (OS_Worker),
  128 KiB at a time under the array lock, sleeping between steps so that
  the desktop stays responsive (about a third of the time when the array
  is in use, less when it is idle); /proc/mdstat gives the progress.
  A scrub reads every member and compares: mirrors against each other,
  RAID 5 parity against the data; it counts mismatches (RAID_Scrub 1
  repairs them).
* Clean stop: Service_PreReset (&45, which OS_Reset and *Reboot send
  before the machine resets; Service_ShutDown, &7E, is the Switcher's
  vetoable announcement and is not used) stops every array (members flushed,
  bitmap cleared, superblocks marked clean); *RAIDStop does it for one.  A
  power cut, or a reset that sends no service, leaves the array unclean and
  the next start resyncs it.
* Every step is logged on the serial console (boot-shows-everything).

6. Interfaces
-------------

SWI chunk &831C0 (free in 5.30's hdr.SWIs and every branch on 09/12/2026):
RAID_Create 0, Assemble 1, Stop 2, Add 3, Remove 4, Fail 5, Status 6,
Scrub 7, Delete 8, Examine 9, Mdstat 10.  Errors &831C0 to &831DF.  Every
call that changes anything is an administrator's (root or group wheel,
as the Scheduler's); Status, Examine and Mdstat are anyone's.
Commands: *RAIDCreate, *RAIDStatus, *RAIDAssemble, *RAIDStop, *RAIDAdd,
*RAIDRemove, *RAIDFail, *RAIDScrub, *RAIDDelete, *RAIDExamine.
ProcFS: /proc/mdstat in Linux's format (Personalities, "md0 : active raid1
sdb[1] sda[0]", blocks, [2/2] [UU], resync progress).  Library header:
Lib.KernelLib h.raid.

7. Configure
------------

A new Configure page "RAID" (!RAIDSetup, beside Discs) in the Network
page's manner (h.uipage, as Scheduled jobs): toolbar sections Arrays and
Discs; the arrays a list (Name, Level, Size, State with the rebuild
percentage, Members) with Create..., Stop/Assemble, Scrub and Delete...
under it; the selected array's members a second list with Add spare...,
Replace..., Fail and Remove; Create... and the member pickers are
dialogues with the erase warning and a confirm step.  The state is read
again about every two seconds, so a rebuild's percentage moves.  Non-
administrators see everything and change nothing (the foot says so; the
module refuses them anyway).  Mock-ups: Backups/raid-mockups.

8. Not done / limits
--------------------

Reshape (growing or changing level), RAID 4 and 6, linear and multipath,
far and offset RAID 10, write-behind, journal and PPL, bad block lists,
members of other than 512-byte sectors, v0.90 and 1.0/1.1 placement of
the superblock, and md's partial re-add of a stale member from the
bitmap (a stale member is rebuilt whole).


9. Status (09/12/2026, branch traid)
-----------------------------------

Done: levels 0, 1, 5 and 10; the md v1.2 superblock and bitmap; assembly by
UUID at boot and on hot plug; degraded running; spare take-over; rebuild,
resync (bitmap-driven), scrub; failure on error and on removal; notices;
SWIs, * commands, /proc/mdstat; Configure's RAID page.

Tested: host (test/raidtest: 22 thousand checks under the address and
undefined behaviour checkers: every level whole, degraded for each member,
rebuilt onto a spare and a replacement, stopped and assembled again, power
cut at each point of a write for RAID 1, 5 and 10 with and without bitmap,
write errors, stale members, arrays laid out by hand); interchange with
Linux (test/interop, needs mdadm and loop devices): arrays made by mdadm
read by the engine and arrays made by the engine examined and assembled
by mdadm, for RAID 0, 1, 5 (two shapes, with and without bitmap) and 10,
and the mdadm-made ones read degraded; in QEMU (Doc.Testing.QEMU; USB
mass storage discs): RAID 1 and RAID 5 made, formatted ADFS and filled
through Configure's page by real clicks, a disc pulled mid-copy (the
copy carried on, a spare took over, the rebuild ran under the copy,
checksums of every file matched), a replacement added, a check
started and stopped, a clean *Reboot (array reassembled clean, files
matched), a power cut mid-copy (array assembled, resynced from its bitmap
in seconds; the ADFS volume on it was left half-written by the cut, as
a bare disc's would be: ADFS has no journal), both themes.

Not done, or not proved: see section 8, and: the Configure page's view-only
mode for non-administrators is drawn and the module refuses them, but no
non-administrator account was available to click as; the Discs section lists
every disc but does not yet read a free disc's contents to say whether it
holds a filing system; assembly waits 20 seconds for late members before
starting degraded (fixed, not a setting); RAID_Add of a disc that is the same
size as the array's members only (a larger disc is cut to the array's size);
a disc larger than the members is used up to the array's size; no *RAIDGrow; /proc/mdstat has no write side; the Pinebook Pro was not
touched (the module is in its image's list, untested there).
