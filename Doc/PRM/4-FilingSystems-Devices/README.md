# Volume 4: Filing systems and devices

This volume covers how files are stored and reached, and how hardware
is driven. It covers:

- the kernel's VFS core and block layer, and FileSwitch on the file
  vectors;
- POSIX files on the same VFS;
- every filing system in the tree;
- the HAL interface, the SMP-safe driver modules, USB, sound, video,
  camera, GPIO, power, Wi-Fi and Bluetooth.

Everything here was read from the source of branch `prm-system`
(based on comb34, 05/12/2026); chapters 1, 11, 15 and 17 were brought up to the tree of
15/12/2026. Paths are relative to the root of the
tree. Where a plan or ReadMe disagrees with the code, the code wins and
the difference is noted. RiscOS-64 is not associated with RISC OS Open
Ltd. "RISC OS 5.30" means the 32-bit release used as the reference.

Each entry is marked **5.30** (unchanged: see the RISC OS 5.30 PRM),
**Changed** (5.30 interface, differences described) or **New** (full
entry).

## Chapters

| # | Chapter | What it covers |
|---|---------|----------------|
| 0 | [How storage fits together](00-Storage-Architecture.md) | The map: layers, kernel against modules, the life of one request, mount discovery, naming, concurrency, where to plug in, differences from FileCore |
| 1 | [The VFS core and the block layer](01-VFS.md) | OS_VFS (&80) all reasons 0-89, format drivers (`vfs_driver_t`), block drivers, mount flags, partitions, locks, errors |
| 2 | [FileSwitch](02-FileSwitch.md) | FileSwitch on the file vectors, what changed from 5.30, filing-system modules and image filing systems on the VFS, OS_FSControl 64 (creation time) |
| 3 | [POSIX files](03-POSIX-Files.md) | OS_Path (&88) and OS_Descriptor (&87), the `/FSNAME/Disc` name space, modes and RISC OS access, statx creation time, hard and symbolic links, extended attributes, FIFOs, locks |
| 4 | [ADFS](04-ADFS.md) | Formats L to F+ and the new G format (entry layout, CRC-32C, creation-time record), `*CheckMap -Repair -AtBoot` |
| 5 | [FatFS and NTFS](05-FatFS-NTFS.md) | FAT12/16/32 and exFAT (read and write), NTFS (read only), types by `,xxx` |
| 6 | [RAMFS and RAM discs](06-RAMFS.md) | Several RAM discs, the RAMFS SWIs (&81F40), tmpfs |
| 7 | [Other filing systems](07-Other-Filing-Systems.md) | ResourceFS, PipeFS, ProcFS (`/proc`), ArchiveFS, MTPFS, PrintJob: |
| 8 | [Remote filing systems](08-Remote-Filing-Systems.md) | CloudFS, SFTPFS, WebDAV, and the common `*_Client` SWI shape |
| 9 | [Writing a filing system](09-Writing-a-Filing-System.md) | The recipe for a format driver: module, `vfs_driver_t`, probing, mounting, going away, disc operations |
| 10 | [The HAL interface](10-HAL.md) | Kernel/HAL entry points, RiscOS-64's HAL entries 122-146 |
| 11 | [Driver modules](11-Driver-Modules.md) | Rules for SMP-safe drivers (workers, locks, DMA memory), SDCard, NVMe, AHCI, Virtio, PCI, VCHIQ, BlockDevices (RISC OS 10's interface), StartOrder |
| 12 | [USB](12-USB.md) | Controllers, class drivers, many input devices at once, Service_USB &80, USB SWIs for programs |
| 13 | [Writing a block driver](13-Writing-a-Block-Driver.md) | `block_driver_t`, rules for read and write, the cache, adding and removing, partition and slice scans |
| 14 | [ExtFS and UFS](14-ExtFS-UFS.md) | ext2/3/4 and UFS1/UFS2: what they accept, journal, read-only rules, Format, label containers |
| 15 | [Encryption and quotas](15-Encryption-and-Quotas.md) | The kernel's key store, LUKS2 discs (Crypt, &83440), encrypted homes (fscrypt v2 policies), per-account quotas |
| 16 | [RAID](16-RAID.md) | Software RAID 0, 1, 5 and 10 as block devices, md v1.2 metadata, SWIs &831C0 to &831CA |
| 17 | [Btrfs, CDFS and filing system extensions](17-Btrfs-CDFS-FSExtend.md) | Btrfs read and write, CDFS (ISO 9660, Joliet, Rock Ridge, UDF), FSExtend (&83380) |
| 20 | [Sound](20-Sound.md) | The sound architecture, drivers (BCMSound, HDMIAudio, RKSound/ES8316, USB Audio, A2DP), rates, latency, microphones, volume and !Volume, Configure pages, translated sound code, Linux audio, A/V sync |
| 21 | [Sound streams (SoundStream)](21-SoundStream.md) | SoundStream SWIs &81EC0-&81EC8 in full |
| 22 | [Video](22-Video.md) | GraphicsV drivers, multiple displays, DisplayLink, GPU drivers, VideoDecode and VideoEncode |
| 23 | [Camera](23-Camera.md) | Camera SWIs (&82600), `/dev/video0` |
| 24 | [GPIO](24-GPIO.md) | The 5.30 GPIO module on HAL_GPIO |
| 25 | [Power](25-Power.md) | CPUPerf and power modes, Portable (battery, lid, sleep) |
| 30 | [Wi-Fi](30-WiFi.md) | WiFi module SWIs (&81CC0), the general supplicant, hotspot |
| 31 | [Bluetooth](31-Bluetooth.md) | Bluetooth module SWIs (&81DC0), profiles, A2DP |
| 32 | [Keyboard layouts](32-Keyboard.md) | InternationalKeyboard: layouts as files, dead keys, *Keyboard, IntKey SWIs (&83580), the Keyboard page |

## What has full register-level entries

| Area | Entries |
|---|---|
| OS_VFS | 52 reasons (0 to 60) in full here; 61 to 89 summarised, in full in volume 1 chapter 11 |
| OS_Path | 26 reasons |
| OS_Descriptor | 32 reasons |
| OS_FSControl | 64 |
| SoundStream | 9 |
| RAMFS | 9 |
| USB | 5 new (DCI 4 listed) |
| Camera | 8 |
| VideoDecode_V4L2 | 6 reasons |
| VideoEncode | 5 |
| CPUPerf | 2 |
| WiFi | 11 (DCI 4 listed) |
| Bluetooth | 10 |
| WebDAV, SFTP and CloudFS Client | 3 SWIs, all reasons |
| RAID | 11 (&831C0 to &831CA) |

Listed with pointers but not reproduced: the 5.30 sound SWIs, GPIO,
PCI, VCHIQ, Portable, V3D, Panfrost, RGA, VideoCore, Joystick
additions, ResourceFS.

## Inconsistencies found in the source while writing this volume

Recorded here for the owners of the code; each was read in the file named.
The chapters describe the code as it is.

1. **Error numbers &449, &44B, &44C and &44D are each used twice.** The block layer
   defines BadBlockDriver &449, BadBlockRange &44B, BlockReadOnly &44C and
   TooManyBlocks &44D (`Sources/Kernel/c/block`, lines 129 to 132) and none is in
   `Sources/Kernel/SWIs`. `c/vfserror` and the SWIs file give &449 to NoLinks,
   &44B to LinkDirectory, &44C to TooManyLinks, and `Sources/Kernel/SWIs` gives
   &44D to OS_Path's IsLink and &449 again to ChangeOwner's NoOwners (three users of
   &449). Callers cannot tell them apart by number.
2. **SWI/message chunk &831C0 is allocated twice** in `Doc/Plans/Allocations`: to
   the RAID module's SWIs (09/12/2026) and to !Studio's Wimp message numbers
   (08/12/2026, "Studio"). SWI chunks and message chunks come from one registry in
   RISC OS, so one of them should move.
3. **Disc-name rules differ.** `OS_VFS 53` refuses a name with a control character
   or any of space `.:$/&@^%\#*"|` (`bad_disc_char`, `c/vfscore`; the comment above
   it omits `|`), but `OS_VFS 2` (Mount) applies no test and each driver cleans its
   label by its own shorter rule (ADFS, FatFS and NTFS five characters; ExtFS and UFS
   seven). A disc can mount under a name that NameDisc would refuse. ExtFS also
   refuses `name_disc` over 16 bytes (`x_name_disc`) while the kernel allows 31.
4. **`Sources/Lib/KernelLib/h/vfs` has two driver flags the earlier chapter 1 did
   not list**, `VFS_DRIVER_FLUSH` 256 and `VFS_DRIVER_KEEPS_REMOVED` 512 (the latter
   is commented as dated 12/12/2026, later than the 10/12/2026 tree); both are now
   in chapter 1.
5. **Stray errors with fixed storage.** `fail()` in `Sources/HWSupport/RAID/c/module`
   returns one of four static error blocks in turn and VirtioBlk returns one static
   `err_io` numbered `&81F310` (`c/module`), which is in no allocation list; the
   RAID blocks are rewritten by any thread, so an error pointer is only good until
   the next few errors.
6. **The block layer finds no partitions on devices with sectors over 512 bytes**
   (`block_scan`, `c/block`: the sector is read into 512 bytes and the scan gives up),
   although `c/parttable` and `parttable.h` handle 4096-byte sectors for the Discs
   page. Such a device is one volume to the format drivers.
7. **RAMFS's header asks for its SWI chunk and errors (&81F40) to be registered with
   RISC OS Open** (`Sources/FileSys/RAMFS/cmhg/RAMFSHdr`), but this project allocates
   its own numbers (`Doc/Plans/Allocations`).
