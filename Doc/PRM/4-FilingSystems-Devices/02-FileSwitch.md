# FileSwitch

**Changed from RISC OS 5.30.** The published interface is 5.30's. The
implementation sits on the kernel VFS, and there are additions.

## Introduction

FileSwitch is a module (SMP-safe, `module-is-smp-safe`). It gives RISC
OS software its files. It keeps no files of its own: every object
belongs to the kernel (see [The VFS core](01-VFS.md)), and every disc
belongs to a format driver.

The kernel does not implement OS_File, OS_Args, OS_BGet, OS_BPut,
OS_GBPB, OS_Find or OS_FSControl. It passes each one to its 5.30
vector:

| SWI | Vector |
|---|---|
| OS_File | FileV |
| OS_Args | ArgsV |
| OS_BGet | BGetV |
| OS_BPut | BPutV |
| OS_GBPB | GBPBV |
| OS_Find | FindV |
| OS_FSControl | FSCV |

FileSwitch claims these vectors (`Sources/Kernel/SWIs`, `swi &08` to
`&0D` and `&29`). If nothing claims a vector, the SWI gives "SWI not
known". FileSwitch's calls run on any CPU, without the RISC OS lock.

Source: `Sources/FileSys/FileSwitch/` (`c/module` vectors, `c/osfile`,
`c/osfind`, `c/osargs`, `c/osbytes`, `c/osgbpb`, `c/fscontrol`,
`c/fspath` names, `c/fsmodule` filing system modules and images,
`c/run`, `c/natives`, `c/fscat`, `c/commands`, `s/vectors`).
The `ReadMe` there describes an earlier milestone (27/09/2026). The
code has moved on since; this chapter follows the code.

## Overview

These behave exactly as in 5.30 (see the RISC OS 5.30 PRM, "FileSwitch"):

- The SWI registers and reason codes.
- Path variables (`X$Path`) and `File$Path`/`Run$Path`.
- Special fields (`fs#special:`), `:disc`, `$`, `@`, `&`, `%`, `\`,
  `^` and wildcards.
- File handles 1 to 255.
- `File$Type_ttt` names.
- `UpCall_ModifyingFile`.
- The `*Cat`, `*Ex`, `*Info` and `*FileInfo` layouts.

The kernel's VFS answers for every filing system: FileSwitch turns a
RISC OS name into a VFS node and calls `OS_VFS`.

### What is different

| Area | RiscOS-64 | 5.30 |
|---|---|---|
| Native filing systems | Kernel VFS format drivers (ADFS, FatFS, NTFS, RAMFS, ...). There is no FileCore. | FileCore plus filing system modules |
| Filing system modules (OS_FSControl 12) | **Supported.** Each module's entries are bridged to the VFS as a driver of its own (`c/fsmodule`). 26/32-bit modules work through translator thunks (`Sources/Programmer/Translator/c/fsthunk`). | native |
| Image filing systems (OS_FSControl 35/36) | **Supported.** Opening an image mounts its contents as a hidden `VFS_MOUNT_IMAGE` mount, reached only through the file. | native |
| Secondary filing systems (OS_FSControl 17, 30) | Refused with "registers with the VFS" | supported |
| Defect lists, used-space map, StampImage (41, 42, 46, 51, 56, 57) | Passed to the filing system as 5.30 does: to an image filing system always, to a filing system module only if it declares the multi-FS extensions (`fsinfo` bit 23). Native VFS drivers have no such entry and give "Filing system does not support this operation" (&40E). See below. | FileCore |
| ObjectAtOffset (52) | "Filing system does not support this operation" (&40E) | FileCore |
| CreateHandle, SetContexts (29, 34) | Bad reason, as 5.30's own table says | Bad reason |
| *Run of ELF files | `File$Type_E1F` is "ELF"; ELF programs run natively through `OS_Process` | n/a |
| *Run of 26/32-bit code | Given to the translator (`Alias$@RunType_FF8`, `_FFC` set by it; `*Translate` for load/exec addresses). Refused if the translator is absent. | native |
| Known !Boot programs | `c/natives`: a file of 64 KB or less whose SHA-256 is listed in `<Boot$Dir>.RO800Hook.Natives` is replaced by the native program named there. The substitution is logged on serial. | n/a |
| Creation time | OS_FSControl 64 (**New**) | n/a |
| Temporary filing system | One per thread (OS_FSControl 11, 19) | global |
| `*Rename` onto an existing name | Refused, as RISC OS does. POSIX rename (OS_Path 10) replaces. | same |

### Defect lists, used-space map and image stamping (41, 42, 46, 51, 56, 57)

As in 5.30 (`s.FSControl`, `DefectListEntry` and the entries that share
it), FileSwitch resolves R1 to the disc or image it names and calls the
filing system's func entry (`fsfunc` 25, 26, 29, 32, 36, 37). A filing
system module gets the call only if its information word has the
multi-FS extensions bit; an image filing system always gets it. Every
other disc, which includes every native VFS driver, gives "Filing system
does not support this operation" (&40E). The buffers of 41, 46 and 56
pass through one of FileSwitch's own, so a 26/32-bit module is given an
address it can reach; 46's buffer is zeroed first, as 5.30 zeroes it. 56
returns the number of defects in R1.

Until 05/12/2026 these reasons fell through to NameDisc (`c/fscontrol`);
that is fixed.

### Filing system modules (OS_FSControl 12)

These are 5.30's `AddFS` modules with entry points. Each record (5.30's
fscb) is registered as a VFS driver, and one bridge table serves all of
them (`c/fsmodule`):

- The VFS works by object number (ino). A filing system module works
  by name. The bridge keeps a per-disc table of inos, each holding its
  parent and leaf, and rebuilds the name for each call: `"$.a.b"` or
  `":disc.$.a.b"`.
- Entries are called as AArch64 code: X0-X7 hold R0-R7, X12 holds the
  value given in R3 of `OS_FSControl 12`, and V set means X0 is an
  error. This is the "Handlers registered with the kernel" convention
  in `Doc/Interface/ABI`.
- A 26/32-bit module's entries are translator thunks, so FileSwitch
  treats both kinds the same way.
- The open entry receives FileSwitch's handle in R3, as in 5.30
  (`VFS_OPEN_HANDLE_SHIFT`).

PrintSpool's `PrintJob:` filing system is a native module of this
kind. See [Other filing systems](07-Other-Filing-Systems.md).

### Image filing systems

When FileSwitch's path walk reaches a file whose type has a registered
image filing system:

1. The file is opened for update as an ordinary handle.
2. The image filing system is sent `NewImage` (21), with R1 = the
   handle and R2 = the buffer size.
3. What it returns in R1 is passed in R6 to every later entry for that
   image.

The contents are mounted `VFS_MOUNT_IMAGE` and stay open until the
image filing system is removed or the image closes. Closing issues
`ImageClosing`, then `Service_CloseFile`. ArchiveFS is the in-tree
user.

## SWI calls

All the file SWIs keep their **5.30** numbers and registers. The
only change for native callers is that registers are 64 bits wide:
addresses and handles are passed in full.

### OS_FSControl 64: Read creation time (New)

Reads when an object was made.

| | Register | Meaning |
|---|---|---|
| On entry | X0 | 64 |
| | X1 | pointer to the object name (wildcards allowed in the first match) |
| On exit | X0 | bit 0 set if the disc records creation times |
| | X2 | five-byte RISC OS time (centiseconds since 1900): low four bytes |
| | X3 | the fifth byte |
| | X4 | nanoseconds since 1 January 1970 |

- If bit 0 of X0 is clear, X2-X4 are all 0. The time is never derived
  from another timestamp.
- The formats that record creation time are ADFS G, FAT, NTFS, RAMFS
  and SMB shares.
- Error: "File not found" if the object does not exist.
- SMP-safe; any thread.
- The number is RiscOS-64's own. 5.30 stops at 58, and 59-62 are RISC
  OS Select's. 64 leaves room.

Source: `Sources/FileSys/FileSwitch/c/fscontrol` (`case 64`);
register entry: `Doc/Plans/Allocations` section 5.

## Service calls

| Service | Number | Status | Notes |
|---|---|---|---|
| Service_CloseFile | &68 | **5.30** | Images closed |
| Service_ResourceFSStarting | &60 | **5.30** | Registers its Messages |
| Service_ProcessEnded | &81C42 | **New** | A task's open files are closed when it ends |

## * Commands

**5.30**, from FileSwitch:

- `*Back`, `*Count`, `*CDir`, `*Copy`, `*Wipe`
- `*EnumDir`, `*FileInfo`, `*Info`, `*Cat`, `*Ex`
- `*Configure FileSystem`, `*Configure Truncate`
- `*Free`, `*NameDisc`/`*NameDisk`
- `*NoDir`, `*NoLib`, `*NoURD`
- `*Rename`, `*Run`, `*SetType`, `*Shut`, `*ShutDown`, `*Up`

**5.30**, but moved here from the 32-bit kernel (the kernel no longer
has files):

- `*Create`, `*Delete`, `*Dump`, `*Load`, `*Remove`, `*Save`, `*Type`

Notes on changed behaviour:

- `*NameDisc` works through `OS_VFS 53` (administrator only).
- `*ShutDown` also flushes the block layer's cache.

Source: `Sources/FileSys/FileSwitch/cmhg/FileSwitchHdr`, `c/commands`.

## Programmer notes

- RISC OS names and POSIX names reach the **same** objects. A file
  written through OS_File can be read through OS_Path/OS_Descriptor.
  See [POSIX files](03-POSIX-Files.md) for how attributes map between
  the two.
- A RISC OS program cannot see symbolic links. FileSwitch always sees
  what a link leads to. FIFOs and socket nodes appear as empty files
  that cannot be opened (&4AD).
- To find whether an object's creation time is known, call
  OS_FSControl 64 and test bit 0 of R0.

## Related

[The VFS core](01-VFS.md), [POSIX files](03-POSIX-Files.md),
[Other filing systems](07-Other-Filing-Systems.md). For every unchanged
reason, see the RISC OS 5.30 PRM, "FileSwitch".
