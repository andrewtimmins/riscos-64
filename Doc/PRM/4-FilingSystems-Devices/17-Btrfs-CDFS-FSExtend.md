# Btrfs, CDFS and filing system extensions

## Introduction

Three modules added in December 2026:

| Module | What it does | Status |
|---|---|---|
| Btrfs (`Sources/FileSys/Btrfs`) | Btrfs volumes, read and written, as a format driver on the VFS core | **New** |
| CDFS (`Sources/FileSys/CDFS`) | Optical discs and their images, read only. Keeps 5.30's filing system name and number (37) and the 5.30 commands that still mean something | **Changed** (a new implementation) |
| FSExtend (`Sources/FileSys/FSExtend`) | The filing system extension interface: what a disc, folder or file can do and what is known about it, actions on it, formats, Filer columns and badges, change events | **New** |

## Btrfs

Design: `Doc/Plans/Btrfs`. Filing system number 165 (`h/btrfs`, `BTRFS_NUMBER`).

- **Finding discs.** At start the module looks at every block device and mounts each
  partition (GPT, MBR, a whole device or a `*Loop` image) that is Btrfs; later discs are
  mounted and dismounted as the block layer announces them. A disc is named by its label,
  or the device it is on if it has none.
- **Writing.** A volume is mounted to be written unless `*Configure BtrfsReadOnly On`
  says otherwise, or it has something this cannot keep consistent (a log to replay, a
  missing device, quotas, an unknown feature): then it is mounted read only and the log
  says why. One that cannot be read is not mounted, and the log says why.
- **Tools.** Format and check are OS_VFS 55 and 54, so the Discs page uses them as it
  does every format's; the rest are commands below, and FSExtend actions.
- **Tests.** The host test runs the same files against volumes Linux made and filled
  (`test`).

| Command | Syntax | Effect |
|---|---|---|
| `*Btrfs` | `*Btrfs` | Selects Btrfs as the current filing system |
| `*BtrfsMount` | `*BtrfsMount` | Looks for Btrfs volumes and mounts any found |
| `*BtrfsFormat` | `*BtrfsFormat <device> [<disc name>] [-Data single\|DUP] [-Metadata single\|DUP] [-Checksum crc32c\|xxhash\|sha256\|blake2] [-Compress none\|zlib\|lzo\|zstd] [-NodeSize 4K\|16K\|32K\|64K] [-Boot]` | Makes a new volume; everything on the device is lost. Data single, metadata DUP, CRC-32C, no compression and 16K nodes unless told |
| `*BtrfsCheck` | `*BtrfsCheck [<disc>] [-Repair]` | Checks a disc; `-Repair` (an administrator's) mends what can be mended safely |
| `*BtrfsScrub` | `*BtrfsScrub [<disc>]` | Reads every copy of everything and checks it against its checksum, mending a bad copy from a good one |
| `*BtrfsInfo` | `*BtrfsInfo [<disc>]` | Profiles, checksum, compression, usage and subvolumes |
| `*BtrfsSubvolume` | `*BtrfsSubvolume Create <path> \| Snapshot <subvolume> <path> [-ReadOnly] \| Delete <path> \| ReadOnly <subvolume> On\|Off \| List [<disc>]` | Makes, snapshots, deletes and lists subvolumes, and makes them read only or writable |
| `*BtrfsCompression` | `*BtrfsCompression <directory> [none\|zlib\|lzo\|zstd\|Default]` | Shows or sets how new files in a directory and below are compressed |
| `*Configure BtrfsReadOnly` | `*Configure BtrfsReadOnly On\|Off` | On mounts Btrfs volumes read only; Off (the default) lets them be written |

## CDFS

Written from the published standards, from no one's code: ECMA-119 (ISO 9660) and
Joliet, Rock Ridge 1.12 (SUSP), El Torito 1.0, ECMA-167 with OSTA UDF 2.60, and Acorn's
"ARCHIMEDES" field. Full description: `Doc/Interface/Discs`, "Optical discs".

- **Which format.** From the last session's block 16: UDF where its recognition sequence
  and anchor are there, ISO 9660 otherwise; a bridge disc is read as UDF.
- **ISO 9660** levels 1 to 3. Names are Rock Ridge's where present, else Joliet's, else
  ISO 9660's own with `;1` taken off. Rock Ridge also gives mode, owner, links, times
  and symbolic links. zisofs files are listed and refuse to be read.
- **UDF** 1.02 to 2.60: physical, sparable, virtual (VAT) and metadata partitions.
- **As RISC OS sees it.** Every file is readable and locked. The file type comes from
  Acorn's field, else `,xxx` on the name, else a known extension, else &FFD.
- **Drives.** A USB optical drive is a block device of 2048-byte sectors; the USB driver
  polls it for a changed disc and tells the block layer (OS_VFS 67 MediaChanged). An
  `.iso` image is a disc through `*Loop`.
- **The Filer** shows an optical disc with 5.30 CDFSFiler's `cddisc` icon.

| Command | Syntax | Effect | Status |
|---|---|---|---|
| `*CDFS` | `*CDFS` | Selects CDFS as the current filing system | 5.30 |
| `*Eject` | `*Eject [<drive>]` | Dismounts the disc and opens the drawer; an image is dismounted. `<drive>` is a number from 0, a device (`USB0`) or a disc's name; none means the first optical drive | Changed |
| `*Lock` | `*Lock [<drive>]` | Stops the drawer opening | 5.30 |
| `*Unlock` | `*Unlock [<drive>]` | Lets the drawer open | 5.30 |
| `*CDDevices` | `*CDDevices` | The optical drives and images, what is in each, and El Torito boot images | Changed |
| `*CDFSMount` | `*CDFSMount` | Looks for optical discs and images again | New |

`*Lock` and `*Unlock` here take a drive. The Users module's `*Lock` and `*Unlock`
(volume 1, chapter 14) lock the screen. As in 5.30, a command two modules provide runs in
the first module in the module chain; use the module prefix (`*CDFS:Lock`,
`Sources/Kernel/c/cli`) to choose.

## FSExtend: the filing system extension interface

Design: `Doc/Plans/FSExtensions`, approved 12/12/2026. Register-level reference:
`Doc/Interface/FSExtensions`; numbers in KernelLib `h/fsextend`, property lists in
`h/fsx`.

- **Extensions** (formats such as Btrfs and ADFS, and any other module, for example
  ShareFS) register and answer one service call, Service_FSExtension (&81C4C).
- **Clients** (the Filer and its info window, the Configure Discs page, programs and
  `*` commands) call the SWIs. FSExtend asks each extension, merges the answers into one
  property list, turns tokens into text, filters actions by what they apply to and who
  is asking, runs actions as jobs on its own three workers, and passes events to
  subscribers (Service_FSExtensionEvent &81C4D for modules; a poll word for Wimp
  tasks). It knows no format's name.
- **Property lists.** Every block given or taken is a list of typed values (bool, int,
  uint, bytes, ratio, time, text, token, list, key, blob). Every call that fills a buffer
  can be made with no buffer and says how many bytes it needs.

| SWI | Number | For | What it does |
|---|---|---|---|
| FSExtend_Register | &83380 | extensions | Registers an extension (bit 0 a format, naming its filing system); R0 its handle |
| FSExtend_Deregister | &83381 | extensions | Waits for calls into it to end |
| FSExtend_Describe | &83382 | clients | What is known about an object: the kernel's facts, then the format's, then each other extension's |
| FSExtend_Actions | &83383 | clients | The actions that apply to a selection, shaded where the caller may not use them |
| FSExtend_Run | &83384 | clients | Runs an action as a job; R0 the job. Format operations other than check are an administrator's |
| FSExtend_Job | &83385 | both | A job's state, report, cancel, progress, wait, list (reasons 0 to 9) |
| FSExtend_Formats | &83386 | clients | The formats a device can be given, with their options |
| FSExtend_Columns | &83387 | clients | Extra Filer columns for a directory |
| FSExtend_ColumnValues | &83388 | clients | Their values, once per directory read |
| FSExtend_Badges | &83389 | clients | Badge sprites for objects in a directory |
| FSExtend_Subscribe | &8338A | clients | Change events for an object prefix (add, remove, read) |
| FSExtend_Changed | &8338B | extensions | Posts an event |
| FSExtend_Lookup | &8338C | clients | A key's label and help in the territory's language |
| FSExtend_Preview | &8338D | clients | Pictures an extension makes |
| FSExtend_Drop | &8338E | clients | What extensions offer for a Ctrl-drop on a folder |
| FSExtend_Validate | &8338F | clients | Options as the extension corrects them |
| FSExtend_Check | &83390 | anyone | Checks extensions answer the interface correctly |

| Command | Syntax | Effect |
|---|---|---|
| `*FSInfo` | `*FSInfo <object>` | What a disc, directory or file can do and what is known about it |
| `*FSActions` | `*FSActions [-drop <folder>] <object>` | The actions offered on an object, or for it dropped on a folder |
| `*FSFormats` | `*FSFormats` | The formats a disc can be given, with their options |
| `*FSRun` | `*FSRun <extension> <action> <object> [<option>=<value> ...]` | Runs an action and waits, printing its progress and report |
| `*FSExtensions` | `*FSExtensions` | The extensions registered and the jobs running |
| `*FSExtendCheck` | `*FSExtendCheck [<extension>]` | Checks an extension (or every one) against the interface |

## Related

[The VFS core](01-VFS.md), [Other filing systems](07-Other-Filing-Systems.md),
[Writing a filing system](09-Writing-a-Filing-System.md), [USB](12-USB.md).
