# Other filing systems

ResourceFS, PipeFS, ProcFS, ArchiveFS, MTPFS and PrintJob:. Each one
is a module that is either a VFS format driver or a FileSwitch filing
system module. All are SMP-safe.

| Filing system | Number | Kind | Status |
|---|---|---|---|
| Resources (ResourceFS) | 46 | VFS driver, read only, no disc name | **5.30** interface |
| Pipe (PipeFS) | 47 | VFS driver, streams | **5.30** interface |
| proc (ProcFS) | n/a | VFS driver, POSIX only | **New** |
| ArchiveFS | image filing system | OS_FSControl 35 | **New** (replaces SparkFS-style image FSs) |
| MTP (MTPFS) | 161 | VFS driver | **New** |
| PrintJob (PrintSpool) | 14 | FileSwitch filing system module (OS_FSControl 12) | **New** |

## ResourceFS (5.30 interface)

- Files that modules give from their own memory. The disc is
  read-only, with no disc name: `Resources:$.Resources...`.
- `ResourceFS_RegisterFiles` (&41B40) and `ResourceFS_DeregisterFiles`
  (&41B41) take R0 = a block of files, in 5.30's format.
- `Service_ResourceFSStarting` passes R2 = a routine. It is called as
  a C function with X0 = the block and X3 = the value from R3, and
  returns an error pointer or 0.
- These behave as in 5.30:
  - `Service_ResourceFSStarted`, issued from a callback, once per
    batch;
  - `Service_ResourceFSDying`, `Service_FSRedeclare` and
    `Service_TerritoryStarted`;
  - `UpCall_ModifyingFile`;
  - `*ResourceFS`.
- When registered files are about to change, ResourceFS calls
  `OS_VFS 46` (Changed), so a program running from them keeps its copy.
- Every module registers its own resources. There is no central
  Messages module.

Source: `Sources/FileSys/ResourceFS/c/module`, `c/driver`.

## PipeFS (5.30 interface)

- `Pipe:$`, filing system 47. Ported from 5.30's `s.PipeFS`.
- A pipe is a file whose bytes are read once. Its length as FileSwitch
  sees it is the total ever written.
- A pipe goes when both ends have closed it after it has been written
  and read and is empty.
- **Waiting (Changed mechanism, same behaviour).** A reader that finds
  the pipe empty, or a writer that finds it full, issues
  `UpCall_Sleep` (6) on a word, as 5.30 does.
  - If unclaimed, the reader gets "Pipe filing system requires
    TaskWindow support". The writer instead grows the buffer.
  - The other side wakes the word with `OS_Futex` &101, so a claimant
    can sleep on it with `OS_Futex` &100 instead of polling.
- Mounted `VFS_MOUNT_OWN_OPENS` (PipeFS's own open rules) and
  `VFS_DRIVER_STREAMS`.

Source: `Sources/FileSys/PipeFS/c/driver`, `c/module`.

## ProcFS (New)

Linux's `/proc`, POSIX only (`VFS_DRIVER_POSIX_ONLY`,
`VFS_MOUNT_POSIX_ONLY`). It is never shown to RISC OS programs or the
Filer. Nothing is stored. Each open builds the file's text as a
consistent snapshot, and sizes are 0, as on Linux. `self`,
`thread-self`, `cwd`, `exe`, `root` and `fd/<n>` are made fresh at each
`read_link`, from the calling thread. A ticker samples the load
averages every 5 s.

Entries (`Sources/FileSys/ProcFS/c/driver`, tables from line 62):

| Location | Entries |
|---|---|
| `/proc` | `self`, `thread-self`, `meminfo`, `cpuinfo`, `loadavg`, `uptime`, `stat`, `version`, `mounts`, `filesystems`, `partitions`, `vmstat`, `diskstats`, `sys/`, `tty/`, `net/` |
| `/proc/net` | `tcp`, `tcp6`, `udp`, `udp6`, `raw`, `unix`, `dev`, `route`, `arp`, `snmp`, `netstat`, `sockstat` (`c/net`) |
| `/proc/sys/kernel` | `osrelease`, `ostype`, `hostname`, `pid_max`, `version`, `random/` (`boot_id`, `uuid`) |
| `/proc/<pid>` | `stat`, `statm`, `status`, `cmdline`, `comm`, `environ`, `cwd`, `exe`, `root`, `fd/`, `fdinfo/`, `maps`, `mounts`, `task/`, `limits`, `io` |
| `/proc/<pid>/task/<tid>` | `stat`, `status`, `comm` |

## ArchiveFS (New)

An image filing system (OS_FSControl 35/36; see
[FileSwitch](02-FileSwitch.md)). It opens archives as folders in the
Filer.

| Name | Type | Read | Write | Engine |
|---|---|---|---|---|
| Zip | &A91 | stored, deflate, bzip2, LZMA, zstd, xz | yes: changed entries deflated, others copied as they were; RISC OS extra field 0x4341 "ARC0" | own (`c/fmtzip`) |
| Archive (Spark, ArcFS) | &DDC | yes | **no** | own (`c/fmtspark`, `c/fmtarcfs`, `c/lzw`) |
| Tar | &C46 | yes, including compressed tars | yes (pax/ustar) | libarchive (`c/fmtlib`) |
| GZip | &F89 | yes | via tar family | libarchive |
| BZip2 | &16E | yes | via tar family | libarchive |
| 7z | &F72 | yes | yes | libarchive |
| RAR | &F73 | yes (RAR and RAR 5) | no | libarchive |
| ISO | &DF6 | ISO 9660 with Joliet and Rock Ridge | no | libarchive |

- libarchive also reads cpio, ar (and so `.deb`), CAB and LHA.
- A changed archive is rebuilt in memory and written back by a worker
  ("ArchiveFS write-back"), through FileSwitch's handle.
- No file types were invented. All come from the 32-bit tree's
  `hdr.FileTypes` and MimeMap.

**Commands** (**New**):

- `*ArchiveFormats [<name> ...|None]` sets which archive types the
  Filer opens as folders. With no argument it lists them.
- `*ArchiveInfo` lists the archives currently open.

Source: `Sources/FileSys/ArchiveFS/`.

## MTPFS (New)

Phones and cameras attached by USB (MTP, PTP-based), shown as
`MTP::<name>`, filing system 161:

- Folders are listed on demand with `GetObjectHandles`.
  `GetObjectInfo` is asked only for handles not seen before, because a
  phone's camera folder can hold thousands of files.
- Reads use `GetPartialObject`, or `GetPartialObject64` past 4 GB, or
  a whole `GetObject` on phones that have neither.
- MTP sends files whole. Writes are spooled and sent when the writer
  reaches a commit point: `set_attr`, the last close, or `forget`.
  Rewriting a file sends the new object, then deletes the old one.
- The phone handles one transaction at a time.

`*MTPInfo` lists the devices, their mounted discs and the traffic
(**New**). An Android phone offers its files only when "File transfer"
is chosen on it, and only once it is unlocked.

Source: `Sources/FileSys/MTPFS/c/mtpfs`, `c/module`, `c/usbglue`.
It registers as a USB class driver through `Service_USB` (&D2)
reason &80 (see [USB](12-USB.md)).

## PrintJob: (New)

PrintSpool's filing system, number 14. That is 5.30's
`fsnumber_printer`, and PrintJob: is the old printer filing system's
successor.

- `Printer$Path` is `PrintJob:`, so whatever a program writes to
  `printer:` arrives here.
- A file opened for output is a new print job, held in memory.
  Closing it hands the document to the print queue.
- `PrintJob:Name` names a printer. With no name, the job goes to the
  person's current printer.
- It is a FileSwitch filing system module. Its entries are called with
  X0-X7 holding R0-R7, and X12 holding R3 of the declaration.

Source: `Sources/Printing/PrintSpool/c/fs`. The PrintSpool SWIs
(&82740) are documented with printing, elsewhere.

## Related

[Remote filing systems](08-Remote-Filing-Systems.md),
[The VFS core](01-VFS.md). The search index (FileIndex, &82700) is a
desktop service and is documented with the desktop.
