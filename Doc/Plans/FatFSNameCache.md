# FatFS and the kernel's name cache

22/12/2026, twimplock4. Evidence kept so the next attempt starts from it.
The fix is not done.

## What was tried

FatFS keeps to the contract VFS_DRIVER_NAME_CACHE asks for (h.namecache):
its directories change only through it, a rename in place and a type set
keep an entry's ino, and a move to another directory is followed by
vfs_rename, which forgets a moved ino. So the flag was added to
fatfs_driver in c.module, to let the kernel's name cache answer repeated
look-ups, there or not, as it does for ADFS, RAMFS, CDFS, ShareFS and
WebDAV.

## What it did

QEMU instance 68 (Tools/qemu/rq), ROMs built from the same tree with and
without the flag, the same FAT32 disc, the host loaded (load average 18
to 20), the same script (rd putdir, *Count, *Copy, *Wipe):

| Step                               | twimplock3 | flag on | flag off |
|------------------------------------|-----------:|--------:|---------:|
| 500 files in by rd putdir          | 135 s      | 104 s   | 80 s     |
| *Count of the 500                  | 9.5 s      | 31.1 s  | 4.0 s    |
| *Copy of 10 by wildcard            | 1.4 s      | 19.7 s  | 0.8 s    |
| *Count again                       | 3.2 s      | 33.8 s  | 2.2 s    |
| 500 more into another directory    | 36.3 s     | 91.4 s  | 15.2 s   |
| *Wipe of the 500                   | 6.3 s      | 14.3 s  | 6.2 s    |

*CPUs "Names:" after the flag-on run: 29764 looked up, 22896 found and
2763 known not there in the cache, 4105 added, 1553 directory changes.
So the cache was answering; the time went somewhere else.

## Where to look

The flag switches on more than the name cache:

- h.pagekeep: a node is kept past its last close, with its pages.
- c.vfsfile, read_cached: reads go through the page cache (FatFS has a
  driver open, so read_cached should refuse it; check).
- h.prefetch: start-up prefetch may use the disc.

*Count reads no file data, yet it was three times slower, and a second
*Count was slower still. That points at something per node, kept or
looked up at every object (the kept list growing, or a check at each
open), more than at reads. Measure first: time *Count with each of the
three switched on alone, on the Pi 5 as well as QEMU.

Until then FatFS stays off the flag (c.module says why), and its own
directory index (h.dindex) answers names that are not there.
