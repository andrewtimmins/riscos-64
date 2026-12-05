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
(based on comb34, 05/12/2026). Paths are relative to the root of the
tree. Where a plan or ReadMe disagrees with the code, the code wins and
the difference is noted. RiscOS-64 is not associated with RISC OS Open
Ltd. "RISC OS 5.30" means the 32-bit release used as the reference.

Each entry is marked **5.30** (unchanged: see the RISC OS 5.30 PRM),
**Changed** (5.30 interface, differences described) or **New** (full
entry).

## Chapters

| # | Chapter | What it covers |
|---|---------|----------------|
| 1 | [The VFS core and the block layer](01-VFS.md) | OS_VFS (&80) all reasons 0-60, format drivers (`vfs_driver_t`), block drivers, mount flags, partitions, locks, errors |
| 2 | [FileSwitch](02-FileSwitch.md) | FileSwitch on the file vectors, what changed from 5.30, filing-system modules and image filing systems on the VFS, OS_FSControl 64 (creation time) |
| 3 | [POSIX files](03-POSIX-Files.md) | OS_Path (&88) and OS_Descriptor (&87), the `/FSNAME/Disc` name space, modes and RISC OS access, statx creation time, hard and symbolic links, extended attributes, FIFOs, locks |
| 4 | [ADFS](04-ADFS.md) | Formats L to F+ and the new G format (entry layout, CRC-32C, creation-time record), `*CheckMap -Repair -AtBoot` |
| 5 | [FatFS and NTFS](05-FatFS-NTFS.md) | FAT12/16/32 and exFAT (read and write), NTFS (read only), types by `,xxx` |
| 6 | [RAMFS and RAM discs](06-RAMFS.md) | Several RAM discs, the RAMFS SWIs (&81F40), tmpfs |
| 7 | [Other filing systems](07-Other-Filing-Systems.md) | ResourceFS, PipeFS, ProcFS (`/proc`), ArchiveFS, MTPFS, PrintJob: |
| 8 | [Remote filing systems](08-Remote-Filing-Systems.md) | CloudFS, SFTPFS, WebDAV, and the common `*_Client` SWI shape |
| 10 | [The HAL interface](10-HAL.md) | Kernel/HAL entry points, RiscOS-64's HAL entries 122-146 |
| 11 | [Driver modules](11-Driver-Modules.md) | Rules for SMP-safe drivers (workers, locks, DMA memory), SDCard, NVMe, PCI, VCHIQ |
| 12 | [USB](12-USB.md) | Controllers, class drivers, many input devices at once, Service_USB &80, USB SWIs for programs |
| 20 | [Sound](20-Sound.md) | The sound architecture, drivers (BCMSound, HDMIAudio, RKSound/ES8316, USB Audio, A2DP), rates, latency, microphones, volume and !Volume, Configure pages, translated sound code, Linux audio, A/V sync |
| 21 | [Sound streams (SoundStream)](21-SoundStream.md) | SoundStream SWIs &81EC0-&81EC8 in full |
| 22 | [Video](22-Video.md) | GraphicsV drivers, multiple displays, DisplayLink, GPU drivers, VideoDecode and VideoEncode |
| 23 | [Camera](23-Camera.md) | Camera SWIs (&82600), `/dev/video0` |
| 24 | [GPIO](24-GPIO.md) | The 5.30 GPIO module on HAL_GPIO |
| 25 | [Power](25-Power.md) | CPUPerf and power modes, Portable (battery, lid, sleep) |
| 30 | [Wi-Fi](30-WiFi.md) | WiFi module SWIs (&81CC0), the general supplicant, hotspot |
| 31 | [Bluetooth](31-Bluetooth.md) | Bluetooth module SWIs (&81DC0), profiles, A2DP |

## What has full register-level entries

| Area | Entries |
|---|---|
| OS_VFS | 52 reasons |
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

Listed with pointers but not reproduced: the 5.30 sound SWIs, GPIO,
PCI, VCHIQ, Portable, V3D, Panfrost, RGA, VideoCore, Joystick
additions, ResourceFS.
