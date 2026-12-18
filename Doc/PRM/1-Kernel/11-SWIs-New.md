# 11. SWI reference: SWIs new in RiscOS-64

<!-- Generated from Sources/Kernel/SWIs by Doc/PRM/Tools/swimd.py, then checked by hand. Regenerate rather than edit the entries. -->

This chapter gives the full entry for every kernel SWI that RiscOS-64 adds to the
RISC OS set: OS_VFS (&80) to OS_CrashLog (&96). The numbers are RiscOS-64's own; the
register of numbers is `Doc/Plans/Allocations`.

## How to read an entry

Each entry is made from the kernel's SWI definitions, `Sources/Kernel/SWIs`, the
file from which `Tools/swigen` builds the kernel's SWI table and the declarations of
its handlers. A SWI that is defined but has no handler does not link, so the
definitions cannot drift far from the code; where the prose of a definition and the
handler disagree, the difference is called out in [chapter 13](13-Programmer-Notes.md#where-the-definitions-and-the-code-disagree).

- **Registers.** "R1 (X1)" is the register as a native caller sets it. A native caller
  issues `SVC #0` with the SWI number in X10 ([chapter 2](02-Native-ABI.md)). A
  32-bit or 26-bit program reaches these SWIs through the translator, which passes
  its R0 to R9 widened to 64 bits; how blocks are converted for it is volume 2's
  subject. None of the SWIs in this chapter has a separate 32-bit register layout.
- **Width.** The width of what a register holds: `uint32`, `int32`, `bits32` and
  `handle` use only the low 32 bits on entry (the upper half is undefined) and come
  back zero- or sign-extended; `int64`, `uint64`, `bits64`, `size`, `address`,
  `pointer`, `string`, `code` and `error` are 64 bits. A 64-bit "-1" must be a 64-bit
  -1.
- **Safety.** SAFE means the dispatcher calls the handler without the RISC OS lock:
  the SWI is re-entrant and may run on several CPUs at once. Anything below SAFE is
  called holding the RISC OS lock. A SWI with reasons may give each reason its own
  level, and the dispatcher looks the reason up before deciding (`Sources/Kernel/c/swi`,
  `how()`).
- **Interrupts.** What the dispatcher sets on the calling CPU before the handler runs:
  `off`, `caller` (as the caller had them) or `on`.
- **Callers.** Where a SWI refuses a kind of caller (programs only, modules only), the
  error it gives is listed.
- **Errors.** The error number, its name in the definitions, the POSIX errno that
  CLib maps it to (`swigen -e`), and the English message. Messages are looked up by
  token through the kernel's Messages file when the caller had interrupts on.
- **Flags.** On exit V is set if X0 points to an error. C, Z and N are as the entry
  says, and otherwise are the caller's own.

### OS_VFS (SWI &80)

*The VFS core, for filing system drivers and front ends such as FileSwitch.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&44E): "OS_VFS is for modules, not programs".

RiscOS-64's own; &80 to &BF are unallocated in RISC OS 5; the number is RiscOS-64's own (Doc.Plans.Allocations).  For modules only: a program's call is refused, as the handles are the kernel's own.  The RISC OS library's vfs.h describes drivers, handles and locking (Doc.Kernel. Architecture, "Storage").  Every mount, node and file handle given out is counted, and must be released; the kernel checks Read and Write's buffers as the program on whose behalf they run sees them.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &440 | BadDriver | EINVAL | Not a filing system driver this kernel knows |
| &441 | DriverExists | EEXIST | That filing system driver is already added |
| &442 | TooManyDrivers | ENOMEM | Too many filing system drivers |
| &443 | NoSuchDriver | ENOENT | Filing system driver not known |
| &444 | DiscsMounted | EBUSY | The &lt;driver&gt; driver still has discs mounted |
| &445 | DiscExists | EEXIST | &lt;fs&gt;::&lt;disc&gt; is already mounted |
| &446 | NotMounted | ENODEV | Disc not mounted |
| &447 | DiscInUse | EBUSY | &lt;fs&gt;::&lt;disc&gt; is in use |
| &448 | NoMemory | ENOMEM | Not enough memory for the filing system |
| &4D5 | DiscNotPresent | ENODEV | Disc not present |
| &44E | NotPrivileged | EPERM | OS_VFS is for modules, not programs |
| &44F | BadReason | EINVAL | Bad OS_VFS call |
| &52E | BadBlockDriver | EINVAL | Not a block driver this kernel knows, or not a block device |
| &52F | BadBlockRange | EIO | The device could not be read |
| &53C | BlockReadOnly | EROFS | That device is read only |
| &53D | TooManyBlocks | ENOMEM | Too many block devices of that kind |
| &46F | NotAdministrator | EPERM | Only an administrator can do that |
| &50D | NoDiscOp | ENOTSUP | &lt;fs&gt; cannot do that to a disc |
| &510 | Running | ETXTBSY | That file is code a running program is using: write a new file and rename it over this one |
| &50F | BootDisc | EBUSY | &lt;fs&gt;::&lt;disc&gt; is the disc the computer is running from, so it cannot be renamed now |
| &512 | BootDevice | EBUSY | &lt;device&gt; is the device the computer is running from: type its name to format it |
| &513 | BadPartitions | EINVAL | &lt;device&gt;'s partitions cannot be written: &lt;why&gt; |
| &529 | FormatNotMounted | EIO | &lt;device&gt; was formatted as &lt;fs&gt;, but the new disc could not be mounted |
| &514 | LoaderPartition | EPERM | &lt;device&gt;'s Loader partition is never moved, resized or deleted, nor written over |
| &515 | BootPartitions | EBUSY | &lt;device&gt; is the device the computer is running from: type its name to change it |
| &566 | NoDriveOp | ENOTSUP | That device's driver cannot do that |
| &577 | KeyNone | ENOKEY | There is no such key: the disc or home is not open |
| &578 | KeyFull | ENOSPC | Too many encrypted discs and homes are open |
| &579 | KeyBad | EINVAL | Bad key, or a bad request to use one |
| &57A | NotEncryptable | ENOTSUP | That disc cannot encrypt a directory |
| &57B | DiscQuota | EDQUOT | Disc quota exceeded |
| &57C | EncryptedOther | EEXIST | That directory is already encrypted, with another key |
| &57D | EncryptNotEmpty | ENOTEMPTY | Only an empty directory can be encrypted |
| &57E | EncryptedMove | EXDEV | Bad rename: an encrypted directory holds only what is encrypted with its key |
| &113 | FilingSystemReadOnly | EROFS | The filing system &lt;fs&gt;: is read only |
| &40F | FSNotSpecial | EINVAL | Filing system &lt;fs&gt;: does not support special fields |
| &410 | CoreNotReadable | EFAULT | Outside the memory the caller may read |
| &411 | CoreNotWriteable | EFAULT | Outside the memory the caller may write |
| &413 | NotOpenForReading | EBADF | Not open for reading |
| &0C1 | NotOpenForUpdate | EBADF | Not open for update |
| &0B0 | NotSameDisc | EXDEV | Bad rename: not on one disc |
| &1EA | BadDiscName | EINVAL | Bad disc name &lt;name&gt; |
| &100B4 | DirNotEmpty | ENOTEMPTY | Directory not empty (a disc's: &10000 + filing system * 256 + &B4) |
| &100C2 | Open | EBUSY | This file is already open (a disc's) |
| &100C3 | Locked | EACCES | Locked (a disc's) |
| &100C4 | Exists | EEXIST | Already exists (a disc's) |
| &100C6 | DiscFull | ENOSPC | Disc full (a disc's) |
| &100CC | BadName | EINVAL | Bad name (a disc's) |
| &100E1 | FileTooBig | EFBIG | File too big (a disc's: FileCore's &E1, FileSys.FileCore hdr.FileCoreErr) |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | AddDriver | SAFE | on | Adds a format driver. |
| &01 | RemoveDriver | SAFE | on | Removes one, once none of its discs is mounted. |
| &02 | Mount | SAFE | on | Mounts a disc of a driver's. |
| &03 | Dismount | SAFE | on | Dismounts a disc, once nothing is using it. |
| &04 | FindMount | SAFE | on | Finds a mounted disc. |
| &05 | NextMount | SAFE | on | Steps through the mounted discs. |
| &06 | ReleaseMount | SAFE | on | Releases a mount. |
| &07 | MountInfo | SAFE | on | Describes a mount. |
| &08 | Lookup | SAFE | on | Finds a name in a directory. |
| &09 | HoldNode | SAFE | on | Counts another use of a node. |
| &0A | ReleaseNode | SAFE | on | Releases a node. |
| &0B | GetAttr | SAFE | on | Reads an object's attributes. |
| &0C | SetAttr | SAFE | on | Sets an object's load, exec and access. |
| &0D | Create | SAFE | on | Makes an object; an error if the name is taken. |
| &0E | Remove | SAFE | on | Removes an object; a directory only if empty. |
| &0F | Rename | SAFE | on | Renames an object, on one disc, onto nothing else. |
| &10 | ReadDir | SAFE | on | Reads a directory's entries, one at a time. |
| &11 | Open | SAFE | on | Opens an object; the driver's open, if it has one, is told. |
| &12 | Close | SAFE | on | Closes a file. |
| &13 | Read | SAFE | on | Reads from a file at an offset. |
| &14 | Write | SAFE | on | Writes to a file at an offset, extending it as needed. |
| &15 | Extent | SAFE | on | Reads a file's size. |
| &16 | SetExtent | SAFE | on | Sets a file's size, with zeros past its old end. |
| &17 | Space | SAFE | on | Reads a disc's free space and size. |
| &18 | NodeMount | SAFE | on | Gives a node's mount, not counted: it lasts as the node does. |
| &19 | FileNode | SAFE | on | Gives a file's node, not counted: it lasts as the file does. |
| &1A | Renumber | SAFE | on | Says that an object's number has changed. |
| &20 | AddBlock | SAFE | on | Adds a block device, which the kernel then looks for partitions on. |
| &21 | RemoveBlock | SAFE | on | Removes a block device, announcing it first. |
| &22 | FindBlock | SAFE | on | Finds a block device by name. |
| &23 | NextBlock | SAFE | on | The block devices, one at a time. |
| &24 | BlockInfo | SAFE | on | Describes a block device. |
| &25 | BlockRead | SAFE | on | Reads sectors from a block device, through its sector cache. |
| &26 | BlockWrite | SAFE | on | Writes sectors to a block device, through its sector cache. |
| &27 | AddLoop | SAFE | on | Makes a block device of a file. |
| &28 | BlockScan | SAFE | on | Looks for partitions on a block device again. |
| &29 | FilingSystem | SAFE | on | The filing systems there are, one at a time. |
| &2A | MountNames | SAFE | on | The mounted discs, with their names copied out. |
| &2B | BlockFlush | SAFE | on | Writes back what the sector cache holds for a device, now. |
| &2C | DismountGone | SAFE | on | Dismounts a disc that has gone, even while it is in use. |
| &2D | Sync | SAFE | on | Puts what has been written to a file on its disc. |
| &2E | Changed | SAFE | on | Says an object changed behind the kernel's back, or is about to. |
| &2F | BlockStats | SAFE | on | A block device's I/O so far. |
| &30 | MountDevice | SAFE | on | Where a mounted disc is: the block device under it, if any. |
| &31 | DeviceNames | SAFE | on | Every block device, mounted or not, one at a time. |
| &32 | DeviceStats | SAFE | on | A block device's I/O so far, by name. |
| &33 | DeviceIdentity | SAFE | on | Describes a block device's hardware, by name. |
| &34 | DismountDisc | SAFE | on | Dismounts a disc by name, through its driver. |
| &35 | NameDisc | SAFE | on | Renames a disc, on the disc and in the kernel's list. |
| &36 | CheckDisc | SAFE | on | Checks a disc through its driver, with a report. |
| &37 | FormatDevice | SAFE | on | Makes a new disc on a block device. |
| &38 | ReadPartitions | SAFE | on | Reads a whole device's partition table, from the device. |
| &39 | WritePartitions | SAFE | on | Writes a whole device's partition table. |
| &3A | Sectors | SAFE | on | Reads or writes raw sectors of a device, by name. |
| &3B | Lock | SAFE | on | Byte-range locks for a module, shared with programs' POSIX record locks. |
| &3C | Discard | SAFE | on | Says a block device's sectors are no longer wanted (TRIM). |
| &3D | OwnWork | SAFE | on | Starts or ends work the calling module does for itself on this thread. |
| &45 | KeepStore | SAFE | on | Sets the directory a disc keeps removed objects in, and what is never kept. |
| &46 | KeepEvents | SAFE | on | Reads the records of objects kept. |
| &47 | KeepRules | SAFE | on | Sets what programs' removals are not kept. |
| &48 | KeyAdd | SAFE | on | Gives the key store an encrypted disc's or home's key (Doc.Interface.Discs, "Encryption"). |
| &49 | KeyRemove | SAFE | on | Gives one use of a key back; at the last it is wiped. |
| &4A | KeyCrypt | SAFE | on | Encrypts or decrypts data units in place with a key. |
| &4B | KeyFind | SAFE | on | Finds a key by its name. |
| &4C | KeyEvict | SAFE | on | Wipes every key that opens for an account, whatever its count. |
| &4D | KeyList | SAFE | on | Steps through the keys held, without the keys themselves. |
| &4E | QuotaGet | SAFE | on | An account's use and limits on a disc (Doc.Interface.Discs, "Quotas"). |
| &4F | QuotaSet | SAFE | on | Sets an account's limits on a disc.  Administrators only. |
| &50 | QuotaEnable | SAFE | on | Turns a disc's quotas on (every object counted afresh) or off.  Administrators only. |
| &51 | QuotaList | SAFE | on | Steps through a disc's accounts with their use and limits.  Administrators only. |
| &52 | PolicySet | SAFE | on | Encrypts an empty directory's tree from now on (Doc.Interface.Discs, "Encrypted homes"). |
| &53 | PolicyGet | SAFE | on | Says whether a directory is encrypted, and whether its home is open. |
| &54 | KeepUsage | SAFE | on | The bytes a disc's store holds, and the answer to a write that found it full. |
| &55 | XAttrGet | SAFE | on | Reads a node's extended attribute, for a module. |
| &56 | XAttrList | SAFE | on | Lists a node's extended attributes, for a module. |
| &57 | XAttrSet | SAFE | on | Gives a node an extended attribute, for a module. |
| &58 | XAttrRemove | SAFE | on | Takes a node's extended attribute away, for a module. |
| &59 | ChangeFeed | SAFE | on | FileSwitch's queue of changes it did not make (Doc.Interface.Discs, "Changes made outside FileSwitch"). |

#### OS_VFS &00: AddDriver

*Adds a format driver.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | pointer | its operations, which must stay while it is added |

#### OS_VFS &01: RemoveDriver

*Removes one, once none of its discs is mounted.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | pointer | its operations |

#### OS_VFS &02: Mount

*Mounts a disc of a driver's.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | pointer | the driver's operations |
| On entry | R2 (X2) | pointer | the disc, as the driver knows it: passed to every operation |
| On entry | R3 (X3) | string | the filing system RISC OS knows it by, "RAM" |
| On entry | R4 (X4) | uint32 | that filing system's number, for errors and OS_Args |
| On entry | R5 (X5) | string | the disc's name: a character NameDisc would refuse becomes an underline |
| On entry | R6 (X6) | uint64 | the ino of its root directory, $ |
| On entry | R7 (X7) | bits32 | VFS_MOUNT_ flags: read-only; no disc name; takes special fields; R8 is the device (8) |
| On entry | R8 (X8) | pointer | the block device the disc is on, if R7 has VFS_MOUNT_DEVICE |
| On exit | R0 (X0) | pointer | the mount, the driver's, for Dismount |

#### OS_VFS &03: Dismount

*Dismounts a disc, once nothing is using it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | pointer | the mount |

#### OS_VFS &04: FindMount

*Finds a mounted disc.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | string | the filing system |
| On entry | R2 (X2) | string | the disc, or 0 for the filing system's first |
| On exit | R0 (X0) | pointer | the mount, counted, or 0 |

#### OS_VFS &05: NextMount

*Steps through the mounted discs.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | pointer | a mount, counted, which is released, or 0 to start |
| On exit | R0 (X0) | pointer | the next, counted, or 0 |

#### OS_VFS &06: ReleaseMount

*Releases a mount.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | pointer | the mount |

#### OS_VFS &07: MountInfo

*Describes a mount.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | pointer | the mount |
| On exit | R0 (X0) | string | its filing system |
| On exit | R1 (X1) | string | its disc's name |
| On exit | R2 (X2) | uint32 | the filing system's number |
| On exit | R3 (X3) | pointer | its root's node, counted |
| On exit | R4 (X4) | bits32 | its VFS_MOUNT_ flags, with VFS_MOUNT_AT_DIRECTORY (16) if it is mounted at a directory |

#### OS_VFS &08: Lookup

*Finds a name in a directory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | pointer | the directory's node |
| On entry | R2 (X2) | string | the name: one component |
| On exit | R0 (X0) | pointer | its node, counted, or 0 |

A directory with a disc mounted at it gives that disc's root (Doc.Interface.Discs, "Mount points").  FindMount, NextMount and MountNames pass over a disc mounted at a directory; Remove and Rename of such a directory, and Rename between discs, give &B0.

#### OS_VFS &09: HoldNode

*Counts another use of a node.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | pointer | the node |

#### OS_VFS &0A: ReleaseNode

*Releases a node.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | pointer | the node |

#### OS_VFS &0B: GetAttr

*Reads an object's attributes.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | pointer | a vfs_attr_t to fill |

#### OS_VFS &0C: SetAttr

*Sets an object's load, exec and access.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | pointer | a vfs_attr_t |

#### OS_VFS &0D: Create

*Makes an object; an error if the name is taken.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | pointer | the directory's node |
| On entry | R2 (X2) | string | the name |
| On entry | R3 (X3) | pointer | a vfs_attr_t: its kind, load, exec and access |
| On exit | R0 (X0) | pointer | its node, counted |

#### OS_VFS &0E: Remove

*Removes an object; a directory only if empty.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | pointer | the directory's node |
| On entry | R2 (X2) | string | the name |
| On entry | R3 (X3) | bits32 | VFS_REMOVE_ flags: 1 not if open, 2 for good, 4 a person's (kept), 8 a directory whole, 16 R4 given |
| On entry | R4 (X4) | string | with flag 16: the object's full RISC OS name, for a kept object's record |

On a disc with a keep store (&45) the object may be kept instead: renamed into the store on the same disc, with a record posted (&46).  The call's result is the same either way: what cannot be kept is removed as it would have been.

#### OS_VFS &0F: Rename

*Renames an object, on one disc, onto nothing else.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | pointer | its directory's node |
| On entry | R2 (X2) | string | its name |
| On entry | R3 (X3) | pointer | the new directory's node |
| On entry | R4 (X4) | string | its new name |

#### OS_VFS &10: ReadDir

*Reads a directory's entries, one at a time.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | pointer | the directory's node |
| On entry | R2 (X2) | uint64 | the index: 0 for the first |
| On entry | R3 (X3) | pointer | a vfs_entry_t to fill |
| On exit | R0 (X0) | bool | 1 if an entry was read, 0 at the end |
| On exit | R2 (X2) | uint64 | the next index |

#### OS_VFS &11: Open

*Opens an object; the driver's open, if it has one, is told.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | bits32 | VFS_OPEN_ flags; bits 8 to 15 FileSwitch's handle for the file (VFS_OPEN_HANDLE_SHIFT), which the VFS passes to the driver untouched |
| On entry | R3 (X3) | string | the name's special field, or 0: for a disc that takes them |
| On exit | R0 (X0) | pointer | the file |

#### OS_VFS &12: Close

*Closes a file.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &12 |
| On entry | R1 (X1) | pointer | the file |

#### OS_VFS &13: Read

*Reads from a file at an offset.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &13 |
| On entry | R1 (X1) | pointer | the file |
| On entry | R2 (X2) | uint64 | the offset |
| On entry | R3 (X3) | pointer | the buffer |
| On entry | R4 (X4) | size | how many bytes |
| On entry | R5 (X5) | bits32 | VFS_IO_ flags: the buffer is the caller's own, not a program's |
| On exit | R4 (X4) | size | how many were read |

#### OS_VFS &14: Write

*Writes to a file at an offset, extending it as needed.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On entry | R1 (X1) | pointer | the file |
| On entry | R2 (X2) | uint64 | the offset |
| On entry | R3 (X3) | pointer | the data |
| On entry | R4 (X4) | size | how many bytes |
| On entry | R5 (X5) | bits32 | VFS_IO_ flags: the data is the caller's own, not a program's |

#### OS_VFS &15: Extent

*Reads a file's size.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |
| On entry | R1 (X1) | pointer | the file |
| On exit | R2 (X2) | size | its size |

#### OS_VFS &16: SetExtent

*Sets a file's size, with zeros past its old end.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &16 |
| On entry | R1 (X1) | pointer | the file |
| On entry | R2 (X2) | size | the size |

#### OS_VFS &17: Space

*Reads a disc's free space and size.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &17 |
| On entry | R1 (X1) | pointer | the mount |
| On exit | R2 (X2) | size | free bytes |
| On exit | R3 (X3) | size | its size |

#### OS_VFS &18: NodeMount

*Gives a node's mount, not counted: it lasts as the node does.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R1 (X1) | pointer | the node |
| On exit | R0 (X0) | pointer | its mount |

#### OS_VFS &19: FileNode

*Gives a file's node, not counted: it lasts as the file does.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &19 |
| On entry | R1 (X1) | pointer | the file |
| On exit | R0 (X0) | pointer | its node |

#### OS_VFS &1A: Renumber

*Says that an object's number has changed.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1A |
| On entry | R1 (X1) | pointer | the mount |
| On entry | R2 (X2) | uint64 | the number it had |
| On entry | R3 (X3) | uint64 | the number it has now |

For a driver whose numbers say where an object is rather than which object it is.  Moving a file on an old-map ADFS disc gives it a new disc address and so a new number, and whatever has the file open is holding the old one; this makes that node follow the object, so that it stays the same file.  Nothing happens if the kernel has no node on the old number.

#### OS_VFS &20: AddBlock

*Adds a block device, which the kernel then looks for partitions on.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &20 |
| On entry | R1 (X1) | pointer | the block_driver_t (vfs.h, h.block) |
| On exit | R0 (X0) | pointer | the device |

A block driver is a module that reads and writes numbered sectors (an SD card, a USB stick, a file).  The kernel adds a device for each partition it finds, and offers each to the format drivers.

#### OS_VFS &21: RemoveBlock

*Removes a block device, announcing it first.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &21 |
| On entry | R1 (X1) | pointer | the device |

Service_BlockDeviceRemoved goes round first, so what is mounted on it dismounts (OS_VFS 44).

#### OS_VFS &22: FindBlock

*Finds a block device by name.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &22 |
| On entry | R1 (X1) | string | its name: "SD0", "SD0/1", "USB0", "Loop0" |
| On exit | R0 (X0) | pointer | the device, or 0 if there is none |

#### OS_VFS &23: NextBlock

*The block devices, one at a time.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &23 |
| On entry | R1 (X1) | pointer | the device to start after, or 0 for the first |
| On exit | R0 (X0) | pointer | the next, or 0 at the end |

#### OS_VFS &24: BlockInfo

*Describes a block device.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &24 |
| On entry | R1 (X1) | pointer | the device |
| On entry | R2 (X2) | pointer | a block_info_t to fill in |

#### OS_VFS &25: BlockRead

*Reads sectors from a block device, through its sector cache.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &25 |
| On entry | R1 (X1) | pointer | the device |
| On entry | R2 (X2) | uint64 | the first sector |
| On entry | R3 (X3) | uint32 | how many |
| On entry | R4 (X4) | pointer | the buffer, checked as the caller sees it |

#### OS_VFS &26: BlockWrite

*Writes sectors to a block device, through its sector cache.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &26 |
| On entry | R1 (X1) | pointer | the device |
| On entry | R2 (X2) | uint64 | the first sector |
| On entry | R3 (X3) | uint32 | how many |
| On entry | R4 (X4) | pointer | the data, checked as the caller sees it |

#### OS_VFS &27: AddLoop

*Makes a block device of a file.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &27 |
| On entry | R1 (X1) | pointer | the VFS file |
| On exit | R0 (X0) | pointer | the device ("Loop0" and on) |

#### OS_VFS &28: BlockScan

*Looks for partitions on a block device again.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &28 |
| On entry | R1 (X1) | pointer | the device |

#### OS_VFS &29: FilingSystem

*The filing systems there are, one at a time.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &29 |
| On entry | R1 (X1) | uint32 | where to start: 0 for the first, or what R0 last gave |
| On exit | R0 (X0) | uint32 | where to start next, or 0 when there are no more |
| On exit | R1 (X1) | string | the filing system's name, or 0 when there are no more |
| On exit | R2 (X2) | uint32 | its filing system number |

A filing system exists as soon as a driver for it is registered, with or without a disc mounted: *ADFS on a machine with an empty drive selects ADFS and then says "disc not found" when something is asked of it, which is a better answer than "there is no such filing system".  The name is the filing system's, which is not always the driver's: the RAMFS module offers the filing system RAM.

#### OS_VFS &2A: MountNames

*The mounted discs, with their names copied out.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2A |
| On entry | R1 (X1) | uint32 | which to describe, 0 for the first |
| On entry | R2 (X2) | pointer | where the filing system's name goes |
| On entry | R3 (X3) | pointer | where the disc's name goes |
| On entry | R4 (X4) | size | the size of each buffer |
| On exit | R0 (X0) | uint32 | the one after it, or 0 at the end |
| On exit | R2 (X2) | uint32 | the filing system's number |
| On exit | R3 (X3) | bits32 | the disc's flags (VFS_MOUNT_) |

OS_VFS 7 hands back pointers into the kernel's own memory, which a module can read and a program cannot.  This copies the names instead, so that a program listing the discs, which is what a Filer is, can ask (Doc.Interface.Desktop, step 12). It is the one reason of OS_VFS a program may call, for that reason: it takes no pointer of the kernel's and gives none.

| Error | Name | errno | Message |
|---|---|---|---|
| &411 | CoreNotWriteable | EFAULT | Buffer not writeable |

#### OS_VFS &2B: BlockFlush

*Writes back what the sector cache holds for a device, now.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2B |
| On entry | R1 (X1) | pointer | the device, or 0 for every device |

Writes are otherwise written back a second after the last one; *ShutDown and OS_Reset call this (Kernel c.blockcache).

#### OS_VFS &2C: DismountGone

*Dismounts a disc that has gone, even while it is in use.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2C |
| On entry | R1 (X1) | pointer | the mount |

For a disc taken out of the machine: a format driver calls it on Service_BlockDeviceRemoved (Doc.Interface.Discs).  The disc is off the list at once, so it cannot be found and the Filer sees it go; whatever still holds a node or a file on it gets DiscNotPresent from then on, the format driver is not called for it again, and the last use frees it.

#### OS_VFS &2D: Sync

*Puts what has been written to a file on its disc.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2D |
| On entry | R1 (X1) | pointer | the file |

When it returns the data is on the disc, or the error that stopped a deferred write of it is given, once, to this caller.  FileSwitch's close and flush (OS_Find 0, OS_Args 255), which RISC OS promises put the data on the disc.

#### OS_VFS &2E: Changed

*Says an object changed behind the kernel's back, or is about to.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2E |
| On entry | R1 (X1) | pointer | the mount |
| On entry | R2 (X2) | uint64 | the object's number |

A program running from it keeps a copy read now, and the kernel's cached pages of it go, so the next read or run sees the driver's data again (ResourceFS deregistering a module's files).  Call it while the old data can still be read.

#### OS_VFS &2F: BlockStats

*A block device's I/O so far.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2F |
| On entry | R1 (X1) | pointer | the device |
| On entry | R2 (X2) | pointer | a block_stats_t to fill in |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | size | the size of the kernel's block_stats_t |

#### OS_VFS &30: MountDevice

*Where a mounted disc is: the block device under it, if any.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &30 |
| On entry | R1 (X1) | uint32 | which disc, as OS_VFS 42's R1 (the first listed at or after it) |
| On entry | R2 (X2) | pointer | a block_info_t to fill in |
| On exit | R0 (X0) | uint32 | 1 if the disc is on a block device (described in R2), else 0 |

A program may call it: it copies.  How the Configure Discs page says where each disc is.

| Error | Name | errno | Message |
|---|---|---|---|
| &411 | CoreNotWriteable | EFAULT | Buffer not writeable |

#### OS_VFS &31: DeviceNames

*Every block device, mounted or not, one at a time.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &31 |
| On entry | R1 (X1) | uint32 | which, 0 for the first |
| On entry | R2 (X2) | pointer | a block_info_t to fill in |
| On entry | R3 (X3) | pointer | a vfs_device_use_t to fill in, or 0 |
| On exit | R0 (X0) | uint32 | the one after it, or 0 at the end |

Whole devices and their partitions, in the order they were added, each followed by its partitions.  A program may call it.

| Error | Name | errno | Message |
|---|---|---|---|
| &411 | CoreNotWriteable | EFAULT | Buffer not writeable |

#### OS_VFS &32: DeviceStats

*A block device's I/O so far, by name.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &32 |
| On entry | R1 (X1) | string | the device's name ("SD0", "USB0/1") |
| On entry | R2 (X2) | pointer | a block_stats_t to fill in |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | size | the size of the kernel's block_stats_t, or 0 if there is no such device |

A program may call it.

#### OS_VFS &33: DeviceIdentity

*Describes a block device's hardware, by name.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &33 |
| On entry | R1 (X1) | string | the device's name |
| On entry | R2 (X2) | pointer | a block_identity_t to fill in |
| On exit | R0 (X0) | uint32 | 1 if its driver described it, 0 if not or there is no such device |

A partition is described as its whole device is.  A program may call it.

#### OS_VFS &34: DismountDisc

*Dismounts a disc by name, through its driver.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &34 |
| On entry | R1 (X1) | string | the filing system |
| On entry | R2 (X2) | string | the disc's name |

A program may call it: anyone for a disc on a removable device that is not an SD card (a USB disc, an image), otherwise an administrator only (Doc.Plans.DiscManager D4).

#### OS_VFS &35: NameDisc

*Renames a disc, on the disc and in the kernel's list.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &35 |
| On entry | R1 (X1) | string | the filing system |
| On entry | R2 (X2) | string | the disc's name |
| On entry | R3 (X3) | string | the new name: 1 to 31 characters, none of control characters, space . : $ / & @ ^ % \ |

An administrator only.  FileSwitch's *NameDisc and OS_FSControl 50.

#### OS_VFS &36: CheckDisc

*Checks a disc through its driver, with a report.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &36 |
| On entry | R1 (X1) | string | the filing system |
| On entry | R2 (X2) | string | the disc's name |
| On entry | R3 (X3) | bits32 | VFS_CHECK_ flags |
| On entry | R4 (X4) | pointer | a buffer for the report |
| On entry | R5 (X5) | size | its size |

A program may call it; repairing is an administrator's.

#### OS_VFS &37: FormatDevice

*Makes a new disc on a block device.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &37 |
| On entry | R1 (X1) | string | the block device's name |
| On entry | R2 (X2) | string | the filing system to format it as |
| On entry | R3 (X3) | string | the new disc's name |
| On entry | R4 (X4) | bits32 | the format's variant in the low byte; VFS_FORMAT_BOOT_OK |
| On entry | R5 (X5) | pointer | a buffer for the report |
| On entry | R6 (X6) | size | its size |

An administrator's only; refused while anything on the device is mounted, and on the device the computer runs from unless VFS_FORMAT_BOOT_OK says its name was typed.

#### OS_VFS &38: ReadPartitions

*Reads a whole device's partition table, from the device.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &38 |
| On entry | R1 (X1) | string | the whole device's name |
| On entry | R2 (X2) | pointer | a vfs_partition_table_t to fill in |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | size | the size of the kernel's vfs_partition_table_t |

Read again, not remembered, with VFS_PART_ flags saying what each partition is to this machine.  Anyone may read it.

#### OS_VFS &39: WritePartitions

*Writes a whole device's partition table.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &39 |
| On entry | R1 (X1) | string | the whole device's name |
| On entry | R2 (X2) | pointer | the vfs_partition_table_t |
| On entry | R3 (X3) | bits32 | VFS_FORMAT_BOOT_OK |

MBR, or GPT with both its copies and the protective MBR; then the device's partitions are found again and announced.  An administrator's only; refused while any disc on the device is mounted, on the boot device without VFS_FORMAT_BOOT_OK, and outright if the Loader partition's extent would change.

#### OS_VFS &3A: Sectors

*Reads or writes raw sectors of a device, by name.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3A |
| On entry | R1 (X1) | string | the device's name, whole or a partition |
| On entry | R2 (X2) | bits32 | VFS_SECTORS_WRITE, VFS_SECTORS_SYNC, VFS_SECTORS_RESCAN, VFS_FORMAT_BOOT_OK |
| On entry | R3 (X3) | uint64 | the first sector |
| On entry | R4 (X4) | uint32 | how many, at most VFS_SECTORS_MAX bytes' worth |
| On entry | R5 (X5) | pointer | the buffer |

For disc images and the benchmark.  An administrator's only; writing is refused while a disc on the device is mounted, on the Loader partition and the whole boot device always, and on the boot device's other partitions without VFS_FORMAT_BOOT_OK.

#### OS_VFS &3B: Lock

*Byte-range locks for a module, shared with programs' POSIX record locks.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3B |
| On entry | R1 (X1) | pointer | the node (0 with R2 2 or 3: every node) |
| On entry | R2 (X2) | uint32 | 0 set, 1 test, 2 release the owner's, 3 release the domain's |
| On entry | R3 (X3) | uint32 | VFS_LOCK_READ, VFS_LOCK_WRITE or VFS_LOCK_UNLOCK |
| On entry | R4 (X4) | uint64 | the first byte |
| On entry | R5 (X5) | uint64 | the last byte (all ones: to the end) |
| On entry | R6 (X6) | uint64 | the owner |
| On entry | R7 (X7) | uint64 | the domain |
| On exit | R0 (X0) | uint32 | test: 1 if another's lock is in the way (R3 to R7 then describe it), 0 if not |

Set gives &4DC ("Part of that file is locked by another task") if another's lock is in the way. A file server's for its clients (Doc.Plans.FileSharing 7).  Set never waits.  A module lets its locks on a node go before it releases the node; 3 is for the module ending.

#### OS_VFS &3C: Discard

*Says a block device's sectors are no longer wanted (TRIM).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3C |
| On entry | R1 (X1) | pointer | the device |
| On entry | R2 (X2) | uint64 | the first sector |
| On entry | R3 (X3) | uint64 | how many |

The device's cache is written back, then its driver is told; nothing happens on a device whose driver cannot.

#### OS_VFS &3D: OwnWork

*Starts or ends work the calling module does for itself on this thread.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &3D |
| On entry | R1 (X1) | uint32 | 1 start, 0 end |

While it lasts, buffers the module hands the kernel (its stack, its workspace) are checked as a module's, not as the program's whose SWI the thread is in.  FileSwitch brackets each call to a filing system module's entries with it.  Calls nest; a SWI from a program inside it is the program's again.

#### OS_VFS &45: KeepStore

*Sets the directory a disc keeps removed objects in, and what is never kept.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &45 |
| On entry | R1 (X1) | pointer | the mount |
| On entry | R2 (X2) | pointer | the store directory's node, or 0 for none |
| On entry | R3 (X3) | pointer | nodes of directories never kept from, or 0 |
| On entry | R4 (X4) | uint32 | how many, at most 16 |

The Bin module's (Doc.Interface.Discs, "Keeping removed objects"). Root's only (&46D).  The kernel makes &lt;uid&gt;.Files in the store.

#### OS_VFS &46: KeepEvents

*Reads the records of objects kept.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &46 |
| On entry | R1 (X1) | pointer | a buffer for vfs_keep_event_t records |
| On entry | R2 (X2) | uint64 | its size |
| On entry | R3 (X3) | bits32 | 1 wait for a record, 2 wake whoever waits (nothing read) |
| On exit | R0 (X0) | uint32 | how many records were copied |
| On exit | R1 (X1) | uint32 | how many were lost since the last call (the queue was full) |
| On exit | R2 (X2) | uint32 | how many are still waiting |

With 1 it waits until a record is posted or another thread calls it with 2; a stopped thread's wait ends "Interrupted". Root's only (&46D).

#### OS_VFS &47: KeepRules

*Sets what programs' removals are not kept.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &47 |
| On entry | R1 (X1) | pointer | a vfs_keep_rules_t, or 0 for the defaults |

Root's only (&46D).  A person's removal (VFS_REMOVE_KEEP) passes over the rules.

#### OS_VFS &48: KeyAdd

*Gives the key store an encrypted disc's or home's key (Doc.Interface.Discs, "Encryption").* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &48 |
| On entry | R1 (X1) | pointer | the key |
| On entry | R2 (X2) | size | its length: 32 (Adiantum, AES-128-XTS) or 64 (AES-256-XTS) |
| On entry | R3 (X3) | uint32 | its kind: 1 Adiantum, 2 AES-XTS |
| On entry | R4 (X4) | uint32 | the account it opens for, &FFFFFFFF for a disc (everyone) |
| On entry | R5 (X5) | pointer | 16 bytes naming it: a LUKS2 UUID's, an fscrypt identifier |
| On entry | R6 (X6) | string | a label for people, or 0 |
| On exit | R0 (X0) | uint64 | its handle |

The kernel keeps the key in its own memory only; the caller wipes its copy.  The same name, kind and account again is counted, not added twice, and gives the same handle.

#### OS_VFS &49: KeyRemove

*Gives one use of a key back; at the last it is wiped.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &49 |
| On entry | R1 (X1) | uint64 | the handle |

#### OS_VFS &4A: KeyCrypt

*Encrypts or decrypts data units in place with a key.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4A |
| On entry | R1 (X1) | uint64 | the handle |
| On entry | R2 (X2) | bits32 | 1 to decrypt; 2 the units' numbers count 512-byte sectors |
| On entry | R3 (X3) | uint64 | the first unit's number (dm-crypt's plain64 sector) |
| On entry | R4 (X4) | pointer | the buffer |
| On entry | R5 (X5) | size | its length, whole units |
| On entry | R6 (X6) | size | the unit: 16 to 4096 bytes, a power of two (32 or more for Adiantum) |
| On entry | R7 (X7) | pointer | 16 bytes of a file's nonce (fscrypt), or 0 |

#### OS_VFS &4B: KeyFind

*Finds a key by its name.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4B |
| On entry | R1 (X1) | pointer | the 16-byte name |
| On entry | R2 (X2) | uint32 | its kind |
| On exit | R0 (X0) | uint64 | the handle, or 0 |

#### OS_VFS &4C: KeyEvict

*Wipes every key that opens for an account, whatever its count.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4C |
| On entry | R1 (X1) | uint32 | the account (another's: administrators only) |
| On exit | R0 (X0) | uint32 | how many were wiped |

#### OS_VFS &4D: KeyList

*Steps through the keys held, without the keys themselves.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4D |
| On entry | R1 (X1) | uint32 | 0, or what the last call gave |
| On entry | R2 (X2) | pointer | a vfs_key_info_t to fill |
| On exit | R0 (X0) | uint32 | the next to give, 0 at the end (R2 not filled) |

A program may call it: nothing secret is given.

#### OS_VFS &4E: QuotaGet

*An account's use and limits on a disc (Doc.Interface.Discs, "Quotas").* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4E |
| On entry | R1 (X1) | string | the disc, "FS::Disc" |
| On entry | R2 (X2) | uint32 | the account; &FFFFFFFF the caller's own, &FFFFFFFE new accounts' limits |
| On entry | R3 (X3) | pointer | a vfs_quota_t to fill |
| On exit | R0 (X0) | bool | 1 if the disc has quotas on (R3 filled), 0 if not |

A program may ask for its own; another account's is an administrator's.

#### OS_VFS &4F: QuotaSet

*Sets an account's limits on a disc.  Administrators only.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &4F |
| On entry | R1 (X1) | string | the disc |
| On entry | R2 (X2) | uint32 | the account, or &FFFFFFFE for new accounts |
| On entry | R3 (X3) | pointer | a vfs_quota_t: its four limits are taken (0: none) |

#### OS_VFS &50: QuotaEnable

*Turns a disc's quotas on (every object counted afresh) or off.  Administrators only.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &50 |
| On entry | R1 (X1) | string | the disc |
| On entry | R2 (X2) | bool | 1 on, 0 off |

#### OS_VFS &51: QuotaList

*Steps through a disc's accounts with their use and limits.  Administrators only.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &51 |
| On entry | R1 (X1) | string | the disc |
| On entry | R2 (X2) | uint32 | 0, or what the last call gave |
| On entry | R3 (X3) | pointer | a vfs_quota_t to fill |
| On exit | R0 (X0) | uint32 | the next to give, 0 at the end |

#### OS_VFS &52: PolicySet

*Encrypts an empty directory's tree from now on (Doc.Interface.Discs, "Encrypted homes").* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &52 |
| On entry | R1 (X1) | string | the directory's full name, RISC OS's or POSIX's |
| On entry | R2 (X2) | pointer | 24 bytes: fscrypt's v2 policy (KernelLib h.fscrypt) |

The directory's owner or an administrator, with the policy's key held (KeyAdd, kind 3) and opening for the caller; &57A on a format that cannot, &57C if it is encrypted with another key, &57D if it is not empty.  The same policy again is no change.

#### OS_VFS &53: PolicyGet

*Says whether a directory is encrypted, and whether its home is open.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &53 |
| On entry | R1 (X1) | string | the directory's full name |
| On entry | R2 (X2) | pointer | 24 bytes for its policy |
| On exit | R0 (X0) | bool | 1 if it is encrypted (R2 filled), 0 if not |
| On exit | R1 (X1) | bool | 1 if its key is held, 0 if not (the home is locked) |

#### OS_VFS &54: KeepUsage

*The bytes a disc's store holds, and the answer to a write that found it full.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &54 |
| On entry | R1 (X1) | pointer | the mount |
| On entry | R2 (X2) | int64 | the bytes now kept there, or -1 to leave the kernel's count |
| On entry | R3 (X3) | bits32 | 1 this answers a need for room (VFS_KEEP_EVENT_NEED_SPACE) |
| On exit | R2 (X2) | uint64 | the disc's free bytes, kept bytes not counted |
| On exit | R3 (X3) | uint64 | its size |
| On exit | R4 (X4) | uint64 | the bytes the kernel counts as kept |

Kept bytes count as free in OS_VFS &17 Space and so in every front end's free space.  A write that finds the disc full posts a NEED_SPACE record and waits up to 5 s for the answer, then tries once more.  Root's only (&46D).

#### OS_VFS &55: XAttrGet

*Reads a node's extended attribute, for a module.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &55 |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | string | the attribute's name |
| On entry | R3 (X3) | pointer | a buffer, the module's own |
| On entry | R4 (X4) | size | its size, 0 to ask the length only |
| On exit | R0 (X0) | size | the value's whole length; what fits is copied |

Checked by the calling task as OS_Path 20 is (user., trusted., security.); FileSwitch's copy carries attributes with these (OS_FSControl 67; Doc.Interface.Discs, "Copying keeps what the destination can hold").  &495 on a disc without them.

#### OS_VFS &56: XAttrList

*Lists a node's extended attributes, for a module.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &56 |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | pointer | a buffer, or 0 |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | size | the whole list's length: names each ended by a zero |

Only the names the caller could ask for: never riscos. (the system's own, as an encrypted file's context), trusted. only to root.  What fits is copied.

#### OS_VFS &57: XAttrSet

*Gives a node an extended attribute, for a module.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &57 |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | string | the name |
| On entry | R3 (X3) | pointer | the value |
| On entry | R4 (X4) | size | its length, at most 65536 |
| On entry | R5 (X5) | bits32 | 1 only if new, 2 only if there, 0 either |

Checked as OS_Path 21 is, by the calling task.

#### OS_VFS &58: XAttrRemove

*Takes a node's extended attribute away, for a module.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &58 |
| On entry | R1 (X1) | pointer | the node |
| On entry | R2 (X2) | string | the name |

Checked as OS_Path 23 is, by the calling task.

#### OS_VFS &59: ChangeFeed

*FileSwitch's queue of changes it did not make (Doc.Interface.Discs, "Changes made outside FileSwitch").* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &59 |
| On entry | R1 (X1) | uint32 | 0 open (this thread reads), 1 read, 2 wake, 3 mark, 4 close |
| On entry | R2 (X2) | pointer | read: a buffer for vfs_change_t records; mark: +1 or -1 |
| On entry | R3 (X3) | size | read: its size |
| On entry | R4 (X4) | bits32 | read: 1 wait for a record |
| On exit | R0 (X0) | uint32 | read: how many records were copied |
| On exit | R1 (X1) | uint32 | read: how many were lost since the last read |
| On exit | R2 (X2) | uint32 | read: how many are still waiting |

POSIX programs' changes (OS_Path, OS_Descriptor), by name, and modules' OS_VFS changes, as their disc, are queued while a reader has it open, so that FileSwitch issues UpCall 3 for them.  A change made inside a file vector call, or while the thread is marked, is FileSwitch's own and is not queued.  Lost records come back as one VFS_CHANGE_DISC record per disc (mount 0: every disc).  The reader's own UpCall 3 is not heard by inotify.  For FileSwitch only.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osvfs.

### OS_Process (SWI &81)

*Programs as tasks: started, waited for, stopped and listed.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&452): "OS_Process 0 is for modules, not programs".

RiscOS-64's own, beside OS_VFS.  A task is a program in a process of its own, known by its id.  Started "as the caller" (how 0), a program run from the kernel (the * prompt) is waited for, and one run from a program takes that program's place, as on 32-bit RISC OS; how 1 waits for it (a sub-program); how 2 runs it in the background. Only a task's parent may wait for it; any task may be stopped. Tasks are in groups, and groups in sessions: the kernel and the * prompt are session 0, group 0, and the console's foreground is a group of session 0 (Doc.Interface.Programs, "Tasks").

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &450 | NotELF | ENOEXEC | '&lt;name&gt;' is not an AArch64 ELF program |
| &451 | BadELF | ENOEXEC | The program '&lt;name&gt;' cannot be loaded: &lt;why&gt; |
| &452 | NotPrivileged | EPERM | OS_Process 0 is for modules, not programs |
| &453 | BadReason | EINVAL | Bad OS_Process call |
| &454 | TaskKilled | EINTR | Stopped by *Kill |
| &455 | NoTask | ESRCH | There is no task &lt;id&gt; |
| &456 | NoChildTasks | ECHILD | There are no tasks to wait for |
| &457 | NotChildTask | ECHILD | Task &lt;id&gt; was not started by this one |
| &45E | LimitOrder | EINVAL | A soft limit cannot be above its hard limit |
| &45F | LimitHigh | EPERM | No task can have more than that |
| &468 | GroupNotHere | EPERM | Task &lt;id&gt; cannot be put in that group from here |
| &469 | NoGroup | ESRCH | There is no task group &lt;id&gt; |
| &46A | NotConsole | ENOTTY | Only a task of the console's session has its foreground |
| &46B | LeadsGroup | EPERM | A task that leads a group cannot start a session |
| &46D | NotPermitted | EPERM | Only root may do that |
| &46E | AccessDenied | EACCES | Permission denied |
| &1E4 | BuffOverflow | ERANGE | Buffer overflow |
| &1E0 | OscliLongLine | E2BIG | Too long (Start's argv over 131072 bytes or 8192 strings) |
| &184 | NoSpace | ENOMEM | Not enough memory to describe the tasks |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | RunELF | SAFE | on | Runs an ELF program as a task (FileSwitch's *Run). |
| &01 | Start | SAFE | on | Starts a command line's program as a task (through FileSwitch). |
| &02 | Wait | SAFE | on | Waits for news of a task this one started: its end, stop or continuing. |
| &03 | Kill | SAFE | on | Stops a task: SIGTERM, or SIGKILL at once. |
| &04 | Enumerate | SAFE | on | Describes the task after another, in the order of their ids. |
| &05 | Identify | SAFE | on | Says which task and thread the caller is. |
| &06 | ReadLaunch | SAFE | on | For FileSwitch: how the kernel asked for a file to be run. |
| &07 | SetGroup | SAFE | on | Puts a task in a group (setpgid). |
| &08 | ReadGroup | SAFE | on | Reads a task's group and session (getpgid, getsid). |
| &09 | NewSession | SAFE | on | Starts a session, and a group, led by the caller (setsid). |
| &0A | Foreground | SAFE | on | Reads or sets the console's foreground group (tcgetpgrp, tcsetpgrp). |
| &0B | Fork | SAFE | on | Copies the calling task (fork). |
| &0C | CopyBetween | SAFE | on | Moves bytes between two tasks' memory. |
| &0D | CarryOn | SAFE | on | Says whether the calling thread goes on after a program it starts. |
| &0E | ABI | SAFE | on | Reads a task's ABI, or sets the caller's own (Linux's personality). |
| &0F | MayWait | SAFE | on | Whether the calling thread may wait. |
| &12 | Holding | SAFE | on | Says the calling thread holds, or has let go of, a lock another task's code may want. |
| &13 | IOFor | SAFE | on | Says whose standard input and output the calling thread's console reads and writes are. |
| &11 | Limits | SAFE | on | Reads or sets one of the caller's resource limits (getrlimit, setrlimit). |
| &10 | Usage | SAFE | on | Where the CPUs' time has gone, and each task's time, threads and memory. |
| &18 | Describe | SAFE | on | Describes a task: what /proc/&lt;pid&gt; shows (Doc.Plans.UnixEnv 2.3). |
| &1A | DeleteMode | SAFE | on | Reads or sets whether what the caller removes may be kept (the Bin). |
| &14 | ReadIds | SAFE | on | Reads a task's user and group ids (getuid, getresuid, getgroups). |
| &15 | SetIds | SAFE | on | Sets the caller's user or group ids (setuid, setreuid, setresuid, and the gid calls). |
| &16 | SetGroups | SAFE | on | Sets the caller's supplementary groups (setgroups). |
| &17 | SetTaskIds | SAFE | on | Sets a task's or the console's ids and groups in one step (Doc.Plans.Users2). |

#### OS_Process &00: RunELF

*Runs an ELF program as a task (FileSwitch's *Run).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | pointer | its file's node (OS_VFS): for modules only |
| On entry | R2 (X2) | string | its command line, as OS_GetEnv will give it |
| On entry | R3 (X3) | string | its file's canonical name, as FileSwitch found it, or 0: what /proc/&lt;pid&gt;/exe names, as POSIX names it |
| On exit | R0 (X0) | int64 | its return code, if waited for |
| On exit | R1 (X1) | uint32 | its id |

How it starts, and its environment, are what the kernel asked for, in the calling thread, when it asked FileSwitch to run a file (Start, OS_CLI); otherwise as the caller, with the caller's environment.

#### OS_Process &01: Start

*Starts a command line's program as a task (through FileSwitch).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | string | the program's name, then its arguments, as for *Run |
| On entry | R2 (X2) | uint32 | how: 0 as the caller, 1 waited for, 2 in the background |
| On entry | R3 (X3) | pointer | its environment (strings, each ending with 0, then an empty one), or 0 for the caller's |
| On entry | R4 (X4) | pointer | its attributes (24 bytes, or 40 with bit 5 or 6; a note below), or 0 |
| On exit | R0 (X0) | int64 | its return code, if waited for |
| On exit | R1 (X1) | uint32 | its id |

The attributes, as posix_spawn's: +0 flags (bit 0 in group +4, or a new one of its own if +4 is 0; bit 1 a new session and group of its own; bit 2 its first thread's mask is +8; bit 3 the signals in +16 go back to their defaults; bit 4 nobody will wait for it; bit 5 argv[0] is the string +24 points to; bit 6 argv is the array +32 points to; bit 7, from privileged code only, root's ids rather than the console's, Doc.Plans.Users2), +4 the group, +8 the mask, +16 the signals, each a bit n-1 for signal n, +24 with bit 5 a pointer to argv[0] (execve's, in place of the line's first word, the file's RISC OS name; at most 1023 characters), +32 with bit 6 a pointer to argv's pointers, ended by a null one (execve's argv: each string as it is, in place of the line's words, which cannot hold a double quote or a control character and stop at 1007 characters; at most 8192 strings of 64 KB in all).  The line is still what OS_GetEnv gives. Bit 4 is for a task that is not its starter's to wait for, such as one the desktop's boot sequence starts: *Wait at the prompt would otherwise wait for a task that never ends. Bit 11 (14/12/2026): its first thread waits before its first instruction for a debugger to attach (OS_Debug 0), up to ten seconds, then stops there with a debug event (why 5).  How the Debugger module starts a program to debug the whole of it.

#### OS_Process &02: Wait

*Waits for news of a task this one started: its end, stop or continuing.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | int64 | the task; 0 for any; below 0 for any in group -R1 |
| On entry | R2 (X2) | bits32 | bit 0 do not wait; 1 stops; 2 continuing; 3 leave it; 4 status only; 5 not an end |
| On exit | R0 (X0) | uint32 | the task, or 0 if none has news yet |
| On exit | R1 (X1) | int64 | its return code |
| On exit | R2 (X2) | uint32 | its status, as POSIX's wait gives it (Linux's encoding) |
| On exit | R3 (X3) | uint64 | its CPU time in nanoseconds, with that of its children it waited for |

Without bit 1 or 2 only an end is news, and without bit 3 the task is let go once told of.  The error a task ended with is returned, unless bit 4 is set; its status is then that of the signal that ended it, or of exit code 1.  Bit 5 leaves out a task that has ended (waitid without WEXITED).  A task waited for (not left) adds its CPU time to the waiter's children's (Identify's R5: times, getrusage).  A cancellation point.

#### OS_Process &03: Kill

*Stops a task: SIGTERM, or SIGKILL at once.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | its id |
| On entry | R2 (X2) | bits32 | bit 0: at once; otherwise it is given the error "Stopped by *Kill" |

A stopped task is continued too, so that it can act on it.  Only a task the caller may signal (reason &15's note): &46D otherwise.

#### OS_Process &04: Enumerate

*Describes the task after another, in the order of their ids.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | an id, or 0 for the first |
| On entry | R2 (X2) | pointer | a block of 72 bytes to fill (process_info_t, h.process) |
| On exit | R0 (X0) | uint32 | its id, or 0 when there are no more |

The block: +0 id, +4 parent's id (0 the kernel), +8 state (0 running, 1 waiting, 2 ended, 3 stopped), +12 flags (1 in the background, 2 with nobody to wait for it, 4 in the foreground, 8 a translated task: it has the shared 32-bit module area, OS_Module32 0), +16 bytes paged in (8 bytes), +24 name (32 bytes), +56 the CPU it last ran on, +60 its return code once ended, +64 its group, +68 its session.

#### OS_Process &05: Identify

*Says which task and thread the caller is.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On exit | R0 (X0) | uint32 | the task's id, or 0 for the kernel's own threads |
| On exit | R1 (X1) | uint32 | the thread's id, as *Threads lists it |
| On exit | R2 (X2) | uint32 | the parent's id (0 the kernel) |
| On exit | R3 (X3) | uint32 | the task's group |
| On exit | R4 (X4) | uint32 | its session |
| On exit | R5 (X5) | uint64 | the CPU time in nanoseconds of its children it has waited for, and theirs |

#### OS_Process &06: ReadLaunch

*For FileSwitch: how the kernel asked for a file to be run.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On exit | R0 (X0) | int64 | how (as Start's R2), or -1 if it did not ask |
| On exit | R1 (X1) | bits32 | Start's attribute flags, or 0 (14/12/2026): with bit 11 (for a |

debugger) FileSwitch runs a debug image (&FD3) as the ELF program it is, not by its run action, which starts the debugger.

#### OS_Process &07: SetGroup

*Puts a task in a group (setpgid).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the task: the caller (0) or a child of it in its session |
| On entry | R2 (X2) | uint32 | the group, in the same session, or 0 for the task's own id |

#### OS_Process &08: ReadGroup

*Reads a task's group and session (getpgid, getsid).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | the task, or 0 for the caller |
| On exit | R0 (X0) | uint32 | its group |
| On exit | R1 (X1) | uint32 | its session |

#### OS_Process &09: NewSession

*Starts a session, and a group, led by the caller (setsid).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On exit | R0 (X0) | uint32 | the session: the caller's id |

#### OS_Process &0A: Foreground

*Reads or sets the console's foreground group (tcgetpgrp, tcsetpgrp).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | uint32 | 0 to read it, 1 to set it |
| On entry | R2 (X2) | uint32 | the group to set it to, of session 0; 0 for the * prompt |
| On exit | R0 (X0) | uint32 | the group it was |

#### OS_Process &0B: Fork

*Copies the calling task (fork).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On exit | R0 (X0) | uint32 | the child's id in the parent, and 0 in the child |

The child is the parent as it stands: the same memory, the same open files (sharing where each is read and written from), the same current directory, the same signal actions, and the same group and session.  It carries on where this call was made, which is why the answer says which of the two is asking. The memory is not copied: every page is made read-only in both and counted twice, and whichever writes to one first is given a copy of that page, the other keeping the original.  A page only one of them still holds is made writable again with nothing copied. Only the calling thread is copied, as POSIX says: the child has one thread wherever the parent's others were.  A program that forks with other threads running must know what they were holding, which is why POSIX allows so little between fork and exec. With no thread to be had for the child (every kernel stack in use), the error is NoThreads (&466), which is fork's EAGAIN.

#### OS_Process &0C: CopyBetween

*Moves bytes between two tasks' memory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | uint32 | the task they come from, or 0 for the caller's own memory |
| On entry | R2 (X2) | address | where in it |
| On entry | R3 (X3) | uint32 | the task they go to, or 0 for the caller's own memory |
| On entry | R4 (X4) | address | where in it |
| On entry | R5 (X5) | uint64 | how many |

For modules, and for a program with one side its own memory (0) and the other a task it may trace (root, or the same user throughout: process_vm_readv and process_vm_writev).  It is what the Window Manager's Wimp_TransferBlock is made of, and what the desktop's data transfer protocol rests on (Desktop.Wimp). A task of 0 means that side is the caller's own memory, which is how a module reads a task it is not running in the middle of: the Window Manager fetches a menu's block out of the task that made it long after that task went back to polling. A page the task has never touched is an error and not a silent nothing, since application space is paged in as it is used.

#### OS_Process &0D: CarryOn

*Says whether the calling thread goes on after a program it starts.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | uint32 | 1: an Obey file on this thread has a line to run after this one; 0: that line has run |
| On exit | R0 (X0) | uint32 | how many such files the thread has now |

For modules: the Obey module calls it with 1 before running a line that is not its file's last and with 0 afterwards.  While the count is not 0, a program the thread starts as its caller would (a *Run of an Absolute, an ELF program, a module's application) is waited for and the line returns when it ends, instead of the program taking the task's place.  This is 32-bit RISC OS's Obey exit handler, which is the application's, so that the file goes on when the application ends (Programmer.Obey s.Obey, MyExitHandler); a program started from a file's last line still takes its caller's place, as Obey's Service_NewApplication handler lets go of a file on its last line.

#### OS_Process &0E: ABI

*Reads a task's ABI, or sets the caller's own (Linux's personality).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | uint32 | the task, or 0 for the caller |
| On entry | R2 (X2) | uint32 | 0 to read; 64, 32 or 26 to set the caller's |
| On exit | R0 (X0) | uint32 | its ABI: 64 native AArch64, 32 32-bit code, 26 26-bit code |

The width of the code the task runs.  A task starts at 64, and a new image (a chain) starts at 64 again; the translator sets 32 for the program it runs as it starts.  The Window Manager reads it at Wimp_Initialise: it decides that a task is cooperative and how the task manager labels it (Doc.Interface.Desktop, rule 1).  Only the caller's own can be set.

#### OS_Process &0F: MayWait

*Whether the calling thread may wait.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On exit | R0 (X0) | uint32 | 1 if it may; 0 if it runs routines that must not |
| On exit | R1 (X1) | uint32 | 1 if it is one of the kernel's threads that run every module's routines in turn |

0 on the kernel's timer thread (OS_CallEvery and OS_CallAfter routines) and its legacy interrupt threads, whose routines 5.30 calls at interrupt time, where nothing waits (s.TickEvents, ProcessTickEventChain).  A module that would wait for another thread on behalf of such a caller (the translator's host, for a 32-bit module's service or vector) defers the work instead. R1 is 1 on those threads and on the kernel's callback thread, which may wait but runs every module's transient callbacks one after another (c.callback): a wait there for as long as a person takes stops all of them.  So the Window Manager shows such a caller's error box and does not wait for its answer (Doc.Interface.Desktop, "Error boxes"). R0 is 0 too on a thread that holds a lock another task's code may want (reason &12): the Window Manager's thread holding its own.

#### OS_Process &12: Holding

*Says the calling thread holds, or has let go of, a lock another task's code may want.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &12 |
| On entry | R1 (X1) | uint32 | 1 as it takes such a lock, 0 as it lets go |
| On exit | R0 (X0) | uint32 | how many it holds now (counted; never below 0) |

RiscOS-64's own.  While the count is not 0, MayWait (reason &0F) says the thread may not wait, so a module that would wait for another thread's code on its behalf (the translator's host task, for a 32-bit module's service or vector) defers the work, and transient callbacks due as the thread lets go of the RISC OS lock are run by the kernel's callback thread, not on it.  The Window Manager holds its lock across calls that reach other modules (switching output to a window's buffer issues Service_SwitchingOutputToSprite); waiting there for the host, while the host's 32-bit module code waited for that lock, stopped the desktop (07/11/2026).  Only the caller's own thread.

#### OS_Process &13: IOFor

*Says whose standard input and output the calling thread's console reads and writes are.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &13 |
| On entry | R1 (X1) | uint32 | the task, or 0 for the thread's own again |
| On exit | R0 (X0) | uint32 | the task it was, 0 for its own |

RiscOS-64's own.  For a host running another task's * command (the translator's host, Programmer.Translator c.host): on 5.30 a module's command runs in its caller, so what it prints goes where the caller's output does, a task window's included; here the host runs it and says whose it is.  The task is held until the thread names another or 0.  Only the caller's own thread.

| Error | Name | errno | Message |
|---|---|---|---|
| &455 | NoTask | ESRCH | There is no task &lt;id&gt; |

#### OS_Process &11: Limits

*Reads or sets one of the caller's resource limits (getrlimit, setrlimit).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | uint32 | the limit, as Linux numbers them: RLIMIT_STACK 3, RLIMIT_NOFILE 7, up to 15 |
| On entry | R2 (X2) | uint32 | 0 to read it, 1 to set it |
| On entry | R3 (X3) | uint64 | the soft limit to set; all ones is no limit |
| On entry | R4 (X4) | uint64 | the hard limit to set |
| On exit | R3 (X3) | uint64 | the soft limit (before it was set) |
| On exit | R4 (X4) | uint64 | the hard limit |

Each task's own; a fork and a program it starts have their caller's.  Every limit starts as none, apart from the descriptors, soft 1024 and hard 4096, and RLIMIT_RTPRIO (14), 0, as Linux's. Root may raise a hard limit as well as lower it; another user may only lower it (&46D).  The descriptors go no further than 1048576, Linux's fs.nr_open (&45F); a soft limit below a descriptor already open refuses only new ones.  The kernel enforces the descriptors (a descriptor at or past the soft limit is not given out), the address space (RLIMIT_AS: what OS_VM has reserved for the task may not pass it) and, for a task that is not root, RLIMIT_RTPRIO (OS_Thread &09 and &0D), and keeps the rest for the task and its children to read, as Linux keeps RLIMIT_RSS.

#### OS_Process &10: Usage

*Where the CPUs' time has gone, and each task's time, threads and memory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | pointer | a block to fill: a header, then a record for each CPU, then a record for each task |
| On entry | R2 (X2) | uint64 | its size: at least the header and the CPUs' records |
| On exit | R0 (X0) | uint64 | the bytes the whole answer needs, every task's record among them |

Modelled on Linux's /proc/stat and /proc/&lt;pid&gt;/stat; every time is in nanoseconds, measured with the generic timer (CNTPCT_EL0, at CNTFRQ_EL0) at each thread switch.  The header, 64 bytes: +0 its size, +4 a CPU record's (48), +8 a task record's (88), +12 CPUs given, +16 tasks given, +20 tasks there are, +24 the monotonic clock now (8 bytes; since the machine started), +32 the kernel's own threads' time (8 bytes; idle threads not among them), +40 those threads, +44 threads there are, +48 of them running or ready, +52 threads ever made, +56 switches on every CPU (8 bytes). A CPU's record: +0 its number, +4 flags (bit 0 online), +8 its time running threads, +16 running its idle thread, +24 switches, +32 inter-processor interrupts taken, +40 timer interrupts taken (each 8 bytes).  Busy and idle add up to the time since it started. A task's record: +0 id, +4 parent's id, +8 ABI (as reason 14), +12 state (as reason 4's), +16 threads, +20 of them running or ready, +24 its time (8 bytes): every thread it has had, ended ones among them, to now; +32 their switches (8 bytes), +40 application space paged in, the task manager's figure (8 bytes), +48 its private range (OS_VM) given memory (8 bytes), +56 its name (32 bytes). Tasks are in the order of their ids, as many as fit.  A 32-bit task's time is its translator's, which runs in the task.  Dynamic areas have no owner and are not counted against any task.

#### OS_Process &18: Describe

*Describes a task: what /proc/&lt;pid&gt; shows (Doc.Plans.UnixEnv 2.3).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R1 (X1) | uint32 | the task, 0 for the caller |
| On entry | R2 (X2) | uint32 | the item: 0 summary, 1 argv, 2 environment, 3 current directory, 4 root, 5 program, 6 descriptors, 7 memory map, 8 threads, 9 resource limits |
| On entry | R3 (X3) | pointer | a buffer |
| On entry | R4 (X4) | uint64 | its size |
| On entry | R5 (X5) | uint32 | item 8: a thread, 0 for every one |
| On exit | R0 (X0) | uint64 | the bytes the whole answer needs |

The records are Lib.KernelLib h.procdesc's: the summary 240 bytes (ids, state, terminal as Linux numbers it, policy, ids, start time, CPU time, statm's pages, signals, name); argv and the environment the task started with, each string ended by a zero; names from the root, ended by a zero; a descriptor 296 bytes (number, kind, O_ flags, offset, device, inode, name as Linux's /proc/&lt;pid&gt;/fd names it); a run of memory 304 bytes; a thread 64 bytes.  As much as fits is given, whole records only.  For modules, and for a program about itself or a root program; the environment, descriptors and map only to root, the task itself, or the same real user (&46D), as Linux's ptrace access mode.

#### OS_Process &1A: DeleteMode

*Reads or sets whether what the caller removes may be kept (the Bin).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1A |
| On entry | R1 (X1) | uint32 | 0 to read, 1 to set |
| On entry | R2 (X2) | uint32 | to set: 0 normal (the rules decide), 1 for good, 2 keep |
| On exit | R0 (X0) | uint32 | the mode before |

The caller's own; its children inherit it, and a chain keeps it. CLib will set 1 for RISCOS_BIN=0 and 2 for RISCOS_BIN=1.

#### OS_Process &14: ReadIds

*Reads a task's user and group ids (getuid, getresuid, getgroups).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On entry | R1 (X1) | uint32 | the task, 0 for the caller, or -1 for the console's |
| On entry | R2 (X2) | pointer | a block to fill, or 0 |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | uint32 | how many supplementary groups the task has |

The block: +0 the real user id, +4 the effective, +8 the saved, +12 the real group id, +16 the effective, +20 the saved, then the supplementary groups, 4 bytes each, as many as fit (at most 32). Any task may read any task's, as Linux's /proc/&lt;pid&gt;/status. Each task has its own ids (Doc.Interface.Programs, "Users"): every task the kernel starts is user 0 and group 0, root, with no others; a start, a fork and a chain keep the caller's, and nothing else changes them but the task itself or a set-user-ID program.

#### OS_Process &15: SetIds

*Sets the caller's user or group ids (setuid, setreuid, setresuid, and the gid calls).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |
| On entry | R1 (X1) | bits32 | bits 0-1 the call: 0 setresuid, 1 setreuid, 2 setuid; bit 2 the group ids |
| On entry | R2 (X2) | uint32 | the real id, or &FFFFFFFF to leave it; setuid's id |
| On entry | R3 (X3) | uint32 | the effective id, or &FFFFFFFF |
| On entry | R4 (X4) | uint32 | the saved id, or &FFFFFFFF |

POSIX's rule for the call named, as Linux's, applied as one step under the task's lock.  Root (an effective user id of 0, for the group ids too) may set any.  Otherwise setuid sets the effective id alone, to the real or saved one; setreuid's real id must be the real or effective one and its effective id one of the three, and the saved id becomes the new effective one if the real id is given, or the effective id is given and is not the old real one; setresuid's each must be one of the three.  &46D otherwise; &453 for setuid's &FFFFFFFF.  A task may signal another (OS_Signal 3, reason &03) if it is root, if its real or effective user id is the other's real or saved one, or if the signal is SIGCONT and both are in one session; and set the scheduling of another (OS_Thread &0D) if it is root or the other's real or effective user id is its effective one.

#### OS_Process &16: SetGroups

*Sets the caller's supplementary groups (setgroups).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &16 |
| On entry | R1 (X1) | uint32 | how many, at most 32 |
| On entry | R2 (X2) | pointer | the list, 4 bytes each |

Root only (&46D).

#### OS_Process &17: SetTaskIds

*Sets a task's or the console's ids and groups in one step (Doc.Plans.Users2).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &17 |
| On entry | R1 (X1) | uint32 | the task, 0 for the caller, or -1 for the console |
| On entry | R2 (X2) | pointer | a block as ReadIds' (24 bytes, then the groups) |
| On entry | R3 (X3) | uint64 | its size: 24 plus 4 a group, at most 32 groups |

For privileged code (the Users module) or a root task (&46D). Tasks started with no calling task take the console's ids.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osprocess.

### OS_Thread (SWI &82)

*A program's threads: made, ended, waited for, cancelled and scheduled.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotProgram (&460): "OS_Thread is for programs' threads".

RiscOS-64's own (Doc.Interface.Programs, "Threads").  For programs: a thread runs at EL0 in its task, and a task ends whole, every thread, on OS_Exit, an error or fault it does not handle, or *Kill.  A thread is known by its id, as *Threads lists it; 0 in R1 is the caller.  Real-time threads (FIFO, round-robin) come before every time-shared one, and after the kernel's interrupt threads, but have at most 95 of each CPU's 100 ticks in a second while a time-shared thread is waiting to run there.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &459 | Interrupted | EINTR | Interrupted |
| &460 | NotProgram | EPERM | OS_Thread is for programs' threads |
| &461 | BadArgs | EINVAL | Bad OS_Thread argument |
| &462 | NoThread | ESRCH | There is no thread &lt;id&gt; in this task |
| &463 | NotJoinable | EINVAL | That thread cannot be waited for |
| &464 | JoinSelf | EDEADLK | A thread cannot wait for itself to end |
| &465 | Cancelled | ECANCELED | Cancelled |
| &466 | NoThreads | EAGAIN | Not enough memory for another thread |
| &467 | Policy | ENOTSUP | Not a policy and priority OS_Thread knows |
| &455 | NoTask | ESRCH | There is no task &lt;id&gt; |
| &46D | NotPermitted | EPERM | Only root may do that |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Create | SAFE | on | Makes a thread in the caller's task. |
| &01 | Exit | SAFE | on | Ends the calling thread; the last ends the task, with 0. |
| &02 | Join | SAFE | on | Waits for a thread of the task to end; a cancellation point. |
| &03 | Detach | SAFE | on | Lets a thread go when it ends, with nothing to wait for it. |
| &04 | Self | SAFE | on | The calling thread's id. |
| &05 | Yield | SAFE | on | Gives the CPU to another thread, if one is ready. |
| &06 | Cancel | SAFE | on | Asks a thread to stop, as pthread_cancel does. |
| &07 | SetCancelState | SAFE | on | Puts off being cancelled, or allows it again, and says how. |
| &08 | TestCancel | SAFE | on | Gives "Cancelled" if the caller has been, and allows it. |
| &09 | SetScheduling | SAFE | on | Sets a thread's policy, priority, and the CPUs it may run on. |
| &0A | ReadScheduling | SAFE | on | Reads a thread's scheduling, and where it last ran. |
| &0B | SetName | SAFE | on | Names a thread, for *Threads and debuggers. |
| &0C | SetCancelEntry | SAFE | on | Sets where an asynchronously cancelled thread of the task goes. |
| &0D | TaskScheduling | SAFE | on | Reads or sets a task's scheduling, as POSIX's sched_* calls do. |
| &0E | Nice | SAFE | on | Reads or sets nice values (getpriority, setpriority). |
| &0F | Barrier | SAFE | on | A memory barrier on every CPU running the task (membarrier). |

#### OS_Thread &00: Create

*Makes a thread in the caller's task.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | address | where it starts, at EL0 |
| On entry | R2 (X2) | uint64 | its X0 |
| On entry | R3 (X3) | address | the top of its stack, which the caller has made: 16-byte aligned |
| On entry | R4 (X4) | uint64 | its TLS pointer (TPIDR_EL0) |
| On entry | R5 (X5) | bits32 | bit 0: detached, so that nothing waits for its end; bit 1: R8 is its mask |
| On entry | R6 (X6) | int32 | its priority, 0 to 2, or -1 for the caller's |
| On entry | R7 (X7) | int32 | the CPU it runs on, or -1 for any |
| On entry | R8 (X8) | bits64 | its signal mask, with R5 bit 1; otherwise it has the caller's |
| On exit | R0 (X0) | uint32 | its id |

#### OS_Thread &01: Exit

*Ends the calling thread; the last ends the task, with 0.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint64 | the value Join gives |

#### OS_Thread &02: Join

*Waits for a thread of the task to end; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the thread |
| On exit | R0 (X0) | uint64 | the value it ended with |

#### OS_Thread &03: Detach

*Lets a thread go when it ends, with nothing to wait for it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the thread |

#### OS_Thread &04: Self

*The calling thread's id.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On exit | R0 (X0) | uint32 | its id |

#### OS_Thread &05: Yield

*Gives the CPU to another thread, if one is ready.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |

#### OS_Thread &06: Cancel

*Asks a thread to stop, as pthread_cancel does.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | the thread, or 0 for the caller |

#### OS_Thread &07: SetCancelState

*Puts off being cancelled, or allows it again, and says how.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | bits32 | bit 0: put it off; bit 1: asynchronously |
| On exit | R0 (X0) | bits32 | what it was |

Asynchronous cancellation acts as the thread next returns to its program, wherever it is: to the task's cancellation entry (reason 12), or, with none, it ends with the value -1 (PTHREAD_CANCELED).

#### OS_Thread &08: TestCancel

*Gives "Cancelled" if the caller has been, and allows it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |

#### OS_Thread &09: SetScheduling

*Sets a thread's policy, priority, and the CPUs it may run on.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint32 | the thread, or 0 for the caller |
| On entry | R2 (X2) | uint32 | the policy: 0 time-shared, 1 FIFO, 2 round-robin (POSIX's SCHED_*) |
| On entry | R3 (X3) | int32 | the priority, 0 to 2 time-shared, 1 to 32 real-time; -1 to leave it |
| On entry | R4 (X4) | int32 | the CPU it runs on, -1 for any, or -2 to leave it |

#### OS_Thread &0A: ReadScheduling

*Reads a thread's scheduling, and where it last ran.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | uint32 | the thread, or 0 for the caller |
| On exit | R2 (X2) | uint32 | the policy |
| On exit | R3 (X3) | uint32 | the priority, in the policy's terms |
| On exit | R4 (X4) | int32 | the CPU it runs on, or -1 for any |
| On exit | R5 (X5) | int32 | the CPU it last ran on |
| On exit | R6 (X6) | uint32 | the scheduler's level it runs at now, 0 to 35 (a note below) |

R6 is higher than the thread's own level while it holds a priority-inheritance futex that a higher-priority thread waits for.

#### OS_Thread &0B: SetName

*Names a thread, for *Threads and debuggers.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | uint32 | the thread, or 0 for the caller |
| On entry | R2 (X2) | string | its name: 23 characters are kept |

#### OS_Thread &0C: SetCancelEntry

*Sets where an asynchronously cancelled thread of the task goes.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | address | the entry, at EL0, or 0 for none |
| On exit | R0 (X0) | address | the one before |

It is entered with X0 where the thread was, on its own stack, and does not return: it runs the cleanup handlers and ends the thread.

#### OS_Thread &0D: TaskScheduling

*Reads or sets a task's scheduling, as POSIX's sched_* calls do.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | uint32 | the task, or 0 for the calling thread |
| On entry | R2 (X2) | int32 | the policy to set (as SetScheduling's), or -1 only to read |
| On entry | R3 (X3) | int32 | the priority to set, in the policy's terms; -1 time-shared: as it is |
| On exit | R1 (X1) | uint32 | the thread it applies to |
| On exit | R2 (X2) | uint32 | the policy |
| On exit | R3 (X3) | uint32 | the priority, in the policy's terms |
| On exit | R4 (X4) | uint64 | the round-robin turn, in nanoseconds: a tick; 0 for FIFO |

A task's scheduling is its first thread's: the one still running that was made first, as Linux's sched_setscheduler names the thread whose id is the process's.  Any task's may be read or set.  A task with no thread running (one that has ended) gives NoTask.  A new thread made with R6 -1, and a Fork's child, have the policy and priority of the thread that made them.

#### OS_Thread &0E: Nice

*Reads or sets nice values (getpriority, setpriority).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | uint32 | which: 0 a task, 1 a group, 2 a user (PRIO_*) |
| On entry | R2 (X2) | uint32 | who: the task, group or user id, 0 for the caller's |
| On entry | R3 (X3) | int32 | the nice value to set, -20 to 19 |
| On entry | R4 (X4) | uint32 | 0 to read, 1 to set |
| On exit | R0 (X0) | int32 | read: the lowest nice value of those named |

Time-shared threads run at priority 2 below 0, 1 from 0 to 9 and 0 from 10.  Lowering a value needs root or RLIMIT_NICE (13) (ProcAccessDenied, EACCES); another user's task needs root (ProcNotPermitted, EPERM).  NoTask if none is found.

#### OS_Thread &0F: Barrier

*A memory barrier on every CPU running the task (membarrier).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | bits32 | bit 0: only say whether it can be done |

Every other CPU takes an interrupt, with a full barrier, before it returns.  BadArgs on a machine without inter-processor interrupts.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osthread.

### OS_Futex (SWI &83)

*Waits on a word of memory, and wakes what waits on it.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotProgram (&45A): "OS_Futex is for programs".

RiscOS-64's own (Doc.Interface.Programs, "Synchronisation").  What a program's locks, condition variables and semaphores are made of, in its own memory, and what a module waits on for the task that called it, in its workspace.  A wait ends when it is woken, when its time is up, or when its task is stopped or its thread cancelled. A futex is the calling task's own: the word's address in it, so two tasks may use the same address for different futexes.  Adding &100 to the reason makes it one shared between tasks, keyed on where the word is in memory instead, so two tasks that see one page of shared memory (a file mapped shared, OS_VM 6) at addresses of their own are waiting on the same futex.  A shared futex belongs in memory that is shared, which is never copied on a write; in private memory the page it is keyed on would move under it.  In the shared space (&80000000 to &100000000: module workspace, the RMA, dynamic areas) a shared futex is keyed on the word's address, the same in every task, and a thread with no task (a ticker routine) may Wake it (&101); that is all such a thread may do, and anything else is NotProgram.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &458 | BadAddress | EFAULT | A futex must be a word the caller may read, on a 4-byte boundary |
| &459 | Interrupted | EINTR | Interrupted |
| &45A | NotProgram | EPERM | OS_Futex is for programs |
| &45B | BadReason | EINVAL | Bad OS_Futex call |
| &465 | Cancelled | ECANCELED | Cancelled |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Wait | SAFE | on | Sleeps while a word holds a value; a cancellation point. |
| &01 | Wake | SAFE | on | Wakes threads waiting on a word. |
| &02 | Requeue | SAFE | on | Wakes some waiting on a word and moves the rest to another. |
| &03 | LockPI | SAFE | on | Takes a priority-inheritance futex, waiting for it; a cancellation point. |
| &04 | UnlockPI | SAFE | on | Gives a priority-inheritance futex to its highest-priority waiter. |
| &05 | Robust | SAFE | on | Sets or reads a thread's robust futex list (set_robust_list). |

#### OS_Futex &00: Wait

*Sleeps while a word holds a value; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | address | the word |
| On entry | R2 (X2) | uint32 | the value |
| On entry | R3 (X3) | int64 | the most nanoseconds to wait, or -1 for as long as it takes |
| On exit | R0 (X0) | uint32 | 0 woken, 1 the word did not hold the value, 2 timed out |

#### OS_Futex &01: Wake

*Wakes threads waiting on a word.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | address | the word |
| On entry | R2 (X2) | uint64 | how many at most |
| On exit | R0 (X0) | uint64 | how many were woken |

#### OS_Futex &02: Requeue

*Wakes some waiting on a word and moves the rest to another.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | address | the word |
| On entry | R2 (X2) | uint32 | the value it must hold, or nothing is done |
| On entry | R3 (X3) | uint64 | how many to wake at most |
| On entry | R4 (X4) | address | the other word |
| On entry | R5 (X5) | uint64 | how many to move to it at most |
| On exit | R0 (X0) | uint32 | 0 done, 1 the word did not hold the value |
| On exit | R1 (X1) | uint64 | how many were woken or moved |

#### OS_Futex &03: LockPI

*Takes a priority-inheritance futex, waiting for it; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | address | the word: its owner's thread id, bit 31 while others wait |
| On entry | R2 (X2) | int64 | the most nanoseconds to wait, or -1 for as long as it takes |
| On exit | R0 (X0) | uint32 | 0 taken, 2 timed out |

While it waits, the owner, and each owner it waits for in turn, runs at its priority if that is higher (PTHREAD_PRIO_INHERIT).  Taken with nobody waiting, the word is the program's to set: 0 to its thread id.

#### OS_Futex &04: UnlockPI

*Gives a priority-inheritance futex to its highest-priority waiter.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | address | the word |

With nobody waiting the program sets the word to 0 itself.

#### OS_Futex &05: Robust

*Sets or reads a thread's robust futex list (set_robust_list).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | address | the list's head, -1 to read, or -2 to mark its locks now and forget it |
| On entry | R2 (X2) | uint64 | its length: 24, Linux's struct robust_list_head |
| On entry | R3 (X3) | uint32 | to read: the thread, or 0 for the caller |
| On exit | R0 (X0) | address | the head |
| On exit | R1 (X1) | uint64 | the length |

As the thread ends, however it ends (Exit, the task's end, an exec), each lock on the list whose word holds its id gets FUTEX_OWNER_DIED (bit 30) and one waiter is woken; a priority-inheritance lock (an entry with bit 0 set) is given to its highest-priority waiter.  At most 2048 entries are walked.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/futex.

### OS_Signal (SWI &84)

*POSIX's signals: actions, masks, sending, waiting, and handlers' frames.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotProgram (&475): "OS_Signal is for programs".

RiscOS-64's own (Doc.Interface.Programs, "Signals").  For programs.  Signals are numbered 1 to 64 as Linux's are, 32 on real-time and queued with their values; a set is 64 bits, bit n-1 for signal n.  Actions, siginfo_t, stack_t and a handler's frame are Linux's, on AArch64.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &459 | Interrupted | EINTR | Interrupted |
| &465 | Cancelled | ECANCELED | Cancelled |
| &455 | NoTask | ESRCH | There is no task &lt;id&gt; |
| &462 | NoThread | ESRCH | There is no thread &lt;id&gt; in this task |
| &469 | NoGroup | ESRCH | There is no task group &lt;id&gt; |
| &474 | BadSignal | EINVAL | Not a signal: they are 1 to 64 |
| &475 | NotProgram | EPERM | OS_Signal is for programs |
| &476 | BadReason | EINVAL | Bad OS_Signal call |
| &477 | QueueFull | EAGAIN | Too many signals are waiting for that task |
| &478 | SmallStack | ENOMEM | An alternate stack must be at least 5120 bytes |
| &479 | OnAltStack | EPERM | The alternate stack is in use |
| &47A | NoRestorer | EINVAL | A handler needs a restorer, to return through |
| &47B | BadFrame | EFAULT | Not a signal frame |
| &47C | NoSignal | EAGAIN | No signal came in time |
| &47D | Uncatchable | EINVAL | SIGKILL and SIGSTOP cannot be caught, blocked or ignored |
| &47E | EndedBySignal | EINTR | Ended by signal &lt;n&gt; (&lt;name&gt;) |
| &46D | NotPermitted | EPERM | Only root may do that |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Action | SAFE | on | Reads and sets a signal's action (sigaction). |
| &01 | Mask | SAFE | on | Changes the calling thread's mask (pthread_sigmask). |
| &02 | Pending | SAFE | on | The signals pending for the calling thread or its task (sigpending). |
| &03 | Send | SAFE | on | Sends a signal (kill, killpg, tgkill, raise, sigqueue). |
| &04 | Wait | SAFE | on | Waits for one of a set of signals, and takes it (sigtimedwait). |
| &05 | Suspend | SAFE | on | Waits, with another mask, until a handler has run (sigsuspend). |
| &06 | AltStack | SAFE | on | Reads and sets the calling thread's alternate stack (sigaltstack). |
| &07 | Return | SAFE | on | Returns from a handler, through its restorer (rt_sigreturn). |
| &08 | Escape | SAFE | on | Says whether Escape is SIGINT for the caller's task. |
| &09 | Stopping | SAFE | on | Whether the calling thread's task is ending, for a module's long loop. |

#### OS_Signal &00: Action

*Reads and sets a signal's action (sigaction).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint32 | the signal |
| On entry | R2 (X2) | pointer | the new action (32 bytes, a note below), or 0 |
| On entry | R3 (X3) | pointer | where to put the old one, or 0 |

An action is Linux's k_sigaction: +0 the handler (0 default, 1 ignore), +8 the flags (SA_*), +16 the restorer, +24 the mask added while the handler runs.

#### OS_Signal &01: Mask

*Changes the calling thread's mask (pthread_sigmask).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | how: 0 block, 1 unblock, 2 set |
| On entry | R2 (X2) | bits64 | the signals |
| On exit | R0 (X0) | bits64 | the mask before |

#### OS_Signal &02: Pending

*The signals pending for the calling thread or its task (sigpending).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On exit | R0 (X0) | bits64 | the signals |

#### OS_Signal &03: Send

*Sends a signal (kill, killpg, tgkill, raise, sigqueue).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | to whom: 0 a task, 1 a thread of the caller's, 2 a group, 3 every task but the caller's, 4 a thread of any task |
| On entry | R2 (X2) | uint32 | its id, or 0 for the caller's own (not for 4) |
| On entry | R3 (X3) | uint32 | the signal, or 0 only to check it is there |
| On entry | R4 (X4) | uint64 | a value, for a real-time signal's handler |
| On entry | R5 (X5) | bits32 | bit 0: queued with the value (sigqueue) |
| On entry | R6 (X6) | uint32 | for 4, the task the thread must be in (tgkill's tgid), or 0 for any |

4 is tgkill and tkill to another task's thread (Wine's server stops, interrupts and ends its clients' threads so): the same permission as a task's, and "There is no thread in this task" (ESRCH) if the thread is not there or not in the task named.

#### OS_Signal &04: Wait

*Waits for one of a set of signals, and takes it (sigtimedwait).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | bits64 | the set |
| On entry | R2 (X2) | int64 | the most nanoseconds to wait, or -1 for as long as it takes |
| On entry | R3 (X3) | pointer | a siginfo_t (128 bytes) for what it carried, or 0 |
| On exit | R0 (X0) | uint32 | the signal |

#### OS_Signal &05: Suspend

*Waits, with another mask, until a handler has run (sigsuspend).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | bits64 | the mask to wait with |

Returns "Interrupted" once a handler has run; the mask is put back as that handler returns.

#### OS_Signal &06: AltStack

*Reads and sets the calling thread's alternate stack (sigaltstack).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | pointer | the new one (a stack_t: +0 base, +8 flags, +16 size), or 0 |
| On entry | R2 (X2) | pointer | where to put the old one, or 0 |

#### OS_Signal &07: Return

*Returns from a handler, through its restorer (rt_sigreturn).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |

SP must be where the handler was given its frame.  The registers, floating point and SIMD, mask and alternate stack are put back from it; the SWI does not return to its caller.

#### OS_Signal &08: Escape

*Says whether Escape is SIGINT for the caller's task.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | 1 for SIGINT, 0 for the escape condition |
| On exit | R0 (X0) | uint32 | what it was |

The C library asks for 1.  A task with an action of its own for SIGINT has it as SIGINT too.

#### OS_Signal &09: Stopping

*Whether the calling thread's task is ending, for a module's long loop.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On exit | R0 (X0) | uint32 | 1 if it is ending (SIGKILL, *Kill, its exit), else 0 |

For modules, from any thread: work done in a module on a program's behalf (a file write that fills a gap, say) asks this between pieces and gives up with Interrupted (&459) when it is 1, as Linux's fatal_signal_pending does, since a SWI that never returns cannot be reached by the kill.  A thread with no task is never ending.  Programs may call it too.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/ossignal.

### OS_Clock (SWI &85)

*The clocks, to the nanosecond, and sleeping on them.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets TimerNotProgram (&483): "A timer is for programs".

RiscOS-64's own (Doc.Interface.Programs, "Time").  The clocks are numbered as POSIX's are on Linux: 0 the date and time (nanoseconds since 1970, UTC, starting at 0 with no clock to set it from), 1 monotonic and 7 since boot (the same: the machine does not suspend), 2 the caller's task's CPU time, 3 the calling thread's.  RISC OS's time (OS_Word 14, Sys$Time) is clock 0. Another task's or thread's CPU time is a negative clock, as Linux makes one: ~id &lt;&lt; 3, with bit 2 set for a thread of the caller's task, and 2 (or 0, 1: the same here) in bits 0 and 1; id 0 is the caller.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &459 | Interrupted | EINTR | Interrupted |
| &465 | Cancelled | ECANCELED | Cancelled |
| &470 | BadClock | EINVAL | Not a clock OS_Clock knows |
| &471 | ClockNotSettable | EPERM | Only the date and time (clock 0) can be set |
| &472 | ClockNoSleep | EINVAL | Sleeping is on clocks 0, 1 and 7 |
| &473 | BadReason | EINVAL | Bad OS_Clock call |
| &480 | NoTimer | EINVAL | There is no timer &lt;id&gt; in this task |
| &481 | TooManyTimers | EAGAIN | A task may have 32 timers |
| &482 | BadNotify | EINVAL | Not a way for a timer to tell: 0 a signal, 1 nothing, 2 a thread |
| &483 | TimerNotProgram | EPERM | A timer is for programs |
| &462 | NoThread | ESRCH | There is no thread &lt;id&gt; in this task |
| &184 | NoSpace | ENOMEM | Not enough memory for a timer |
| &474 | BadSignal | EINVAL | Not a signal: they are 1 to 64 |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Read | SAFE | on | Reads a clock. |
| &01 | Resolution | SAFE | on | How finely a clock counts. |
| &02 | Set | SAFE | on | Sets the date and time. |
| &03 | Sleep | SAFE | on | Sleeps for a time, or until one; a cancellation point. |
| &04 | TimerCreate | SAFE | on | Makes a timer on a clock (timer_create). |
| &05 | TimerSet | SAFE | on | Arms or disarms a timer (timer_settime). |
| &06 | TimerRead | SAFE | on | Reads a timer (timer_gettime, timer_getoverrun). |
| &07 | TimerDelete | SAFE | on | Deletes a timer (timer_delete). |
| &08 | IntervalTimer | SAFE | on | Sets or reads an interval timer (setitimer, getitimer, alarm). |
| &09 | Page | SAFE | on | Where the clock page is (h.clock). |

#### OS_Clock &00: Read

*Reads a clock.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint32 | the clock |
| On exit | R0 (X0) | int64 | its time, in nanoseconds |

#### OS_Clock &01: Resolution

*How finely a clock counts.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the clock |
| On exit | R0 (X0) | uint64 | nanoseconds |

#### OS_Clock &02: Set

*Sets the date and time.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the clock: 0 |
| On entry | R2 (X2) | int64 | nanoseconds since the start of 1970, UTC |

#### OS_Clock &03: Sleep

*Sleeps for a time, or until one; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the clock: 0, 1 or 7 |
| On entry | R2 (X2) | bits32 | bit 0: R3 is the time to sleep until, not for |
| On entry | R3 (X3) | int64 | nanoseconds |
| On exit | R0 (X0) | int64 | what was left of it, if it was interrupted |

To within microseconds: the next deadline is set in hardware.  Its task stopping, its thread being cancelled or a signal ends it, with the error that says so, and it is never called again (SA_RESTART).

#### OS_Clock &04: TimerCreate

*Makes a timer on a clock (timer_create).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the clock |
| On entry | R2 (X2) | uint32 | how it tells: 0 a signal to the task, 1 nothing, 2 a signal to thread R5 |
| On entry | R3 (X3) | uint32 | the signal |
| On entry | R4 (X4) | uint64 | the signal's value |
| On entry | R5 (X5) | uint32 | the thread, for R2 = 2 |
| On exit | R0 (X0) | uint32 | the timer's id |

#### OS_Clock &05: TimerSet

*Arms or disarms a timer (timer_settime).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the timer |
| On entry | R2 (X2) | bits32 | bit 0: R3 is a time on the clock, not from now |
| On entry | R3 (X3) | int64 | when it first expires, in nanoseconds, or 0 to disarm it |
| On entry | R4 (X4) | int64 | the interval after that, or 0 for once |
| On exit | R0 (X0) | int64 | what was left of the old setting |
| On exit | R1 (X1) | int64 | its interval |

#### OS_Clock &06: TimerRead

*Reads a timer (timer_gettime, timer_getoverrun).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | the timer |
| On exit | R0 (X0) | int64 | nanoseconds until it expires, or 0 if it is disarmed |
| On exit | R1 (X1) | int64 | its interval |
| On exit | R2 (X2) | uint32 | the overruns counted as its last signal was given |

#### OS_Clock &07: TimerDelete

*Deletes a timer (timer_delete).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the timer |

#### OS_Clock &08: IntervalTimer

*Sets or reads an interval timer (setitimer, getitimer, alarm).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | which: 0 real time (SIGALRM), 1 CPU time (SIGVTALRM), 2 CPU time (SIGPROF) |
| On entry | R2 (X2) | int64 | first expiry in nanoseconds, 0 to disarm, or -1 only to read |
| On entry | R3 (X3) | int64 | the interval |
| On exit | R0 (X0) | int64 | what was left |
| On exit | R1 (X1) | int64 | the old interval |

Timers on CPU time (clocks 2 and 3, and interval timers 1 and 2) are counted at each tick.  A timer expiring while its signal is still waiting counts an overrun.  A task's timers go when it ends or chains; its interval timers stay across a chain.

#### OS_Clock &09: Page

*Where the clock page is (h.clock).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On exit | R0 (X0) | pointer | the clock page: read-only at EL0, the same in every task |

A program reads clocks 0, 1 and 7 from it without a SWI: CNTPCT_EL0 (readable at EL0) as nanoseconds, ticks * ns_q + (ticks * ns_r) &gt;&gt; 64 (a 128-bit product), plus realtime_offset for clock 0.  Its words: +0 version (1), +4 counter (0: CNTPCT_EL0), +8 frequency in Hz, +16 realtime_offset in nanoseconds (one word, changed whole), +24 ns_q, +32 ns_r. An error (BadReason) where there is none: use reason 0.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osclock.

### OS_VM (SWI &86)

*A task's own memory: reserving addresses, giving them memory, and what may be done with it.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotProgram (&4E0): "OS_VM is for programs".

RiscOS-64's own (Doc.Interface.Programs, "Memory").  Application space at &8000 stays as it is, for RISC OS programs; this manages the private range, &1_0000_0000 to &FFFF_FFFF_FFFF, which is the task's own and is where a POSIX program's mmap, munmap and mprotect land (Doc.Interface.ABI, "Address space"). Addresses come in two steps, so that a large range may be held without asking for the memory to fill it: Reserve takes addresses and nothing else, and Commit gives some of them memory.  A committed page is given memory, zeroed, as it is first touched, so committing more than is used costs only the bookkeeping. An address or size that is not a whole number of 4 KB pages is rounded out to one: the base down, the end up.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4E0 | NotProgram | EPERM | OS_VM is for programs |
| &4E1 | BadRange | EINVAL | &&lt;number&gt; is not in this task's private range |
| &4E2 | Taken | EEXIST | Those addresses are taken |
| &4E3 | NoRoom | ENOMEM | There is no room in the private range for &lt;number&gt; bytes |
| &4E4 | NotReserved | EINVAL | Those addresses are not reserved |
| &4E5 | BadProtection | ENOTSUP | Memory is not writable and executable at once |
| &4E6 | BadReason | EINVAL | Bad OS_VM call |
| &4E7 | NotMappable | ENODEV | &lt;fs&gt; does not offer its files' pages |
| &4E8 | NotAFile | ENODEV | Only a file's pages may be mapped |
| &492 | NoAccess | EACCES | That descriptor is not open for that mapping |
| &184 | NoSpace | ENOMEM | Not enough memory |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Reserve | SAFE | on | Takes a range of addresses, with no memory behind it. |
| &01 | Release | SAFE | on | Gives a range of addresses back. |
| &02 | Commit | SAFE | on | Gives reserved addresses memory. |
| &03 | Decommit | SAFE | on | Gives the memory back, keeping the addresses. |
| &04 | Protect | SAFE | on | Says what may be done with committed memory. |
| &05 | Query | SAFE | on | What is at an address. |
| &06 | MapFile | SAFE | on | An object's pages at an address (mmap of a file). |
| &07 | Sync | SAFE | on | Writes a shared mapping's changes back. |
| &08 | MapShared | SAFE | on | Maps a file's pages for privileged code (c.vmshared). |
| &09 | UnmapShared | SAFE | on | Undoes a MapShared. |
| &0A | Prefetch | SAFE | on | Start-up prefetch: records the pages a start touches, and reads them back next time. |

#### OS_VM &00: Reserve

*Takes a range of addresses, with no memory behind it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint64 | the address wanted, or 0 for anywhere |
| On entry | R2 (X2) | size | how many bytes |
| On entry | R3 (X3) | bits32 | 1: it must be at R1, and the call fails if those addresses are taken |
| On exit | R0 (X0) | uint64 | where it is |

Without bit 0, R1 is a hint: the kernel takes the addresses asked for if they are free and finds room elsewhere if not.  Nothing is readable or writable until it is committed, so a reservation is also how a guard is made: the pages below a thread's stack are reserved and never committed, and touching one faults.

#### OS_VM &01: Release

*Gives a range of addresses back.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint64 | the address |
| On entry | R2 (X2) | size | how many bytes |

Any memory committed within it is given back too.  A range that was never reserved is not an error: releasing is idempotent, as POSIX's munmap is.

#### OS_VM &02: Commit

*Gives reserved addresses memory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint64 | the address |
| On entry | R2 (X2) | size | how many bytes |
| On entry | R3 (X3) | bits32 | what may be done with it: 1 read, 2 write, 4 execute |

The whole range must be reserved.  Each page is given memory, zeroed, as it is first touched, so this costs only the bookkeeping until the memory is used.  Committing what is already committed sets its protection, and keeps what is in it.

#### OS_VM &03: Decommit

*Gives the memory back, keeping the addresses.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint64 | the address |
| On entry | R2 (X2) | size | how many bytes |

What was in it is gone: committing it again gives zeroed pages.

#### OS_VM &04: Protect

*Says what may be done with committed memory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint64 | the address |
| On entry | R2 (X2) | size | how many bytes |
| On entry | R3 (X3) | bits32 | 1 read, 2 write, 4 execute; 0 for none |

For a RISC OS program writable and executable at once is refused (&4E5), so a program that makes code writes it, then protects it executable; the kernel makes the caches agree as it does so, which is why OS_SynchroniseCodeAreas is not needed for it.  A POSIX program (one started through a dynamic loader, PT_INTERP, or a subsystem's), and its forks, may have it, as Linux lets any process map PROT_WRITE \| PROT_EXEC (JavaScript JITs: Bun, Firefox; c.vm wx_allowed, 24/11/2026); such a program keeps its instruction cache right itself, as on Linux.  Commit and MapFile follow the same rule.

#### OS_VM &05: Query

*What is at an address.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint64 | the address |
| On exit | R0 (X0) | uint32 | 0 free, 1 reserved, 2 committed |
| On exit | R2 (X2) | uint64 | where the run it is in starts |
| On exit | R3 (X3) | size | how long that run is |
| On exit | R4 (X4) | bits32 | its protection, for a committed run |
| On exit | R5 (X5) | bits32 | what is behind it: 1 an object's pages (MapFile), 2 shared |

The run is the longest one around R1 that is all the same, so walking a task's address space is Query, then Query at R2 + R3. R5 is 0 for memory of the task's own; with bit 0 the run is a file's pages, private unless bit 1 is set (added 19/11/2026: the ELF loader maps an interpreter so, Doc.Plans.UnixEnv 1.2 b).

#### OS_VM &06: MapFile

*An object's pages at an address (mmap of a file).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint64 | the address wanted, or 0 for anywhere |
| On entry | R2 (X2) | size | how many bytes |
| On entry | R3 (X3) | bits32 | what may be done with it: 1 read, 2 write, 4 execute |
| On entry | R4 (X4) | uint32 | a descriptor open on the file |
| On entry | R5 (X5) | uint64 | where in the file to start, a whole number of pages |
| On entry | R6 (X6) | bits32 | 1: it must be at R1; 2: shared rather than private; 4: its pages now |
| On exit | R0 (X0) | uint64 | where it is |

The descriptor must be open for reading, and for a shared mapping that may be written, for reading and writing and not appending (&492, EACCES), as POSIX's mmap says. The addresses are taken and given the object's pages in one, so this is Reserve and Commit together.  A page of the object is read when something first wants it and is kept while anything has the object, so two tasks mapping one file see the same memory (Doc.Kernel.Architecture, "Storage"). Shared: writes go to the object, and everything else that has it mapped sees them; the pages go back to the disc at Sync, and when nothing has the object any more.  Private: the pages are borrowed for reading, and the first write gives this task a copy of the page, leaving the object as it was, which is what a program's data and a library's relocated parts want. A file that is being read and written through a descriptor at the same time stays right: the reads and writes go through the pages as well, so a program cannot see one thing through a mapping and another through a descriptor. Past the end of the file reads as zeros, as POSIX says for the rest of a partial last page, and is never written back; a page wholly past the end is not there, and touching it is SIGBUS. /dev/zero mapped private is not a file's pages but memory of the task's own, zeroed, as Reserve and Commit give it (Linux's anonymous memory); with no access it stays reserved. Bit 2 (Linux's MAP_POPULATE; added 19/11/2026) gives the range its pages before returning, as touching each would: the object's are read and lent, a private mapping that may be written is given its own copies, and pages wholly past the end are left alone.  musl's loader asks it for every segment of a library that is not code, because the kernel reads and writes a program's data from a SWI at times it may not wait for a disc (Doc.Plans.UnixEnv 1.2 c); without it a mapping is filled as it is touched.

#### OS_VM &07: Sync

*Writes a shared mapping's changes back.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint64 | the address |
| On entry | R2 (X2) | size | how many bytes |

Private mappings have nothing to write back, and are passed over.

#### OS_VM &08: MapShared

*Maps a file's pages for privileged code (c.vmshared).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | a descriptor of the calling task, open for reading |
| On entry | R2 (X2) | uint64 | the offset in its file |
| On entry | R3 (X3) | size | how many bytes, all inside the file as it is now |
| On exit | R0 (X0) | uint64 | the address of byte R2 |
| On exit | R1 (X1) | uint64 | a handle, for UnmapShared |

From privileged code only (a module; from a program: &4E0).  The pages are the page cache's, each held, and the file is held; they are mapped read-write at EL1 only in the kernel's half (h.memmap, &FFFF_FC00_0000_0000), the same in every address space, until UnmapShared, whatever becomes of the task.  For the Wimp's surfaces (Wimp_Extend 65, ImportBuffer: Doc.Plans.Wayland).

#### OS_VM &09: UnmapShared

*Undoes a MapShared.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint64 | the handle |

From privileged code only.  Unmapped on every CPU; the pages and the file let go.

#### OS_VM &0A: Prefetch

*Start-up prefetch: records the pages a start touches, and reads them back next time.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | uint32 | 0 Record, 1 Collect, 2 Replay |
| On entry | R2 (X2) | any | Record: a task id (the caller's or its parent's); Collect: the tag; Replay: the trace |
| On entry | R3 (X3) | any | Record: how long, in centiseconds (at most 120 s); Collect: a buffer, or 0 to ask; Replay: the trace's size |
| On entry | R4 (X4) | size | Collect: the buffer's size |
| On exit | R0 (X0) | uint64 | Record: the recording's tag; Collect: the bytes the trace takes; Replay: files read |
| On exit | R1 (X1) | uint32 | Replay: files passed over |
| On exit | R2 (X2) | uint32 | Replay: KB read from the disc |
| On exit | R3 (X3) | uint32 | Replay: KB that were in memory already |

RiscOS-64's own (h.prefetch, c.prefetch).  Record watches a task and every task it makes from then on; up to four recordings at once, a fifth ends the oldest.  Collect ends the recording and gives the trace ("RPF1", OS_VM 10's own format), nothing written if it does not fit.  Replay reads a trace into the page cache, passing over any file whose size or stamp has changed, and puts the files on the kept list.  The trace is only ever a hint.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osvm.

### OS_Descriptor (SWI &87)

*A task's file descriptors: read, write, seek, close and duplicate.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotProgram (&4C3): "OS_Descriptor is for programs".

RiscOS-64's own (Doc.Interface.Programs, "Files and I/O").  POSIX's front end on the VFS, beside FileSwitch, which is RISC OS's: both reach the one VFS, so a file written through one is read through the other.  A descriptor is a small number in a table of the task's own, and the lowest free one is always given out.  0, 1 and 2 are the terminal when a task starts. A task may have as many open as its soft RLIMIT_NOFILE (OS_Process &11): 1024 at first, as Linux's; the table grows as it fills.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4C0 | BadDescriptor | EBADF | There is no descriptor &lt;n&gt; |
| &490 | BadOffset | EINVAL | That position is before the start of the file |
| &491 | TooLarge | EFBIG | A file is at most 2^63 bytes |
| &493 | NotWritable | EINVAL | That descriptor is not open for writing |
| &494 | NoSync | EINVAL | That descriptor has nothing to write back |
| &4C1 | NoDescriptors | EBADF | This task has no descriptors |
| &4C2 | TooMany | EMFILE | This task has as many descriptors open as it may |
| &4DC | Locked | EAGAIN | Part of that file is locked by another task |
| &4DD | BadLock | EINVAL | Only a file's bytes can be locked |
| &4DE | LockMode | EBADF | That descriptor is not open for that lock |
| &4C3 | NotProgram | EPERM | OS_Descriptor is for programs |
| &4C4 | NoSeek | ESPIPE | Only a file can be seeked |
| &4C5 | BadReason | EINVAL | Bad OS_Descriptor call |
| &4C6 | PipeEmpty | EAGAIN | There is nothing to read yet |
| &4C7 | PipeNoReader | EPIPE | Nothing is reading that pipe |
| &4C8 | PipeFull | EAGAIN | There is no room in that pipe yet |
| &184 | NoSpace | ENOMEM | Not enough memory for a pipe |
| &4C9 | NotQueue | EINVAL | That is not an event queue |
| &4CA | InQueue | EEXIST | That descriptor is in the queue already |
| &4CB | NotInQueue | ENOENT | That descriptor is not in the queue |
| &4CC | QueueFull | ENOSPC | That event queue holds as many descriptors as it may |
| &4CD | ReadOnly | EINVAL | That descriptor is only read |
| &4CE | NotTimer | EINVAL | That is not a timer |
| &4CF | NotTerminal | ENOTTY | That is not a terminal |
| &4EA | Reserved | EBUSY | That descriptor is being opened |
| &4D0 | EventFull | EAGAIN | There is no room in that counter yet |
| &4D1 | EventValue | EINVAL | An event counter is not added to by &FFFFFFFFFFFFFFFF |
| &4D2 | NoTerminal | ENOSPC | No room for another terminal |
| &4D3 | DirSmall | EINVAL | The buffer is too small for the next entry |
| &4D6 | SourceThere | EEXIST | Another source answers for those descriptors |
| &4D7 | SourceFull | ENOSPC | No room for another source of descriptors |
| &4DA | SourceNotThere | ENOENT | No source answers for that descriptor |
| &4DF | NotPriv | EPERM | OS_Descriptor 20, 21, 27 and 31 are for modules, not programs |
| &4EC | NotSource | ENOTSOCK | That descriptor is not a module's handle |
| &4ED | IsSource | EINVAL | That descriptor is a module's handle |
| &4EE | SourceClosed | EBADF | That descriptor's handle has been closed |
| &4AE | NotHanded | ESRCH | That task's output is not the console's |
| &4AF | NotClaimable | ENXIO | That terminal has not been handed over, or has been claimed |
| &49E | NoTTY | ENXIO | This task has no terminal |
| &49F | TermNotYours | EPERM | That terminal is another session's, or this task cannot take it |
| &46C | NotForeground | EIO | Only the foreground reads the keyboard |
| &459 | Interrupted | EINTR | Interrupted |
| &521 | WatchNotQueue | EINVAL | That is not a watch queue |
| &522 | WatchNone | EINVAL | There is no such watch |
| &523 | WatchExists | EEXIST | That object is watched by that queue already |
| &524 | WatchesFull | ENOSPC | That queue has as many watches as it may |
| &525 | WatchSmall | EINVAL | The buffer is too small for the next event |
| &526 | WatchMask | EINVAL | Nothing to watch for |
| &567 | RingBadRequest | EINVAL | Bad ring request |
| &568 | RingBusy | EBUSY | That ring has as many requests as it can complete |
| &569 | RingBad | EFAULT | The ring's memory cannot be read and written |
| &56A | RingCancelled | ECANCELED | Cancelled |
| &56B | RingRunning | EALREADY | That request is running |
| &56C | RingNoRequest | ENOENT | There is no such request |
| &56D | RingTimedOut | ETIMEDOUT | Timed out |
| &56E | BlockAlign | EINVAL | A block device is read and written in whole sectors |
| &56F | BlockMounted | EBUSY | Something is mounted on that device |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Read | SAFE | on | Reads from a descriptor. |
| &01 | Write | SAFE | on | Writes to a descriptor. |
| &02 | Seek | SAFE | on | Moves where the next read or write starts. |
| &03 | Close | SAFE | on | Closes a descriptor. |
| &04 | Duplicate | SAFE | on | Another descriptor on the same open file (dup, dup2, F_DUPFD). |
| &05 | Control | SAFE | on | Reads and sets a descriptor's own flags, and record locks (fcntl). |
| &06 | Stat | SAFE | on | Describes what a descriptor is on (fstat). |
| &07 | Truncate | SAFE | on | Sets a file's size (ftruncate). |
| &08 | IsTerminal | SAFE | on | Whether a descriptor is the terminal (isatty). |
| &09 | Pipe | SAFE | on | Makes a pipe: two descriptors with a buffer between them. |
| &0A | PollCreate | SAFE | on | Makes an event queue, for waiting on many at once. |
| &0B | PollControl | SAFE | on | Adds, changes or removes a descriptor in a queue. |
| &0C | PollWait | SAFE | on | Waits for one of a queue's descriptors to be ready. |
| &0D | TimerCreate | SAFE | on | A timer read through a descriptor (timerfd). |
| &0E | TimerSet | SAFE | on | Arms or disarms a timer descriptor. |
| &0F | SignalCreate | SAFE | on | Signals read through a descriptor (signalfd). |
| &10 | TerminalControl | SAFE | on | Reads and sets the terminal's modes and window. |
| &12 | PtyCreate | SAFE | on | A terminal of its own, with a program on one end (openpty). |
| &11 | EventCreate | SAFE | on | A counter read and written through a descriptor (eventfd). |
| &14 | Source | SAFE | on | A module's handles, which programs may hold as descriptors (for modules). |
| &15 | Changed | SAFE | on | A source's descriptor may be ready: every waiting queue looks again (for modules). |
| &19 | Attach | SAFE | on | A module's handle as the lowest free descriptor. |
| &1A | Handle | SAFE | on | Which module's handle a descriptor is. |
| &1B | Detach | SAFE | on | A module has closed a handle itself (for modules). |
| &1C | Poll | SAFE | on | Waits on a set of descriptors without a queue of its own (poll, select). |
| &1D | ClaimTerminal | SAFE | on | The far end of a terminal a program family was handed to (RiscOS-64's own). |
| &1E | PtyNumber | SAFE | on | Which pseudo-terminal a descriptor is an end of (TIOCGPTN). |
| &1F | DeviceName | SAFE | on | A name under /dev a module answers for (for modules; RiscOS-64's own). |
| &13 | ReadDirectory | SAFE | on | Reads a directory's entries (getdents64). |
| &16 | ReadAt | SAFE | on | Reads from a file at a position, leaving where the next read starts (pread). |
| &17 | WriteAt | SAFE | on | Writes to a file at a position, leaving where the next write starts (pwrite). |
| &18 | Sync | SAFE | on | Puts what has been written to a file on its disc (fsync, fdatasync, sync). |
| &20 | TimerRead | SAFE | on | What is left of a timer descriptor's time (timerfd_gettime). |
| &21 | SignalChange | SAFE | on | Changes the signals a signal descriptor reads (signalfd on one). |
| &22 | PidOpen | SAFE | on | A descriptor on a task (pidfd_open): readable once it has ended. |
| &23 | GetFrom | SAFE | on | A copy of another task's descriptor (pidfd_getfd). |
| &24 | WatchCreate | SAFE | on | A queue of changes to watched files and directories (inotify_init1). |
| &25 | Watch | SAFE | on | Watches a name, or changes its watch (inotify_add_watch). |
| &26 | Unwatch | SAFE | on | Takes a watch off (inotify_rm_watch). |
| &27 | WatchPending | SAFE | on | How many bytes a read of a watch queue would give (FIONREAD). |
| &28 | RingCreate | SAFE | on | A ring of asynchronous requests, in the program's own memory (io_uring's layout). |
| &29 | RingEnter | SAFE | on | Hands the kernel a ring's queued entries, and waits for completions if asked. |
| &2A | BlockOpen | SAFE | on | A block device as a descriptor, for an administrator. |
| &2B | DeviceSources | SAFE | on | The sources of descriptors with a name under /dev (RiscOS-64's own). |

#### OS_Descriptor &00: Read

*Reads from a descriptor.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | where the bytes go |
| On entry | R3 (X3) | size | how many at most |
| On exit | R0 (X0) | size | how many were read; 0 at the end of the file |

A descriptor on a module's handle (reason &19) is read by the module's rw routine (reason &14's R7), as its SWI would; a source without one gives &4ED with R1 the handle and R2 the source, for the caller to use the module's SWIs.

#### OS_Descriptor &01: Write

*Writes to a descriptor.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | the bytes |
| On entry | R3 (X3) | size | how many |
| On exit | R0 (X0) | size | how many were written |

#### OS_Descriptor &02: Seek

*Moves where the next read or write starts.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | int64 | where |
| On entry | R3 (X3) | uint32 | from: 0 the start, 1 where it is, 2 the end |
| On exit | R0 (X0) | uint64 | where it is now |

A position before the start of the file is refused (&490), as POSIX's lseek refuses it with EINVAL.

#### OS_Descriptor &03: Close

*Closes a descriptor.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the descriptor |

#### OS_Descriptor &04: Duplicate

*Another descriptor on the same open file (dup, dup2, F_DUPFD).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | int64 | the one to make it, or -1 for the lowest free |
| On entry | R3 (X3) | uint32 | for R2 = -1, the lowest it may be (F_DUPFD); below the soft limit (&4C5) |
| On exit | R0 (X0) | uint32 | the one made |

They share where the next read or write starts, as POSIX says.

#### OS_Descriptor &05: Control

*Reads and sets a descriptor's own flags, and record locks (fcntl).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | uint32 | 0 read close-on-exec, 1 set it from R3, 2 read how it was opened, 3 GetLock (F_GETLK), 4 SetLock (F_SETLK), 5 SetLockWait (F_SETLKW), 6 set O_APPEND &400 and O_NONBLOCK &800 from R3 (F_SETFL), 7 Flock (flock) |
| On entry | R3 (X3) | bits32 | for R2 = 1 and 6; for 3 to 5, a pointer to a struct flock; for 7 LOCK_SH 1, LOCK_EX 2 or LOCK_UN 8, with LOCK_NB 4 not to wait (&4DC, EAGAIN) |
| On exit | R0 (X0) | bits32 | what was asked for |
| On exit | R1 (X1) | uint32 | for R2 = 2, what it is on: 1 a file, 2 a terminal, 3 a pipe, 4 an event queue, 5 a timer, 6 signals, 7 an event counter, 8 a terminal's far end, 9 a device, 10 a message queue, 11 a socket pair's end, 12 a module's handle |
| On exit | R2 (X2) | uint32 | for R2 = 2 on a timer, the clock it was made on |

Record locks are POSIX's, advisory: a struct flock as Linux lays it out (32 bytes: +0 l_type, F_RDLCK 0, F_WRLCK 1, F_UNLCK 2; +2 l_whence; +8 l_start; +16 l_len, 0 to the end; +24 l_pid).  A task setting one over its own replaces them in that range; another task's in the way gives &4DC, or for SetLockWait a wait that a signal ends.  GetLock fills the block with the first lock in the way, or l_type F_UNLCK.  A task's locks on a file go when it closes any descriptor on it, and when it ends.

#### OS_Descriptor &06: Stat

*Describes what a descriptor is on (fstat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | a block of 128 bytes, as OS_Path 1 fills it |

A descriptor on a file or a directory gives what OS_Path 1 gives for its name, so fstat and stat agree.  One on anything else gives its kind in the mode, 1 link and the size 0: S_IFCHR for the terminal, S_IFIFO for a pipe, an event queue, a timer, signals and an event counter; S_IFSOCK for a module's handle.

#### OS_Descriptor &07: Truncate

*Sets a file's size (ftruncate).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | size | the size |

The descriptor must be open for writing (&493, EINVAL, as POSIX's ftruncate gives it).

#### OS_Descriptor &08: IsTerminal

*Whether a descriptor is the terminal (isatty).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On exit | R0 (X0) | bool | 1 if it is |

#### OS_Descriptor &09: Pipe

*Makes a pipe: two descriptors with a buffer between them.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | pointer | two 32-bit words: the reading end, then the writing end |
| On entry | R2 (X2) | bits32 | O_NONBLOCK &800 and O_CLOEXEC &80000, for both ends |

A read waits while the pipe is empty and something still holds the writing end, and gives nothing once nothing does.  A write waits while it is full, and once nothing holds the reading end the writer is sent SIGPIPE and the call gives EPIPE.  Both waits end if the task is stopped, a signal comes, or the thread is cancelled.  With O_NONBLOCK neither waits.

#### OS_Descriptor &0A: PollCreate

*Makes an event queue, for waiting on many at once.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | bits32 | O_CLOEXEC &80000 |
| On exit | R0 (X0) | uint32 | its descriptor |

#### OS_Descriptor &0B: PollControl

*Adds, changes or removes a descriptor in a queue.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | uint32 | the queue's descriptor |
| On entry | R2 (X2) | uint32 | 0 add, 1 change, 2 remove, 3 add many |
| On entry | R3 (X3) | uint32 | the descriptor to wait on; for R2 = 3, a pointer to the records |
| On entry | R4 (X4) | bits32 | what to wait for: EPOLLIN 1, EPOLLOUT 4; for R2 = 3, how many records |
| On entry | R5 (X5) | uint64 | the task's own value, given back with its events |
| On exit | R0 (X0) | uint32 | for R2 = 3, how many were added |

A queue holds as many as its maker's hard RLIMIT_NOFILE when it was made (&4CC past it), growing as it fills.  Add many takes 16-byte records laid out as reason 12 gives events (+0 what to wait for, +4 the descriptor, +8 the value), so that poll and select of a large set are one call; a record whose descriptor is not open, or is in the queue already, has its +0 set to EPOLLNVAL &20 and is passed over.

#### OS_Descriptor &0C: PollWait

*Waits for one of a queue's descriptors to be ready.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | uint32 | the queue's descriptor |
| On entry | R2 (X2) | pointer | where the events go, 16 bytes each: what it is ready for, the descriptor, the value |
| On entry | R3 (X3) | uint32 | how many at most |
| On entry | R4 (X4) | int64 | the most nanoseconds to wait; 0 to ask what is ready now, -1 for as long as it takes |
| On exit | R0 (X0) | uint32 | how many events were put there; 0 if the time ran out |

What a descriptor is ready for is EPOLLIN 1, EPOLLOUT 4, EPOLLERR 8, EPOLLHUP &10 and EPOLLNVAL &20; the last three come whether asked for or not. A file is always ready both ways; a pipe when it has something to read or room to write, and its reading end hears EPOLLHUP once nothing holds the writing end; the terminal when a key is waiting or Escape has been pressed.  A source's descriptor (reason 20) is ready as its module says, and EPOLLNVAL once the module has closed it, as Linux's poll reports a closed descriptor. A cancellation point.

#### OS_Descriptor &0D: TimerCreate

*A timer read through a descriptor (timerfd).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | uint32 | the clock: 0, 1 or 7 |
| On entry | R2 (X2) | bits32 | O_NONBLOCK &800 and O_CLOEXEC &80000 |
| On exit | R0 (X0) | uint32 | its descriptor |

It is ready to read once it has gone off, and reading gives how many times it did since it was last read, as eight bytes; so one wait (reason 12) covers timers as well as everything else.

#### OS_Descriptor &0E: TimerSet

*Arms or disarms a timer descriptor.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | int64 | when it first goes off, in nanoseconds from now, or 0 to disarm it |
| On entry | R3 (X3) | int64 | the interval after that, or 0 for once |

#### OS_Descriptor &0F: SignalCreate

*Signals read through a descriptor (signalfd).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | bits64 | the signals it takes |
| On entry | R2 (X2) | bits32 | O_NONBLOCK &800 and O_CLOEXEC &80000 |
| On exit | R0 (X0) | uint32 | its descriptor |

It is ready to read once one of them is waiting, and reading takes one and gives its 128-byte siginfo_t, as OS_Signal 4 does. The signals are normally blocked, as they are for OS_Signal 4.

#### OS_Descriptor &10: TerminalControl

*Reads and sets the terminal's modes and window.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | uint32 | the descriptor, which must be the terminal |
| On entry | R2 (X2) | uint32 | 0 read the modes, 1 set them, 2 read the window, 3 set it; 4 GetGroup (TIOCGPGRP), 5 SetGroup (TIOCSPGRP), 6 TakeControlling (TIOCSCTTY), 7 GiveUpControlling (TIOCNOTTY), 8 GetSession (TIOCGSID) |
| On entry | R3 (X3) | pointer | a struct termios (36 bytes) or a struct winsize (8 bytes); for 5 the group, for 6 TIOCSCTTY's argument |
| On exit | R0 (X0) | uint32 | for 4 the foreground group, for 8 the session |

Reasons 4 to 8 (added 20/11/2026) are Linux's job control on a pseudo-terminal: a session's leader takes one as its controlling terminal (6, or opening /dev/pts/&lt;n&gt; without O_NOCTTY when it has none), and only that session's tasks may then read or set its foreground group (&4CF, ENOTTY, for any other; &49F, EPERM, for a group not in the session or a terminal another session has).  A background task reading its controlling terminal is sent SIGTTIN, writing it with TOSTOP set or setting its modes or group SIGTTOU, unless it ignores or blocks the signal (then a read is &46C, EIO, and the rest go ahead); an orphaned group gets &46C.  When the leader ends, or gives the terminal up (7), the foreground group is sent SIGHUP and SIGCONT.  All of this is for a pty made by /dev/ptmx only: on the console and a task window's terminal (PtyCreate, OS_Terminal 16) 4 and 5 are OS_Process 10's, 6 and 7 do nothing, 8 is &4CF, and nothing is ever stopped by SIGTTIN or SIGTTOU, exactly as before 20/11/2026. The blocks are POSIX's, as Linux lays them out, so a program's tcgetattr and tcsetattr are these and nothing is translated.  The kernel passes the block to the terminal's driver without looking into it (Sources.Utilities.Terminal); the kernel's own terminal, before a driver registers, says what it does and refuses changes.

#### OS_Descriptor &12: PtyCreate

*A terminal of its own, with a program on one end (openpty).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &12 |
| On entry | R1 (X1) | pointer | two 32-bit words: the far end, then the terminal |
| On entry | R2 (X2) | bits32 | O_NONBLOCK &800 and O_CLOEXEC &80000, for both |
| On exit | R0 (X0) | uint32 | the terminal's id |

A pseudo-terminal is a terminal in every way that matters: the same driver makes it, so it has the same line discipline, echo, modes and control characters as the console, and a program given the terminal end as its standard input and output cannot tell the difference.  isatty is true of it, tcgetattr and tcsetattr work, and Escape at it is SIGINT for its own foreground group. The far end is read for what the program printed and written for what has been typed; reason 16 on it sets that terminal's modes and window, and setting the window sends SIGWINCH to the terminal's foreground group.  It is what a task window is built on (Desktop.TaskWindow). What the terminal end writes reaches the far end as written, whatever its c_oflag: the window does the output processing.  A pty made by opening /dev/ptmx instead has Linux's: OPOST and ONLCR done by the kernel, VINTR ^C, and the signal characters acted on as the far end writes them once a session has it as its controlling terminal.

#### OS_Descriptor &11: EventCreate

*A counter read and written through a descriptor (eventfd).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | uint64 | what it starts at |
| On entry | R2 (X2) | bits32 | EFD_SEMAPHORE 1, O_NONBLOCK &800 and O_CLOEXEC &80000 |
| On exit | R0 (X0) | uint32 | its descriptor |

Eight bytes either way, laid out as Linux's eventfd has them.  A write adds to the count; a read takes the whole count, or one of it with EFD_SEMAPHORE, and sets it back.  It is ready to read once the count is not 0, and ready to write while there is room, so one wait (reason 12) covers a task waking its own threads as well. A read waits while the count is 0 and a write while there is no room; with O_NONBLOCK neither waits.  Both waits end if the task is stopped, a signal comes, or the thread is cancelled.

#### OS_Descriptor &14: Source

*A module's handles, which programs may hold as descriptors (for modules).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On entry | R1 (X1) | uint32 | 0 to register; or a source, with R3 = 0, to withdraw it |
| On entry | R2 (X2) | uint32 | how many handles: 0 to R2 - 1 |
| On entry | R3 (X3) | pointer | uint32_t ready(unsigned handle, void *workspace): what the handle is ready for now (as reason 12 gives them; EPOLLNVAL &20 if it is not open) |
| On entry | R4 (X4) | pointer | the workspace both routines are called with |
| On entry | R5 (X5) | pointer | void release(unsigned handle, void *workspace): close the handle, its last descriptor having closed |
| On entry | R6 (X6) | uint32 | the module's SWI chunk, which names the source |
| On entry | R7 (X7) | pointer | 0, or const os_error_t *rw(unsigned handle, bool write, void *buffer, uint64_t length, uint64_t *done, void *workspace): Read and Write of a descriptor on a handle, as the module's own SWI would |
| On exit | R0 (X0) | uint32 | the source: the chunk |

A program attaches a handle as the lowest free descriptor of its own (reason &19), so that a socket is a descriptor like any other: poll, select and epoll wait on it beside the rest, and dup, fork and close-on-exec work on it.  The handle numbers and the module's own SWIs are unchanged.  Both routines are called with no kernel lock held, so they may take the module's own; ready must not wait.  A module withdraws its source at finalisation: every descriptor on its handles is then EBADF (&4EE) and EPOLLNVAL, and nothing is released.  The Internet module's sockets are source &41200.

#### OS_Descriptor &15: Changed

*A source's descriptor may be ready: every waiting queue looks again (for modules).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |

Called by the module whenever something changes what one of its descriptors is ready for (data arrived or was sent, a connection made or ended, a close), from the thread that made the change. Waiters are level-triggered and look at every descriptor they hold, so one call a change is enough and a spare one is harmless.

#### OS_Descriptor &19: Attach

*A module's handle as the lowest free descriptor.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &19 |
| On entry | R1 (X1) | uint32 | the source (reason &14) |
| On entry | R2 (X2) | uint32 | the handle |
| On entry | R3 (X3) | bits32 | O_NONBLOCK &800 and O_CLOEXEC &80000 |
| On exit | R0 (X0) | uint32 | the descriptor |

A handle that is not open is refused (&4EE); with no descriptor free, &4C2, and the caller still has the handle to close.  When the last descriptor on it closes, the source's release routine closes the handle.

#### OS_Descriptor &1A: Handle

*Which module's handle a descriptor is.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1A |
| On entry | R1 (X1) | uint32 | the descriptor |
| On exit | R0 (X0) | uint32 | the source |
| On exit | R1 (X1) | uint32 | the handle |
| On exit | R2 (X2) | bits32 | how it was opened: O_NONBLOCK &800 |

&4EC (ENOTSOCK) if it is not a module's handle, &4EE once the module has closed the handle underneath it.

#### OS_Descriptor &1B: Detach

*A module has closed a handle itself (for modules).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1B |
| On entry | R1 (X1) | uint32 | the source |
| On entry | R2 (X2) | uint32 | the handle |

Every descriptor on it is EBADF (&4EE) and EPOLLNVAL from now on, so that the handle, given out again, is never reached through them; nothing is released.

#### OS_Descriptor &1C: Poll

*Waits on a set of descriptors without a queue of its own (poll, select).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1C |
| On entry | R1 (X1) | pointer | the records, 16 bytes each: +0 what to wait for (EPOLLIN 1, EPOLLOUT 4), +4 the descriptor (negative: passed over), +8 the caller's |
| On entry | R2 (X2) | uint32 | how many, at most the soft RLIMIT_NOFILE (&4C5) |
| On entry | R3 (X3) | int64 | the most nanoseconds to wait; 0 to look, -1 for as long as it takes |
| On exit | R0 (X0) | uint32 | how many records have something |

Each record's +0 comes back as what its descriptor is ready for (as reason 12 gives them; 0 for nothing).  A descriptor that is not open is EPOLLNVAL &20 and ends the call at once.  The same descriptor twice is waited on once and both records hear.  No descriptor is taken, so it works with every one below the limit open, as Linux's poll does.  A cancellation point.

#### OS_Descriptor &1D: ClaimTerminal

*The far end of a terminal a program family was handed to (RiscOS-64's own).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1D |
| On entry | R1 (X1) | uint32 | the terminal, as OS_Terminal 16 gave it |
| On entry | R2 (X2) | bits32 | O_NONBLOCK &800 and O_CLOEXEC &80000 |
| On exit | R0 (X0) | uint32 | a descriptor for the far end, as PtyCreate's first word |

Once only: the first claim takes it, and a later one, or one for a terminal that was never handed over, is &4AF.  Until it is claimed what the family prints waits in the terminal, the writers waiting for room as they do for a window that has not read yet.  It is how a task window shows a program the desktop started that writes text (Andy's ruling, 17/11/2026; Desktop.TaskWindow -terminal, Doc.Interface.Desktop).

#### OS_Descriptor &1E: PtyNumber

*Which pseudo-terminal a descriptor is an end of (TIOCGPTN).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1E |
| On entry | R1 (X1) | uint32 | a descriptor on either end of a pseudo-terminal |
| On exit | R0 (X0) | uint32 | its number n: its terminal end is /dev/pts/n |

/dev/ptmx opens a new pseudo-terminal's far end alone, as reason 18's first word, and /dev/pts/n opens the terminal end, once or many times; the terminal end goes when the last open file on it does, and with the far end if nobody ever opened it (Doc.Plans. UnixEnv 5.1).  &4CF if it is not a pseudo-terminal's.

#### OS_Descriptor &1F: DeviceName

*A name under /dev a module answers for (for modules; RiscOS-64's own).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1F |
| On entry | R1 (X1) | uint32 | the source (reason &14), registered first |
| On entry | R2 (X2) | pointer | the name from /dev: "leaf" or "directory/leaf", such as "dri/renderD128" |
| On entry | R3 (X3) | pointer | const os_error_t *open(unsigned flags, void *workspace, unsigned *handle): a new handle for an open() of the name (flags as OS_Path's Open); 0 to withdraw the name |
| On entry | R4 (X4) | pointer | the workspace open is called with |
| On entry | R5 (X5) | uint32 | the device number stat gives, as Linux's makedev encodes it (226:128 for a DRM render node) |

OS_Path's Open of the name asks the routine for a handle and gives it to the program as a descriptor, as Attach (&19) does, so the descriptor is the module's like any other of its handles: ioctl and mmap go to the module, and its release routine closes the handle at the last close.  Stat of the name says a character device, 0666.  The names go with the source.  The V3D module's /dev/dri/renderD128 (Doc.Plans.GPU, "DRM device for Mesa") is the first.  At most 8 names.

#### OS_Descriptor &13: ReadDirectory

*Reads a directory's entries (getdents64).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &13 |
| On entry | R1 (X1) | uint32 | a descriptor open on a directory (OS_Path 0 or 6 with O_DIRECTORY) |
| On entry | R2 (X2) | pointer | where the entries go |
| On entry | R3 (X3) | size | the buffer's size |
| On exit | R0 (X0) | size | how many bytes were put there; 0 at the end |

Linux's struct linux_dirent64, so a C library's readdir takes the entries as they are: +0 d_ino (8 bytes), +8 d_off (8), +16 d_reclen (2), +18 d_type (DT_DIR 4, DT_REG 8, DT_LNK 10, otherwise 0), +19 the name and a 0, each record padded to a multiple of 8 bytes.  As many whole entries as fit are given, from where the descriptor is; a buffer too small for even one is &4D3. Where the descriptor is, is the format driver's index of the next entry, which d_off gives back, so a Seek to a d_off (seekdir) or to 0 (rewinddir) starts there.  The VFS's entries carry no inode number, so d_ino is the entry's index plus one: not 0, and different for each entry of a directory.  There are no "." and ".." entries: a RISC OS directory has none.

#### OS_Descriptor &16: ReadAt

*Reads from a file at a position, leaving where the next read starts (pread).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &16 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | where the bytes go |
| On entry | R3 (X3) | size | how many at most |
| On entry | R4 (X4) | int64 | the position: not below 0 (&490) |
| On exit | R0 (X0) | size | how many were read; 0 at the end of the file |

Only a file (or a device of /dev's) has positions: anything else is &4C4 (ESPIPE).  Threads reading and writing one descriptor at positions of their own do not disturb each other, as Seek and Read would.

#### OS_Descriptor &17: WriteAt

*Writes to a file at a position, leaving where the next write starts (pwrite).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &17 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | the bytes |
| On entry | R3 (X3) | size | how many |
| On entry | R4 (X4) | int64 | the position: not below 0 (&490); with the length, at most 2^63 (&491) |
| On exit | R0 (X0) | size | how many were written |

Opened with O_APPEND, the bytes go at the end, as Linux's do.

#### OS_Descriptor &18: Sync

*Puts what has been written to a file on its disc (fsync, fdatasync, sync).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R1 (X1) | int64 | the descriptor, or -1 for every disc's cache (sync) |

A mapping's changed pages, then what the disc's cache holds back, are written before it returns; an error a deferred write met is given here.  Only a file has anything to write back (&494, EINVAL, as Linux gives for a pipe or a socket).

#### OS_Descriptor &20: TimerRead

*What is left of a timer descriptor's time (timerfd_gettime).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &20 |
| On entry | R1 (X1) | int64 | the descriptor |
| On exit | R2 (X2) | uint64 | nanoseconds until it next expires, 0 if disarmed |
| On exit | R3 (X3) | uint64 | its interval in nanoseconds, 0 for one shot |

#### OS_Descriptor &21: SignalChange

*Changes the signals a signal descriptor reads (signalfd on one).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &21 |
| On entry | R1 (X1) | int64 | the descriptor |
| On entry | R2 (X2) | bits64 | the signals; SIGKILL and SIGSTOP are left out |

#### OS_Descriptor &22: PidOpen

*A descriptor on a task (pidfd_open): readable once it has ended.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &22 |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R2 (X2) | bits32 | O_NONBLOCK, or 0 |
| On exit | R0 (X0) | int64 | the descriptor, close-on-exec |

Control (5) with R2 2 gives its kind, 15, and the task in R2. Reading one is BadReason (EINVAL).  NoTask (&455, ESRCH) if the task is not there.

#### OS_Descriptor &23: GetFrom

*A copy of another task's descriptor (pidfd_getfd).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &23 |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R2 (X2) | int64 | its descriptor |
| On exit | R0 (X0) | int64 | the caller's new descriptor, close-on-exec |

Allowed as ptrace would be: root, or the same user throughout (ProcNotPermitted, EPERM).

#### OS_Descriptor &24: WatchCreate

*A queue of changes to watched files and directories (inotify_init1).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &24 |
| On entry | R1 (X1) | bits32 | O_NONBLOCK (IN_NONBLOCK) and O_CLOEXEC (IN_CLOEXEC), or 0 |
| On exit | R0 (X0) | int64 | the descriptor |

Linux's inotify (Doc.Plans.WSLStyle, W2), in the VFS core: a watch hears every change made through the VFS, so a RISC OS program's through FileSwitch as well as a POSIX program's.  Read gives whole struct inotify_event records, Linux's: +0 wd, +4 mask, +8 cookie, +12 len (4 bytes each), then len bytes of name, 0-padded to a multiple of 16; a buffer too small for the next is &525.  Read waits for one unless O_NONBLOCK (PipeEmpty, EAGAIN); poll and epoll see it readable while it holds any.  Write is &4CD. Control (5) with R2 2 gives its kind, 16.  At most 16384 events wait; past that one IN_Q_OVERFLOW (&4000, wd -1) says some were lost.  An UpCall 3 (UpCall_ModifyingFile) for a change the VFS did not see is heard too; one with no name is IN_Q_OVERFLOW to every queue watching that filing system.

#### OS_Descriptor &25: Watch

*Watches a name, or changes its watch (inotify_add_watch).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &25 |
| On entry | R1 (X1) | int64 | the queue's descriptor (&521 if it is not one) |
| On entry | R2 (X2) | pointer | the name, from the task's current directory or R4's |
| On entry | R3 (X3) | bits32 | Linux's IN_ mask: the events (IN_ALL_EVENTS &FFF) and flags |
| On entry | R4 (X4) | int64 | a directory descriptor for a relative name, or -1 |
| On exit | R0 (X0) | int64 | the watch's number (wd), from 1, never given twice by one queue |

The flags: IN_ONLYDIR, IN_DONT_FOLLOW, IN_EXCL_UNLINK, IN_MASK_CREATE, IN_MASK_ADD, IN_ONESHOT. The caller must be able to read the object (cred, EACCES).  A second watch on one object by one queue changes the first, adding to its mask with IN_MASK_ADD; IN_MASK_CREATE refuses it (&523). No event in the mask is &526.  At most 8192 watches a queue (&524).

#### OS_Descriptor &26: Unwatch

*Takes a watch off (inotify_rm_watch).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &26 |
| On entry | R1 (X1) | int64 | the queue's descriptor |
| On entry | R2 (X2) | int32 | the watch's number |

IN_IGNORED is queued for it.  A number the queue does not have, or no longer has, is &522 (EINVAL).

#### OS_Descriptor &27: WatchPending

*How many bytes a read of a watch queue would give (FIONREAD).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &27 |
| On entry | R1 (X1) | int64 | the queue's descriptor |
| On exit | R0 (X0) | size | the bytes of every event waiting |

#### OS_Descriptor &28: RingCreate

*A ring of asynchronous requests, in the program's own memory (io_uring's layout).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &28 |
| On entry | R1 (X1) | pointer | the ring block, 8-byte aligned, or 0 to ask its size |
| On entry | R2 (X2) | uint32 | entries, rounded up to a power of 2, 1 to 4096 |
| On entry | R3 (X3) | bits32 | O_NONBLOCK: RingEnter never waits; or 0 |
| On entry | R4 (X4) | int64 | an event counter's descriptor (eventfd) counted at each completion, or -1 |
| On exit | R0 (X0) | int64 | the descriptor (R1 0: R1 out the block's size in bytes) |
| On exit | R1 (X1) | size | R1 0 in: the bytes the block needs |

RiscOS-64's own (Doc.Plans.FSFeatures 1, c.ioring).  The block: +0 sq_head (the kernel's), +4 sq_tail (the program's), +8 sq_mask, +12 sq_entries, +16 sq_flags, +20 sq_dropped, +24 cq_head (the program's), +28 cq_tail (the kernel's, a futex word woken at each completion), +32 cq_mask, +36 cq_entries (twice sq_entries), +40 cq_overflow, +44 cq_flags; at +64 the entries, 64 bytes each (Linux's struct io_uring_sqe), then the completions, 16 bytes each (struct io_uring_cqe: user_data, res, flags).  Opcodes, io_uring's: 0 NOP, 1 READV, 2 WRITEV, 3 FSYNC, 6 POLL_ADD, 7 POLL_REMOVE, 14 ASYNC_CANCEL, 22 READ, 23 WRITE (off -1: the descriptor's position); flags IOSQE_IO_DRAIN (2) and IOSQE_IO_LINK (4).  res is bytes, poll events or 0, or minus a RISC OS error number.  The ring is the task's: not given to a fork's child, closed by exec.  Requests run on the kernel's ring workers in the task's address space, many at once. Readable to poll and epoll while completions wait.

#### OS_Descriptor &29: RingEnter

*Hands the kernel a ring's queued entries, and waits for completions if asked.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &29 |
| On entry | R1 (X1) | int64 | the ring's descriptor (&569 if it is not one) |
| On entry | R2 (X2) | uint32 | how many queued entries to take |
| On entry | R3 (X3) | uint32 | with R4 bit 0: wait until this many completions are waiting |
| On entry | R4 (X4) | bits32 | bit 0 wait (IORING_ENTER_GETEVENTS), bit 2 copy the ring's last error block to R6 |
| On entry | R5 (X5) | int64 | the wait's time out in nanoseconds, or -1 for ever |
| On entry | R6 (X6) | pointer | bit 2: a buffer for an error block (256 bytes) |
| On exit | R0 (X0) | uint32 | entries taken |

At most cq_entries requests are outstanding or unread at once, so completions never overflow; none taken is &568 (EBUSY).  Only the ring's own task may enter it.  The wait is interruptible; a time out is &56D.

#### OS_Descriptor &2A: BlockOpen

*A block device as a descriptor, for an administrator.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2A |
| On entry | R1 (X1) | string | the device's name ("SD0", "VirtioBlk0/2") |
| On entry | R2 (X2) | bits32 | O_RDONLY, O_WRONLY or O_RDWR, and O_CLOEXEC |
| On exit | R0 (X0) | int64 | the descriptor |

Read and written in whole sectors at sector positions (&56E otherwise), through the block layer's cache; a read stops at the end of the device.  Writing is refused while anything is mounted on the device or one of its partitions (&56F).  Sync (24) writes back what the cache holds for it.  NotAdministrator (&46F) for anyone else.

#### OS_Descriptor &2B: DeviceSources

*The sources of descriptors with a name under /dev (RiscOS-64's own).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &2B |
| On entry | R1 (X1) | uint32 | the index, from 0 |
| On entry | R2 (X2) | pointer | a buffer for the name ("dri/renderD128"), or 0 |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | int64 | the source (its module's SWI chunk), or -1 past the last |
| On exit | R1 (X1) | uint32 | the next index |

Such a source answers the device convention: its chunk + &E takes the ioctl (R0 0), the map (1), the export (2) and the munmap question (3), and its errors are the chunk plus Linux's errno.  The C library and the WaylandServer find GPUs, V4L2 devices and pads here (Doc.Interface.Programs).  A source with two names comes twice.  (&28 on tpi53d, renumbered at the 13/12/2026 merge: &28 to &2A are the rings and BlockOpen.)

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osdescriptor.

### OS_Path (SWI &88)

*POSIX names on the VFS: opening, describing, making and removing.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotProgram (&4B3): "OS_Path is for programs".

RiscOS-64's own (Doc.Interface.Programs, "Files and I/O").  Names from a root "/", beside RISC OS's names, which are FileSwitch's.  Each mount is a directory of the root, /FSNAME/DiscName, as /RAM/RamDisc0; a filing system whose one disc has no name is /FSNAME alone, as /Resources.  A name that does not start with "/" starts from the task's own current directory. "." is the directory a name has reached and ".." the one it came through, as POSIX says; "/.." is "/".  A name from a directory descriptor cannot go above that directory.  Two names of the root are not discs, as UnixLib has them on 32-bit RISC OS: /tmp leads, as a symbolic link would, to &lt;Wimp$ScrapDir&gt;, and /dev holds null, zero, random and urandom (bytes from the kernel's generator, keyed from HAL_Random; &4BE if it has no key), character devices that are opened and described but not made or removed (&4BD), and shm, which leads to RAM::RamDisc0.$.shm when RAMFS has made it (a disc in memory with links, as Linux's tmpfs; sem_open links), else to /tmp, where shm_open's objects are files.  A mount of either name comes first.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4B0 | NotFound | ENOENT | '&lt;name&gt;' not found |
| &4B1 | NotDirectory | ENOTDIR | That is not a directory |
| &4B2 | BadName | EINVAL | Not a name this kernel knows |
| &4B3 | NotProgram | EPERM | OS_Path is for programs |
| &4B4 | Exists | EEXIST | That name is taken |
| &4B5 | BadReason | EINVAL | Bad OS_Path call |
| &4B6 | IsDirectory | EISDIR | That is a directory |
| &44D | IsLink | ELOOP | That is a symbolic link |
| &46D | NotPermitted | EPERM | Only root may do that |
| &46E | AccessDenied | EACCES | Permission denied |
| &44C | TooManyLinks | ELOOP | Too many symbolic links in '&lt;name&gt;' |
| &449 | NoLinks | EPERM | &lt;fs&gt; has no links |
| &44A | NotLink | EINVAL | That is not a symbolic link |
| &4B7 | LinkLong | ENAMETOOLONG | A symbolic link leads to at most 255 characters |
| &44B | LinkDirectory | EPERM | A directory takes only one name |
| &4BD | Device | EPERM | That is a device |
| &4BE | NoRandom | EIO | This machine has no source of random numbers |
| &4BF | NoFIFOs | EPERM | &lt;fs&gt; cannot hold FIFOs |
| &4AB | NodeKind | EPERM | Only FIFOs and files are made by MakeNode |
| &4AC | FIFONoReader | ENXIO | Nothing is reading that FIFO |
| &4AD | IsFIFO | ENOTSUP | That is a FIFO, which only a POSIX program can open |
| &495 | NoXAttrs | ENOTSUP | &lt;fs&gt; has no extended attributes |
| &496 | NoXAttr | ENODATA | That object has no extended attribute of that name |
| &497 | XAttrRange | ERANGE | The buffer is too small for that |
| &498 | XAttrBig | E2BIG | An extended attribute's value is at most 65536 bytes |
| &499 | XAttrFull | ENOSPC | No room for more extended attributes on that object |
| &49A | XAttrName | ERANGE | An extended attribute's name is 1 to 255 characters |
| &49B | XAttrKind | EPERM | Only files and directories take user extended attributes |
| &49C | XAttrSpace | ENOTSUP | Extended attributes are named user., trusted. or security. |
| &49D | XAttrExists | EEXIST | That extended attribute is there already |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Open | SAFE | on | Opens a name, giving a descriptor (open). |
| &01 | Stat | SAFE | on | Describes what a name leads to (stat). |
| &02 | MakeDirectory | SAFE | on | Makes a directory (mkdir). |
| &03 | Remove | SAFE | on | Removes a name (unlink, rmdir). |
| &04 | Rename | SAFE | on | Renames or moves an object (rename). |
| &05 | CurrentDirectory | SAFE | on | Reads or sets the task's current directory. |
| &06 | OpenAt | SAFE | on | Opens a name from a directory (openat). |
| &07 | StatAt | SAFE | on | Describes a name from a directory (fstatat, lstat). |
| &08 | MakeDirectoryAt | SAFE | on | Makes a directory in a directory (mkdirat). |
| &09 | RemoveAt | SAFE | on | Removes a name in a directory (unlinkat). |
| &0A | RenameAt | SAFE | on | Renames or moves between directories (renameat). |
| &0B | Link | SAFE | on | Another name for an object (link, linkat). |
| &0C | SymbolicLink | SAFE | on | A name that leads to another name (symlink, symlinkat). |
| &0D | ReadLink | SAFE | on | What a symbolic link leads to (readlink, readlinkat). |
| &0E | ChangeMode | SAFE | on | Sets an object's permission bits (chmod, fchmodat, fchmod). |
| &0F | ChangeOwner | SAFE | on | Sets an object's owner and group (chown, fchownat, fchown). |
| &10 | SetTimes | SAFE | on | Sets when an object was read and written (utimensat, futimens). |
| &12 | Access | SAFE | on | Whether the caller may read, write or run an object (access, faccessat). |
| &11 | Canonical | SAFE | on | The name from the root that a name reaches. |
| &13 | MakeNode | SAFE | on | Makes a FIFO or a file (mknod, mknodat, mkfifo). |
| &14 | GetXAttr | SAFE | on | An extended attribute's value (getxattr, lgetxattr, fgetxattr). |
| &15 | SetXAttr | SAFE | on | Gives an object an extended attribute (setxattr, lsetxattr, fsetxattr). |
| &16 | ListXAttr | SAFE | on | The names of an object's extended attributes (listxattr, llistxattr, flistxattr). |
| &17 | RemoveXAttr | SAFE | on | Takes an extended attribute away (removexattr, lremovexattr, fremovexattr). |
| &18 | FileMask | SAFE | on | The caller's file mode creation mask (umask). |
| &19 | Space | SAFE | on | The disc an object is on: its free space and size (statfs, fstatfs). |
| &1A | Root | SAFE | on | Reads or sets the task's root directory (chroot). |

#### OS_Path &00: Open

*Opens a name, giving a descriptor (open).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | bits32 | how: O_RDONLY 0, O_WRONLY 1, O_RDWR 2, O_CREAT &40, O_EXCL &80, O_TRUNC &200, O_APPEND &400, O_DIRECTORY &4000, O_NOFOLLOW &8000, O_CLOEXEC &80000 |
| On entry | R3 (X3) | uint32 | the mode for a file it makes, which the VFS does not keep yet |
| On exit | R0 (X0) | uint32 | the descriptor |

A name that leads to a symbolic link is followed, unless O_NOFOLLOW says not to, when it gives &44D.  With O_CREAT and O_EXCL a name that is there already gives &4B4, as POSIX says. A directory opens only for reading and only with O_DIRECTORY, and a file only without it.

#### OS_Path &01: Stat

*Describes what a name leads to (stat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | pointer | a block of 128 bytes, laid out below |

The block: +0 the mode, +4 the links, +8 the size, +16 RISC OS's load, exec and access, +32 the owner and its group, +40 the times it was read, written and changed, each 8 bytes of seconds since 1970 then 8 of nanoseconds, +88 the object's number on its disc and +96 a number for the disc (st_ino and st_dev: equal for two names of one object; 0 for what is on no disc), +104 a device's number (st_rdev), +108 bits: bit 0 set if +112 holds when the object was made, 8 bytes of seconds since 1970 then 8 of nanoseconds (statx's stx_btime).  Only a disc that keeps it sets it (ADFS G, FAT, NTFS, RAM, an SMB share); it is never worked out from another time (Doc.Plans.CreationTime). What a disc holds comes off the disc, and what it does not is worked out from what it does.  An ADFS G disc keeps POSIX's description of an object beside RISC OS's, so the mode, the owner, the group, the links and the three times are what somebody set (Doc.Interface.Discs).  Every other format keeps only RISC OS's: the mode is then made from the access bits (its x bits from the type: a file typed &E1F may be run, nothing else may; ChangeMode with an x bit types a file &E1F, and without one types an &E1F file &FFD), the owner and group are 0 because there is no second user to belong to, the links are 1 because the format holds one name for an object, and all three times are the one timestamp RISC OS has. That timestamp is 0 for a directory and for a file whose load and exec are addresses, and the times are then 0 too: the VFS says it does not know rather than inventing one.

#### OS_Path &02: MakeDirectory

*Makes a directory (mkdir).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | uint32 | its mode, which the VFS does not keep yet |

#### OS_Path &03: Remove

*Removes a name (unlink, rmdir).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | string | the name |

#### OS_Path &04: Rename

*Renames or moves an object (rename).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | string | the name it has |
| On entry | R2 (X2) | string | the name it is to have |

#### OS_Path &05: CurrentDirectory

*Reads or sets the task's current directory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | 0 to read it, 1 to set it, 2 to set it to a directory descriptor's (fchdir) |
| On entry | R2 (X2) | pointer | where it goes, for R1 = 0; the name, for R1 = 1; the descriptor, for R1 = 2 |
| On entry | R3 (X3) | size | the buffer's size, for R1 = 0 |

#### OS_Path &06: OpenAt

*Opens a name from a directory (openat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | bits32 | as reason 0, and O_DIRECTORY &4000 |
| On entry | R3 (X3) | uint32 | the mode for a file it makes |
| On entry | R6 (X6) | int64 | the directory to start a relative name from, or -1 for the task's own |
| On exit | R0 (X0) | uint32 | the descriptor |

Reasons 6 to 10 are reasons 0 to 4 with a directory to start a relative name from, which is POSIX's openat family.  The directory is one a descriptor is open on, which takes O_DIRECTORY; -1 is the task's current directory, which is what reasons 0 to 4 use.  A name that starts with "/" ignores it, as POSIX says. A directory opens only for reading and only with O_DIRECTORY, and a file only without it.

#### OS_Path &07: StatAt

*Describes a name from a directory (fstatat, lstat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | pointer | a block of 128 bytes, as reason 1 |
| On entry | R6 (X6) | int64 | the directory, or -1 for the task's own |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100: describe a symbolic link itself |

#### OS_Path &08: MakeDirectoryAt

*Makes a directory in a directory (mkdirat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | uint32 | its mode |
| On entry | R6 (X6) | int64 | the directory, or -1 for the task's own |

#### OS_Path &09: RemoveAt

*Removes a name in a directory (unlinkat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | string | the name |
| On entry | R6 (X6) | int64 | the directory, or -1 for the task's own |

#### OS_Path &0A: RenameAt

*Renames or moves between directories (renameat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | string | the name it has |
| On entry | R2 (X2) | string | the name it is to have |
| On entry | R6 (X6) | int64 | the directory the first starts from, or -1 for the task's own |
| On entry | R7 (X7) | int64 | the directory the second starts from, or -1 for the task's own |

A name that is taken is given to the object instead, as POSIX's rename says: what had it is removed (as unlink does, so what has it open keeps it) and the rename made under the VFS's names lock, so no program sees the name missing.  A directory replaces only an empty directory (&4B1 ENOTDIR, or the disc's not-empty error), and a file only a file (&4B6 EISDIR).  On the disc it is two steps. FileSwitch's *Rename still refuses a taken name, as RISC OS's does.

#### OS_Path &0B: Link

*Another name for an object (link, linkat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | string | the object's name, which is not followed if it is a link |
| On entry | R2 (X2) | string | the name it is to be given as well |
| On entry | R6 (X6) | int64 | the directory the first starts from, or -1 for the task's own |
| On entry | R7 (X7) | int64 | the directory the second starts from, or -1 for the task's own |

Both names must be on the same disc, and the object must not be a directory, so that directories stay a tree; POSIX refuses a link to a directory for the same reason.  A disc whose format cannot hold two names for one object gives &449, which carries EPERM, as POSIX expects of a filing system without links.  The object goes when its last name is removed and nothing has it open.

#### OS_Path &0C: SymbolicLink

*A name that leads to another name (symlink, symlinkat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | string | what it is to lead to, which is not looked at until it is used |
| On entry | R2 (X2) | string | the link's own name |
| On entry | R7 (X7) | int64 | the directory R2 starts from, or -1 for the task's own |

What it leads to may be any name of at most 255 characters, absolute or relative, and need not exist.  A relative one is followed from the directory the link itself is in.  A name goes through at most 8 links before the kernel calls it a loop and gives &44C (ELOOP).  A disc whose format has no symbolic links gives &449 (EPERM).

#### OS_Path &0D: ReadLink

*What a symbolic link leads to (readlink, readlinkat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | string | the link's name, which is not followed |
| On entry | R2 (X2) | pointer | where it goes |
| On entry | R3 (X3) | size | the buffer's size |
| On entry | R6 (X6) | int64 | the directory to start from, or -1 for the task's own |
| On exit | R0 (X0) | size | how many bytes were put there, cut short to the buffer |

Not zero-terminated, as POSIX's readlink is not.

#### OS_Path &0E: ChangeMode

*Sets an object's permission bits (chmod, fchmodat, fchmod).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | uint32 | the mode: the permission bits of it, and nothing else |
| On entry | R6 (X6) | int64 | the directory to start a relative name from, or -1 |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100: the link itself, not what it leads to |

Both halves are set: RISC OS's access bits, which every format keeps, and the mode itself, which a format that holds one keeps exactly.  So this always means something, coarsely on a FAT card and exactly on an ADFS G disc.

#### OS_Path &0F: ChangeOwner

*Sets an object's owner and group (chown, fchownat, fchown).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | uint32 | the owner, or &FFFFFFFF to leave it as it is |
| On entry | R3 (X3) | uint32 | the group, or &FFFFFFFF to leave it |
| On entry | R6 (X6) | int64 | the directory, or -1 |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100 |

A disc whose format has nowhere to keep an owner gives &53E, which carries EPERM, rather than saying it did something it did not do.  ADFS G keeps one; nothing else here does.

| Error | Name | errno | Message |
|---|---|---|---|
| &53E | NoOwners | EPERM | This disc has nowhere to keep an owner |

#### OS_Path &10: SetTimes

*Sets when an object was read and written (utimensat, futimens).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | pointer | two timespecs, read then written; 0 for the time now |
| On entry | R6 (X6) | int64 | the directory, or -1 |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100 |

A timespec is 8 bytes of seconds since 1970 and 8 of nanoseconds; nanoseconds &3FFFFFFF (UTIME_NOW) is the time now and &3FFFFFFE (UTIME_OMIT) leaves that time as it is, as Linux numbers them.  RISC OS's own timestamp follows the written time, because every format keeps that one and it is what *Info shows.  A format that keeps POSIX's three separately keeps all three.

#### OS_Path &12: Access

*Whether the caller may read, write or run an object (access, faccessat).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &12 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | uint32 | R_OK 4, W_OK 2 and X_OK 1, or F_OK 0 for whether it is there |
| On entry | R6 (X6) | int64 | the directory, or -1 |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100; AT_EACCESS &200: by the effective ids, not the real ones |

By the object's mode and owner as Stat gives them: the owner's bits if the user id is the owner, the group's if the group id or a supplementary group is its group, otherwise the others'.  Root reads the owner's bits, which the filing system enforces for every caller, and may run what anyone may.  The other calls check the effective ids the same way for a task that is not root: searching each directory a name passes through, opening by O_ACCMODE and O_TRUNC, writing the directory to make or remove a name (in a sticky directory only the object's owner or the directory's, &46D), the owner for ChangeMode and SetTimes, and root for ChangeOwner.

| Error | Name | errno | Message |
|---|---|---|---|
| &46E | AccessDenied | EACCES | Permission denied |

#### OS_Path &11: Canonical

*The name from the root that a name reaches.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | string | the name, from the task's current directory if not from "/" |
| On entry | R2 (X2) | pointer | a buffer |
| On entry | R3 (X3) | size | its size |

"." and ".." are gone and the root's own links followed: /tmp (the scrap directory, &lt;Wimp$ScrapDir&gt;), any other name at the root that is not a mount (&lt;UnixFS$/name&gt;'s directory, as UnixLib has them: /bin is &lt;UnixFS$/bin&gt;) and /dev/shm, and symbolic links.  It is the name the VFS has the object under, /FSNAME/DiscName/..., which exec turns into FileSwitch's to start a program.  The object must be there.

#### OS_Path &13: MakeNode

*Makes a FIFO or a file (mknod, mknodat, mkfifo).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &13 |
| On entry | R1 (X1) | string | the name |
| On entry | R2 (X2) | uint32 | its mode: S_IFIFO &1000 or S_IFREG &8000 (or 0, a file), with the permission bits |
| On entry | R3 (X3) | uint64 | the device, which nothing made here uses |
| On entry | R6 (X6) | int64 | the directory R1 starts from, or -1 for the task's own |

S_IFCHR, S_IFBLK, S_IFSOCK and S_IFDIR give &4AB (EPERM); any other kind &4B5.  A name that is taken, a link among them, gives &4B4.  A FIFO is made only on a disc whose format holds one (RAMFS); any other gives &4BF (EPERM), as links are refused. Opening a FIFO (reason 0 or 6) gives a descriptor on a pipe the kernel keeps for it while it is open, the same for every task: O_RDONLY waits for a writer, O_WRONLY for a reader (with O_NONBLOCK and no reader, &4AC, ENXIO), O_RDWR never waits, and a wait ends on a signal (EINTR) as every wait does.  Stat gives S_IFIFO.  FileSwitch sees an empty file, and opening it there gives &4AD.

#### OS_Path &14: GetXAttr

*An extended attribute's value (getxattr, lgetxattr, fgetxattr).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | string | the attribute's name: user., trusted. or security. and the rest, 1 to 255 bytes |
| On entry | R3 (X3) | pointer | a buffer |
| On entry | R4 (X4) | uint64 | its size; 0 asks only how long the value is |
| On entry | R6 (X6) | int64 | the directory, or -1; or with R1 0 the descriptor |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100 |
| On exit | R0 (X0) | uint64 | the value's length |

Extended attributes are names and values kept beside an object (Doc.Interface.Discs, "Extended attributes"); ADFS G keeps them and any other format gives &495.  &496 if there is none of that name, &497 if R4 is not 0 and the value is longer.  user. ones are files' and directories' and need read access; trusted. ones are root's, to anyone else not there (&496); security. ones anyone may read.

#### OS_Path &15: SetXAttr

*Gives an object an extended attribute (setxattr, lsetxattr, fsetxattr).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | string | the attribute's name |
| On entry | R3 (X3) | pointer | its value |
| On entry | R4 (X4) | uint64 | the value's length, at most 65536 (&498) |
| On entry | R5 (X5) | bits32 | XATTR_CREATE 1: &49D if it is there; XATTR_REPLACE 2: &496 if not |
| On entry | R6 (X6) | int64 | the directory, or -1; or with R1 0 the descriptor |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100 |

user. ones need write access and only files and directories take them (&49B); trusted. and security. ones are set by root alone (&46D).  A disc that has no room for them on the object gives &499.

#### OS_Path &16: ListXAttr

*The names of an object's extended attributes (listxattr, llistxattr, flistxattr).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &16 |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | pointer | a buffer |
| On entry | R3 (X3) | uint64 | its size; 0 asks only how long the list is |
| On entry | R6 (X6) | int64 | the directory, or -1; or with R1 0 the descriptor |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100 |
| On exit | R0 (X0) | uint64 | the list's length |

Each name ended by a zero byte; trusted. ones only for root.  &497 if R3 is not 0 and the list is longer.

#### OS_Path &17: RemoveXAttr

*Takes an extended attribute away (removexattr, lremovexattr, fremovexattr).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &17 |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | string | the attribute's name |
| On entry | R6 (X6) | int64 | the directory, or -1; or with R1 0 the descriptor |
| On entry | R7 (X7) | bits32 | AT_SYMLINK_NOFOLLOW &100 |

&496 if there is none of that name; who may, as SetXAttr.

#### OS_Path &18: FileMask

*The caller's file mode creation mask (umask).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R1 (X1) | int64 | the new mask (bits 0 to 8), or -1 to read it |
| On exit | R0 (X0) | uint32 | the mask it was |

Open with O_CREAT, MakeDirectory and MakeNode make an object with the mode asked for less these bits, as Linux's kernel does.  022 until the task sets one; a fork and a program it starts keep it, as POSIX's fork and exec do.

#### OS_Path &19: Space

*The disc an object is on: its free space and size (statfs, fstatfs).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &19 |
| On entry | R1 (X1) | string | the name, or 0 for the object the descriptor R6 is open on |
| On entry | R2 (X2) | pointer | a block of 64 bytes to fill in |
| On entry | R6 (X6) | int64 | the directory R1 starts from, or -1; or with R1 0 the descriptor |

The block: +0 free bytes and +8 the disc's size (uint64 each), +16 its VFS_MOUNT_ flags (1 read only, &20000000 nosuid), +20 the filing system's number, +24 the sector size of the device it is on (0 for none), +28 bit 0 the free space and size are known, bit 1 the object is on a disc, +32 the filing system's name (16 bytes, zero ended), +48 the disc's identity (OS_Path 1's +96, the st_dev), +56 0.  Below a mount point it is the mounted disc, as Linux's statfs.  The root, /dev and its devices, and a descriptor on a pipe, a socket or a device are on no disc: bit 1 clear, the rest 0.  A disc whose driver cannot say its free space (a FileSwitch filing system without the multi-FS entries) leaves bit 0 clear and is no error; CLib's statfs then gives ENOSYS, as Linux does for a filing system with no statfs.  The same space as OS_FSControl 55 gives for the disc.

#### OS_Path &1A: Root

*Reads or sets the task's root directory (chroot).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1A |
| On entry | R1 (X1) | uint32 | 0 to read, 1 to set |
| On entry | R2 (X2) | string | to set: the directory; to read: a buffer |
| On entry | R3 (X3) | uint32 | to read: the buffer's size |

Setting is for root (ProcNotPermitted, EPERM, otherwise).  The task's names, absolute ones, absolute links' and its current directory's, are then under it, ".." goes no higher, and getcwd, Canonical and directory descriptors' names are as seen from it. /dev stays the system's.  A current directory outside the new root becomes the root.  Fork, Start and chaining keep it.  Read, it is the real name, or "/".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/ospath.

### OS_Debug (SWI &89)

*What a debugger module needs of a task it is attached to.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&484): "OS_Debug is for modules, not programs".

RiscOS-64's own (Doc.Interface.Programs, "Debugging").  For modules, not programs: the Debugger module is built on it, and any other debugger may be.  The kernel keeps no breakpoints and disassembles nothing; it stops the task, says why, and lets the module look at it and start it again. A debugger is known by a handle, which Attach gives out: every other reason takes it in R8, so that debuggers do not take each other's events or tasks.  One debugger at a time for a task, and a task cannot be its own.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &484 | NotPrivileged | EPERM | OS_Debug is for modules, not programs |
| &485 | BadReason | EINVAL | Bad OS_Debug call |
| &455 | NoTask | ESRCH | There is no task &lt;id&gt; |
| &462 | NoThread | ESRCH | There is no thread &lt;id&gt; in this task |
| &486 | Attached | EBUSY | Task &lt;id&gt; already has a debugger |
| &487 | NotAttached | EPERM | This is not the debugger for task &lt;id&gt; |
| &488 | NotStopped | EPERM | Thread &lt;id&gt; is not stopped at a debug event |
| &489 | DebugSelf | EPERM | A task cannot debug itself |
| &48A | NoEvent | EAGAIN | No debug event came in time |
| &48B | BadAddress | EFAULT | That is not memory the task may use |
| &48C | TooManyTasks | ENOSPC | A debugger may have 16 tasks |
| &48D | BadHandle | EINVAL | That is not a debugger handle |
| &48E | NoPoints | ENOSPC | The CPU has no breakpoint or watchpoint left |
| &184 | NoSpace | ENOMEM | Not enough memory for a breakpoint |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Attach | SAFE | on | Takes a task's debug events, stopping it at each. |
| &01 | Detach | SAFE | on | Gives up a task, and lets it carry on. |
| &02 | Event | SAFE | on | Waits for the next debug event; a cancellation point. |
| &03 | ReadRegisters | SAFE | on | Reads a stopped thread's registers. |
| &04 | WriteRegisters | SAFE | on | Writes a stopped thread's registers. |
| &05 | FloatingPoint | SAFE | on | Reads or writes a stopped thread's floating point and SIMD. |
| &06 | ReadMemory | SAFE | on | Reads the task's memory, as the task sees it. |
| &07 | WriteMemory | SAFE | on | Writes the task's memory, as the task sees it. |
| &08 | Resume | SAFE | on | Starts a stopped thread again. |
| &09 | SetPoint | SAFE | on | Sets a hardware breakpoint or watchpoint on a stopped thread. |
| &0A | ClearPoint | SAFE | on | Clears one it set. |
| &0B | Tasks | SAFE | on | Lists the tasks this debugger is attached to. |
| &0C | Threads | SAFE | on | Says every thread, what it waits for and where it runs, on the debug port. |
| &0D | Progress | SAFE | on | Says that a source of the module's has made progress, for the watchdog. |
| &0E | Stalled | SAFE | on | Says that the module's own work has stopped for good. |
| &0F | Interrupt | SAFE | on | Stops an attached task's threads as they next return to the program. |
| &10 | ListThreads | SAFE | on | Lists an attached task's threads. |

#### OS_Debug &00: Attach

*Takes a task's debug events, stopping it at each.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R8 (X8) | uint32 | the debugger's handle, or 0 for a new one |
| On exit | R0 (X0) | uint32 | its handle, to give in R8 from now on |

Until Detach, or until the debugger lets go of its last task, when the handle goes too.

#### OS_Debug &01: Detach

*Gives up a task, and lets it carry on.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the task, or 0 for every one this debugger has |
| On entry | R8 (X8) | uint32 | the debugger's handle |

Events waiting for a task it gives up go with it; with 0, the handle goes too.

#### OS_Debug &02: Event

*Waits for the next debug event; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | int64 | the most nanoseconds to wait, or -1 for as long as it takes |
| On entry | R8 (X8) | uint32 | the debugger's handle |
| On exit | R0 (X0) | uint32 | the task it happened in, or 0 if none came in time |
| On exit | R1 (X1) | uint32 | the thread, which is now stopped |
| On exit | R2 (X2) | uint32 | why: 0 a breakpoint, 1 a step finished, 2 a watchpoint, 3 a fault, 4 the task ended, 5 interrupted (reason 15, or at the first instruction of a task started with OS_Process 1 attribute bit 11) |
| On exit | R3 (X3) | uint32 | the signal a fault raises (h.signal), for why 3; the return code, for why 4 |
| On exit | R4 (X4) | address | where: the instruction, or the address a watchpoint watched |

#### OS_Debug &03: ReadRegisters

*Reads a stopped thread's registers.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the thread |
| On entry | R2 (X2) | pointer | where they go: 288 bytes, as ucontext's mcontext (a note below) |
| On entry | R8 (X8) | uint32 | the debugger's handle |

+0 the fault address, +8 X0 to X30, +256 SP, +264 PC, +272 PSTATE. The floating-point and SIMD registers are read with reason 5, from the block the kernel keeps for the thread.

#### OS_Debug &04: WriteRegisters

*Writes a stopped thread's registers.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the thread |
| On entry | R2 (X2) | pointer | the 288 bytes, as ReadRegisters gives them |
| On entry | R8 (X8) | uint32 | the debugger's handle |

PSTATE's mode bits are not taken: the thread stays at EL0.

#### OS_Debug &05: FloatingPoint

*Reads or writes a stopped thread's floating point and SIMD.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the thread |
| On entry | R2 (X2) | uint32 | 0 to read, 1 to write |
| On entry | R3 (X3) | pointer | 528 bytes: Q0 to Q31, then FPSR and FPCR |
| On entry | R8 (X8) | uint32 | the debugger's handle |

#### OS_Debug &06: ReadMemory

*Reads the task's memory, as the task sees it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R2 (X2) | address | where, in the task |
| On entry | R3 (X3) | pointer | where it goes, the debugger's own |
| On entry | R4 (X4) | size | how many bytes |
| On entry | R8 (X8) | uint32 | the debugger's handle |

#### OS_Debug &07: WriteMemory

*Writes the task's memory, as the task sees it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R2 (X2) | address | where, in the task |
| On entry | R3 (X3) | pointer | where it comes from, the debugger's own |
| On entry | R4 (X4) | size | how many bytes |
| On entry | R8 (X8) | uint32 | the debugger's handle |

Writing where the task's code is does the cache maintenance an instruction changed under it needs, so a breakpoint may be planted.

#### OS_Debug &08: Resume

*Starts a stopped thread again.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | the thread |
| On entry | R2 (X2) | uint32 | how: 0 carry on, 1 one instruction, then a step event |
| On entry | R3 (X3) | uint32 | the signal to give it first, or 0 for none |
| On entry | R8 (X8) | uint32 | the debugger's handle |

#### OS_Debug &09: SetPoint

*Sets a hardware breakpoint or watchpoint on a stopped thread.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint32 | the thread |
| On entry | R2 (X2) | uint32 | what: 0 an instruction, 1 a write, 2 a read, 3 either |
| On entry | R3 (X3) | address | where |
| On entry | R4 (X4) | size | how many bytes it covers, for a watchpoint: 1, 2, 4 or 8 |
| On entry | R8 (X8) | uint32 | the debugger's handle |
| On exit | R0 (X0) | uint32 | its number, for ClearPoint |

The CPU has a few of each (6 and 4 on the Pi 3), each thread's own, put into whichever CPU runs it.  A watchpoint is the only way to stop a task where it writes to an address; an instruction is usually a BRK the debugger writes instead.

#### OS_Debug &0A: ClearPoint

*Clears one it set.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | uint32 | the thread |
| On entry | R2 (X2) | uint32 | its number |
| On entry | R8 (X8) | uint32 | the debugger's handle |

#### OS_Debug &0B: Tasks

*Lists the tasks this debugger is attached to.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | uint32 | a task, or 0 for the first |
| On entry | R8 (X8) | uint32 | the debugger's handle |
| On exit | R0 (X0) | uint32 | the next one after it, or 0 when there are no more |

#### OS_Debug &0C: Threads

*Says every thread, what it waits for and where it runs, on the debug port.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | pointer | a line saying why, or 0 |

For a module that has seen its work stop (Kernel c.timers, timers_say_threads).  RiscOS-64's own.

#### OS_Debug &0D: Progress

*Says that a source of the module's has made progress, for the watchdog.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | pointer | the source's name, a string in the calling module; its address is the source's key |
| On entry | R2 (X2) | uint32 | the seconds (5 to 600) that may pass before it says so again, or 0 to forget the source |

Once the boot has finished, a source that says nothing for its seconds ends the hardware watchdog's pats, so the machine restarts (Kernel c.watchdog).  The Internet module says it from its protocol timers.  A module says 0 as it dies; a source whose module has gone is forgotten.  RiscOS-64's own.

| Error | Name | errno | Message |
|---|---|---|---|
| &1B0 | BadParameters | EINVAL | The name is not in a module |

#### OS_Debug &0E: Stalled

*Says that the module's own work has stopped for good.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | pointer | a line saying what has stopped |

Once the boot has finished, the watchdog's pats end, after every thread is said on the debug port and kept in the last words, so the machine restarts.  The Wimp says it when a thread has waited 30 s for its lock.  RiscOS-64's own.

| Error | Name | errno | Message |
|---|---|---|---|
| &1B0 | BadParameters | EINVAL | No line |

#### OS_Debug &0F: Interrupt

*Stops an attached task's threads as they next return to the program.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R2 (X2) | uint32 | a thread of it, or 0 for every one |
| On entry | R8 (X8) | uint32 | the debugger's handle |

Each stops with an event, why 5 (interrupted), at the instruction it would run next.  One running is sent there at once; one waiting in a SWI has its wait ended, and the SWI is called again once it is resumed, as for a signal with SA_RESTART.  A debugger's pause, and how it holds every thread when one stops.  RiscOS-64's own (14/12/2026).

#### OS_Debug &10: ListThreads

*Lists an attached task's threads.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | uint32 | the task |
| On entry | R2 (X2) | uint32 | a thread, or 0 for the first |
| On entry | R3 (X3) | pointer | 24 bytes for the thread's name, or 0 |
| On entry | R8 (X8) | uint32 | the debugger's handle |
| On exit | R0 (X0) | uint32 | the next thread after R2, by id, or 0 when there are no more |
| On exit | R1 (X1) | uint32 | its state: 0 running or ready, 1 waiting in the kernel, 2 stopped at a debug event |

RiscOS-64's own (14/12/2026), for a debugger's list of threads.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/osdebug.

### OS_Terminal (SWI &8A)

*Registers the driver the terminal is: a module, as every driver is.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&4A0): "OS_Terminal is for modules, not programs".

RiscOS-64's own (Doc.Interface.Programs, "Files and I/O").  For modules, not programs.  The kernel keeps only which driver the terminal is, and sends OS_ReadC and OS_ReadLine32 to it; what a terminal does, collecting a line with its editing, giving each key as it comes, echoing or not, and the characters that mean interrupt, is the driver's.  Until one registers the kernel's own is the terminal, so the boot log and the [*] prompt work before any module has started. There may be more than one terminal.  Terminal 0 is the console; every other one is a pseudo-terminal, made by OS_Descriptor 18, with a program on the far end of it instead of a person.  The driver makes them all, so they behave alike, and reasons 2 to 8 each name the one they are about.  Which terminal a task is on is whichever one its descriptor 0, 1 or 2 is, so fork and exec inherit it with nothing to copy.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4A0 | NotPrivileged | EPERM | OS_Terminal is for modules, not programs |
| &4A1 | BadDriver | EINVAL | Not a terminal driver this kernel knows |
| &4A2 | InUse | EBUSY | There is a terminal driver already |
| &4A3 | NotDriver | EPERM | That is not the terminal driver |
| &4A4 | BadReason | EINVAL | Bad OS_Terminal call |
| &4A6 | NoModes | ENOTTY | The kernel's own terminal has no modes to change |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Register | SAFE | on | Makes a driver the terminal. |
| &01 | Deregister | SAFE | on | Gives the terminal back to the kernel's own. |
| &02 | ReadByte | SAFE | on | A byte from a terminal's own end, for a driver to make a terminal of. |
| &03 | Escape | SAFE | on | Reads, takes or sets the console's escape condition. |
| &04 | Flush | SAFE | on | Throws away whatever has been typed at a terminal and not read. |
| &05 | Interrupt | SAFE | on | Wakes whatever waits for a key, to look again at why. |
| &06 | Ready | SAFE | on | Whether a character is waiting at a terminal. |
| &07 | Write | SAFE | on | Bytes out to a terminal, for a driver to echo with. |
| &09 | Which | SAFE | on | Which terminal the caller is on. |
| &08 | Foreground | SAFE | on | Reads or sets a terminal's foreground group. |
| &0A | RawBegin | SAFE | on | Borrows the console's port for a binary transfer. |
| &0B | RawEnd | SAFE | on | Gives the port back to the console and sends what was held. |
| &0C | RawRead | SAFE | on | The next byte from the port. |
| &0D | RawWrite | SAFE | on | Bytes to the port as they are. |
| &0E | RawPurge | SAFE | on | Throws away whatever the port has received and RawRead has not taken. |
| &0F | RawRate | SAFE | on | The port's rate for the transfer. |
| &10 | Hand | SAFE | on | A program family's standard input and output onto a new terminal (RiscOS-64's own). |
| &11 | GiveBack | SAFE | on | A handed family back on the console. |

#### OS_Terminal &00: Register

*Makes a driver the terminal.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | pointer | its table of entries (terminal_driver_t, h.terminal) |
| On exit | R0 (X0) | uint32 | its handle, for Deregister |

#### OS_Terminal &01: Deregister

*Gives the terminal back to the kernel's own.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the handle |

#### OS_Terminal &02: ReadByte

*A byte from a terminal's own end, for a driver to make a terminal of.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | int64 | the most centiseconds to wait, or -1 for as long as it takes |
| On entry | R2 (X2) | uint32 | which terminal: 0 the console, otherwise a pseudo-terminal |
| On exit | R0 (X0) | int64 | the byte; -1 none came, -2 the keyboard is another group's, -27 an escape |

For the console this is the port, which stays the kernel's since its log writes to it before any module exists; for a pseudo-terminal it is what has been typed at the far end.  Only the terminal's foreground group may read it.  A driver with a keyboard of its own needs none of reasons 2 to 7.

#### OS_Terminal &03: Escape

*Reads, takes or sets the console's escape condition.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | 0 to read it, 1 to take it, 2 to set it from R2 |
| On entry | R2 (X2) | uint32 | bit 0, for R1 = 2 |
| On exit | R0 (X0) | uint32 | what it was, for R1 = 0 and 1 |

The console's.  A driver keeps a pseudo-terminal's own escape condition in that terminal's state, which the kernel reads back through the driver's entries.

#### OS_Terminal &04: Flush

*Throws away whatever has been typed at a terminal and not read.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | which terminal |

#### OS_Terminal &05: Interrupt

*Wakes whatever waits for a key, to look again at why.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | which terminal |

#### OS_Terminal &06: Ready

*Whether a character is waiting at a terminal.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | which terminal |
| On exit | R0 (X0) | bool | 1 if one is |

#### OS_Terminal &07: Write

*Bytes out to a terminal, for a driver to echo with.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | which terminal |
| On entry | R2 (X2) | pointer | the bytes |
| On entry | R3 (X3) | size | how many |

For the console they go to it; for a pseudo-terminal they come out at the far end, which is where a task window reads them.

#### OS_Terminal &09: Which

*Which terminal the caller is on.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On exit | R0 (X0) | uint32 | its id: 0 the console |

For a module's * command, which runs on whatever thread called it: *TerminalMode in a task window is that window's terminal. The one reason a program may call, since it only says where the caller is; the rest are a driver's.

#### OS_Terminal &08: Foreground

*Reads or sets a terminal's foreground group.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | which terminal |
| On entry | R2 (X2) | uint32 | 0 to read it, 1 to set it from R3 |
| On entry | R3 (X3) | uint32 | the group, for R2 = 1 |
| On exit | R0 (X0) | uint32 | the group it was |

Only that group's tasks may read the terminal, and Escape there is SIGINT for that group and no other: a task window's Ctrl-C reaches the command in that window and nothing else.

#### OS_Terminal &0A: RawBegin

*Borrows the console's port for a binary transfer.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |

For a module that carries a file over the serial line (the RemoteDebug module's ZMODEM, Sources.Programmer.RemoteDebug).  From here until RawEnd the port's bytes come to RawRead as they are, with no escape character, interrupt character, echo or editing, and what the log and programs write to the port is held, since a log line in the middle of the stream could look like a frame. One borrower at a time.

#### OS_Terminal &0B: RawEnd

*Gives the port back to the console and sends what was held.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On exit | R0 (X0) | size | how many bytes of output were held |
| On exit | R1 (X1) | size | how many of them did not fit and were lost |

A rate RawRate changed and did not put back is put back first.

#### OS_Terminal &0C: RawRead

*The next byte from the port.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | uint32 | the most centiseconds to wait |
| On exit | R0 (X0) | int64 | the byte; -2 none came in the time, -5 an escape condition |

The escape condition is a keyboard's: the port's bytes are only data.  The wait sleeps the calling thread, and looks at the escape condition ten times a second.

#### OS_Terminal &0D: RawWrite

*Bytes to the port as they are.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | pointer | the bytes |
| On entry | R2 (X2) | size | how many |

Unfiltered and not to the screen: the VDU filter would eat an XON or a CAN.

#### OS_Terminal &0E: RawPurge

*Throws away whatever the port has received and RawRead has not taken.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |

#### OS_Terminal &0F: RawRate

*The port's rate for the transfer.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | uint32 | the rate in baud, or 0 to put back the rate the port had before |
| On exit | R0 (X0) | uint32 | the rate it was, in baud |

Set through the HAL (HAL_UARTRate) once the transmit FIFO has drained; 1200 to 4000000.  With R1 = 0 and nothing changed, R0 is the rate the port is at.

#### OS_Terminal &10: Hand

*A program family's standard input and output onto a new terminal (RiscOS-64's own).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | uint32 | the task at the family's head |
| On exit | R0 (X0) | uint32 | the new terminal, for OS_Descriptor 29 to claim the far end of |
| On exit | R1 (X1) | uint32 | how many tasks were moved |

A pseudo-terminal is made, as OS_Descriptor 18 makes one; the task and every task descended from it whose descriptor 0, 1 or 2 is the console has that descriptor put on the new terminal, so that OS_WriteC, write and OS_ReadC are all that terminal's from then on, and so are the tasks they start.  Its foreground group is the head's.  The far end is kept for one claim.  With no task moved nothing is kept and the error is &4AE.  For the Wimp: a program started from the desktop that writes text is given a task window this way (Andy's ruling, 17/11/2026; Desktop.Wimp c.command).

#### OS_Terminal &11: GiveBack

*A handed family back on the console.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | uint32 | the task at the family's head |
| On entry | R2 (X2) | uint32 | the terminal reason 16 gave |
| On entry | R3 (X3) | bits32 | bit 0: let go of the far end as well, if it is still unclaimed |
| On exit | R1 (X1) | uint32 | how many tasks were moved |

Every task in the family whose descriptor 0, 1 or 2 is that terminal has it put back on the console.  For a program in a task window that wants the whole screen (a mode change, or the graphics VDU codes): what it printed before stays in the window.

| Error | Name | errno | Message |
|---|---|---|---|
| &4A7 | NoPort | ENODEV | There is no serial port to borrow |
| &4A8 | RawInUse | EBUSY | The port is already carrying a transfer |
| &4A9 | NotRaw | EINVAL | The port is not carrying a transfer |
| &4AA | BadRate | EINVAL | The serial port cannot be set to that rate |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/terminal.

### OS_Screen (SWI &8B)

*The framestore the machine's firmware set up, for a VDU driver.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotPrivileged (&4A0): "OS_Screen is for modules, not programs".

RiscOS-64's own.  For modules, not programs.  The kernel does no drawing: it asks the HAL what display there is, maps the framestore and says what shape it is, and what goes on the screen is a VDU driver's, as what a terminal does is a terminal driver's (OS_Terminal).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4A0 | NotPrivileged | EPERM | OS_Screen is for modules, not programs |
| &4D8 | NoScreen | ENODEV | This machine has no display |
| &4D9 | BadScreenReason | EINVAL | Bad OS_Screen call |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Describe | SAFE | on | Where the framestore is and what shape it is. |
| &01 | Register | SAFE | on | Makes a module the VDU driver. |
| &02 | Deregister | SAFE | on | Gives the console back to the kernel's own. |
| &03 | Log | SAFE | on | Whether the log is drawn on the screen. |
| &04 | Writes | SAFE | on | Whether what a program writes reaches the port. |
| &07 | Pointer | SAFE | on | The state of the VDU driver's software pointer. |
| &08 | Mouse | SAFE | on | Where the mouse is, for the pointer to follow, and its box. |
| &09 | MouseRectangle | SAFE | on | Makes the mouse's box the display, after a change of mode. |
| &0A | InputWord | SAFE | on | Gives the kernel a word to wake when there is input. |
| &0B | SetDAG | SAFE | on | Points one of the display's DMA address generators, for GraphicsV 6. |
| &0C | MonitorType | SAFE | on | Reads or sets the current monitor type, for OS_ScreenMode 3. |
| &0D | WritePalette | SAFE | on | Writes palette entries, for GraphicsV 10 and 11. |
| &10 | SetTimings | SAFE | on | Sets or vets a mode from its VIDC list, for GraphicsV 2 and 19. |
| &13 | Desktop | SAFE | on | Which VDU state the calling thread's screen output goes through (RiscOS-64's own). |
| &18 | ProgramText | SAFE | on | Whether a program's text reaches the screen while the desktop holds it. |
| &1A | FrontStore | SAFE | on | The framestore behind the back store, for a 2D engine's present. |
| &19 | BackStore | SAFE | on | The back store: its damage table, what its presents cost, or a present now. |
| &16 | MousePosition | SAFE | on | Puts the mouse at a point, keeping its buffer. |
| &15 | MouseBox | SAFE | on | Sets the mouse's box directly: the canvas of every display. |
| &14 | VSyncFrom | SAFE | on | Which display's VSync is the OS's: Event_VSync and OS_Byte 19. |
| &11 | ReadEDID | SAFE | on | Reads the monitor's EDID, for GraphicsV 14. |

#### OS_Screen &00: Describe

*Where the framestore is and what shape it is.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On exit | R0 (X0) | pointer | the framestore, as the kernel has it mapped |
| On exit | R1 (X1) | size | its size in bytes |
| On exit | R2 (X2) | uint32 | its width in pixels |
| On exit | R3 (X3) | uint32 | its height in pixels |
| On exit | R4 (X4) | size | the bytes from one row to the next |
| On exit | R5 (X5) | uint32 | the bits for each pixel |
| On exit | R6 (X6) | uint32 | 0 if blue comes first in a pixel, 1 if red does |
| On exit | R7 (X7) | bits32 | bit 0: nothing written is cleaned; bit 1: the screen is the back store (reason &19) |

The framestore is normal cached memory, and a writer cleans what it writes for the display, unless R7 bit 0 is set: then nothing is cleaned.  That is either a framestore mapped normal and not cached (the HAL's HAL_VIDEO_NOT_CACHED), where a byte written is a byte the display shows, or, with bit 1 too, the back store: where the HAL's framestore holds one screen and is not cached (the Pi 5's firmware one, 12/12/2026), R0 and R1 are a store in RAM, cached, two banks of the mode, which the kernel presents to the framestore (reason &19).

#### OS_Screen &01: Register

*Makes a module the VDU driver.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | pointer | its driver block (Sources.Kernel h.screen) |

From then on everything written to the console is written to the screen as well, so the boot log and the * prompt are on the monitor and on the port both.

#### OS_Screen &02: Deregister

*Gives the console back to the kernel's own.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | pointer | the driver block it registered |

#### OS_Screen &03: Log

*Whether the log is drawn on the screen.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | int32 | 0 to stop, 1 to start, -1 to read it |
| On exit | R0 (X0) | uint32 | whether it was being drawn |

The desktop turns it off while it owns the screen: a window manager that let the boot log be written across the desktop would be hard to look at (Doc.Interface.Desktop). The log only.  What a program or a module writes with OS_WriteC still reaches the screen, because that is how anything draws on it at all: VDU 5, VDU 24 and VDU 29 are written characters. And the port is never turned off, whatever this says, because the log is the one thing this system promises about every boot.

#### OS_Screen &04: Writes

*Whether what a program writes reaches the port.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | int32 | 0 to stop, 1 to start, -1 to read it |
| On exit | R0 (X0) | uint32 | whether it was reaching it |

A desktop task's output belongs on the screen, as it does on 32-bit RISC OS.  Sending it down the port as well makes every window title the Wimp draws a line of the log, which is both unreadable and slow enough to hold the desktop up, so the desktop turns this off.  The log is not affected.  While it is off, what the thread writes is drawing for the desktop, and goes to the VDU even when its task's standard output is elsewhere.

#### OS_Screen &07: Pointer

*The state of the VDU driver's software pointer.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On exit | R0 (X0) | uint32 | 1 if the software pointer is drawn on the screen now |
| On exit | R1 (X1) | uint32 | how many times it has been taken off the screen by a bracket |
| On exit | R2 (X2) | uint32 | 1 if the display draws a hardware pointer (then R0 and R1 are 0) |

Asked of the VDU driver, through the optional entry in its driver block (Sources.Kernel h.screen); a driver without one, or no driver at all, gives BadScreenReason.  A bracket is OS_RemoveCursors, or the one the driver takes itself round a VDU sequence, an OS_Plot or a sprite plot that draws on the screen; output switched to a sprite takes none, because the pointer is on the screen and cannot be drawn over there (Video.Render.VDU c.pointer).  For the self-test, which holds the driver to that (Sources.Kernel c.testpointer).

#### OS_Screen &08: Mouse

*Where the mouse is, for the pointer to follow, and its box.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On exit | R0 (X0) | int32 | x, in OS units from the bottom left of the screen |
| On exit | R1 (X1) | int32 | y, in OS units from the bottom left of the screen |
| On exit | R2 (X2) | int32 | the bounding box's left, the same way |
| On exit | R3 (X3) | int32 | its bottom |
| On exit | R4 (X4) | int32 | its right |
| On exit | R5 (X5) | int32 | its top |

Where it is now, never from the mouse's buffer, and not from the graphics origin: what the 32-bit VDU's VSync routine reads from the kernel directly (s.vdu.vdupointer, UpdatePointer).  For the VDU driver's pointer, which must not take the button changes out of the buffer as OS_Mouse would.  The box has no other way to be read back: OS_Word 21,1 only sets it.

#### OS_Screen &09: MouseRectangle

*Makes the mouse's box the display, after a change of mode.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint32 | the display's XWindLimit (its width in pixels less 1) |
| On entry | R2 (X2) | uint32 | its YWindLimit |
| On entry | R3 (X3) | uint32 | its XEigFactor |
| On entry | R4 (X4) | uint32 | its YEigFactor |

SetMouseRectangle (s.vdu.vdupointer:211-238), which the 32-bit VDU calls on every change of mode: the box becomes 0,0 to the display's last OS unit and the mouse goes to its centre, with no graphics origin, and the mouse's buffer is emptied.  For the VDU driver.

#### OS_Screen &0A: InputWord

*Gives the kernel a word to wake when there is input.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | address | a word in the shared space, or 0 for none |

Each time the mouse moves, a change of its buttons is queued, a key goes into the keyboard buffer or the escape condition is set, the kernel adds one to the word and wakes every thread waiting on it with OS_Futex &100.  A waiter reads the word, looks at the input, and waits while the word still holds what it read, so nothing that arrives in between is missed.  One word, for the Wimp's Wimp_Poll (Doc.Interface.Desktop, "Waiting for events"); the 32-bit Wimp has no such thing because it never waits.

#### OS_Screen &0B: SetDAG

*Points one of the display's DMA address generators, for GraphicsV 6.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | uint32 | which: 0 Vinit, where the display starts; 1 Vstart; 2 Vend; 3 Vrender |
| On entry | R2 (X2) | uint64 | the byte of the framestore, counted from its start |
| On exit | R0 (X0) | uint32 | 1 if the display took it |

GraphicsV 6 (SetDMAAddress) done for a display driver that is a module and knows the framestore only by where the kernel mapped it: the kernel adds the framestore's physical address and calls HAL_VideoSetDAG (RISC OS 5's HAL entry 47).  The screen banks of OS_Byte 112 and 113 are made of it, as the 32-bit kernel's SetVinit makes them (s.vdu.vduwrch:2246).  Nothing is logged.

#### OS_Screen &0C: MonitorType

*Reads or sets the current monitor type, for OS_ScreenMode 3.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | int32 | the new type, -1 to restore the configured one, or -2 to leave it |
| On exit | R0 (X0) | int32 | the current type, -1 for Auto |

The 32-bit kernel keeps the current monitor type in its VDU driver's workspace, where OS_ReadSysInfo 1 reads it; here the VDU driver is a module and OS_ReadSysInfo the kernel's, so the kernel keeps it and the VDU's OS_ScreenMode 3 sets it with this reason. It starts as *Configure MonitorType's value (VduCMOS bits 2 to 6).

#### OS_Screen &0D: WritePalette

*Writes palette entries, for GraphicsV 10 and 11.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | uint32 | the type: 0 the normal palette, 1 the border, 2 the pointer |
| On entry | R2 (X2) | uint32 | the first entry, 0 to 255 |
| On entry | R3 (X3) | uint32 | how many, 1 to 256 less the first |
| On entry | R4 (X4) | address | that many words of &BBGGRRSS |
| On exit | R0 (X0) | uint32 | 1 if the display took them |

GraphicsV 10 and 11 (WritePaletteEntry, WritePaletteEntries) done for a display driver that is a module: the kernel hands them to HAL_VideoWritePaletteEntries, as the 32-bit kernel's GVHAL_WritePaletteEntries does (s.vdu.vdugrafhal:140-145).  On the Pi only the normal palette of an eight bit framestore is kept.

#### OS_Screen &10: SetTimings

*Sets or vets a mode from its VIDC list, for GraphicsV 2 and 19.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | pointer | a VIDC list type 3 |
| On entry | R2 (X2) | uint32 | 0 to set the mode, 1 only to ask whether it could be set |
| On exit | R0 (X0) | pointer | setting: the framestore, as the kernel has it mapped; asking: 1 if it could be, 0 if not |
| On exit | R1 (X1) | size | setting: its size in bytes |
| On exit | R2 (X2) | uint32 | setting: its width in pixels |
| On exit | R3 (X3) | uint32 | setting: its height in pixels |
| On exit | R4 (X4) | size | setting: the bytes from one row to the next |
| On exit | R5 (X5) | uint32 | setting: the bits for each pixel |
| On exit | R6 (X6) | uint32 | setting: 0 if blue comes first in a pixel, 1 if red does |

The list's timings go to the HAL whole (HAL_VideoSetMode), so a display the ARM drives is set to them: on the Pi once the HAL has taken the display from the firmware, a full modeset of the pixel valve and the HDMI encoder.  Where the firmware drives the display only the size and depth are used.

#### OS_Screen &13: Desktop

*Which VDU state the calling thread's screen output goes through (RiscOS-64's own).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &13 |
| On entry | R1 (X1) | uint32 | 0 the console's; 1 the desktop's; 2 the desktop's set aside for everybody; 3 in use again |

5.30 has one VDU state, which the Wimp leaves in VDU 5 with the default windows after each redraw, so a desktop task's plain text is VDU 5 text at the graphics cursor.  Here the console keeps a state of its own (the * prompt, the boot, the command window) and the desktop has another, as 5.30's: the Wimp gives a task's thread the desktop's at Wimp_Initialise (1) and takes it back at Wimp_CloseDown (0), and sets it aside while the command window has the screen (2, 3).  The Wimp's own drawing (reason 4 off) goes through the console's as before.  Passed to the VDU driver (h.screen, desktop).  Andy's ruling, 18/11/2026.

#### OS_Screen &18: ProgramText

*Whether a program's text reaches the screen while the desktop holds it.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &18 |
| On entry | R1 (X1) | int32 | 0 to keep it off, 1 to let it through, -1 to read it |
| On exit | R0 (X0) | uint32 | what it was |

While the desktop holds the screen (reason 3 has turned the log off, or the boot screen is up), the text a program, a module or an Obey file writes on the screen through OS_WriteC (characters 32 and above, and the codes that move a text cursor) goes to the port and the log, not over the desktop: only the VDU sequences reach the screen, as for the * prompt's own text.  The Window Manager's drawing and a task's redraw (reason 4 off), output switched to a sprite, a task window and a redirected command are not affected. The Window Manager lets it through (1) while its command window has the screen or a program has changed the screen mode, which is where 5.30 shows a program's text, and keeps it off (0, the default) the rest of the time.  RiscOS-64's own (tfault, 07/12/2026: Andy, "an OS fix").

#### OS_Screen &1A: FrontStore

*The framestore behind the back store, for a 2D engine's present.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &1A |
| On exit | R0 (X0) | pointer | its logical address (normal, not cached), or 0 with no back store |
| On exit | R1 (X1) | size | its size in bytes (one bank) |
| On exit | R2 (X2) | address | its physical address, one contiguous run |
| On exit | R3 (X3) | size | the bytes from one row to the next |
| On exit | R4 (X4) | uint32 | 1 if red comes first there: the present exchanges red and blue |

RiscOS-64's own (13/12/2026), for the V3D module's Attach and the VDU driver's present by the engine (reason &19, 2 to 5).

#### OS_Screen &19: BackStore

*The back store: its damage table, what its presents cost, or a present now.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &19 |
| On entry | R1 (X1) | uint32 | 0 to describe it, 1 to present now; 2 to 6 the engine's present (below) |
| On exit | R0 (X0) | uint32 | 0: 1 if the screen is the back store; 1: the bytes copied to the framestore |
| On exit | R1 (X1) | pointer | 0: the damage table (KernelLib h.screendamage), on every machine; 1: the nanoseconds it took |
| On exit | R2 (X2) | uint64 | 0: how many presents so far |
| On exit | R3 (X3) | uint64 | 0: the bytes they copied |
| On exit | R4 (X4) | uint64 | 0: the last one's nanoseconds |
| On exit | R5 (X5) | uint64 | 0: the longest's |
| On exit | R6 (X6) | uint64 | 0: all of them together |
| On exit | R7 (X7) | uint64 | 0: the bytes found by comparing, which nobody marked |
| On exit | R8 (X8) | uint64 | 0: how many copied a whole bank (another bank shown) |

Where the framestore holds one screen and is not cached, the screen is a store in RAM, cached, two banks (reason 0, R7 bit 1), mapped where the framestore would be: ScreenStart, the screen dynamic area, the translated tasks' screen, a sprite grab and OS_ReadPoint all see it.  The present copies what changed in the bank on show (OS_Byte 113) to the framestore: what writers marked in the damage table (the VDU driver everything it draws, the Window Manager each frame it composes, the Font Manager its text), and what nobody marked, found by comparing the store with a shadow of the framestore, a sixth of the rows at each present.  The kernel's thread presents 60 times a second; the Window Manager asks at the end of each frame.  The table's word for each row of the store is (end &lt;&lt; 16) \| start in 4-byte units, end exclusive, &0000FFFF for none; it marks nothing where there is no back store (its size, +24, is 0).  cmdline.txt "backstore=off" turns it off.  RiscOS-64's own (12/12/2026). The engine's present (13/12/2026): the VDU driver registers a worker with R1 4, R2 its OS_Worker handle (0 to stop), and the kernel then wakes it where it would copy the marks itself; R1 2 takes them (R2 a block of x0, y0, x1, y1 words, pixels from the bank's top left, R3 how many fit; out R0 how many, R1 the bank's offset, R2 1 to exchange red and blue), R1 3 gives them back copied by the engine and R1 5 for the CPU to copy (R2 the block, R3 how many); R1 6 reads the counts.  A worker that takes nothing for 100 ms after a wake is passed by.  The worker is used only with "backstore=engine" in cmdline.txt; otherwise the CPU copies.

#### OS_Screen &16: MousePosition

*Puts the mouse at a point, keeping its buffer.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &16 |
| On entry | R1 (X1) | int32 | x, in OS units from the bottom left of the primary display |
| On entry | R2 (X2) | int32 | y |

Only a point inside the box (reason 21).  The VDU driver keeps the pointer out of a hole in the canvas between displays of different sizes with it (Doc.Plans.Displays 3.3).  Unlike OS_Word 21,3 the mouse's buffer is not emptied.

#### OS_Screen &15: MouseBox

*Sets the mouse's box directly: the canvas of every display.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &15 |
| On entry | R1 (X1) | int32 | left, in OS units from the bottom left of the primary display |
| On entry | R2 (X2) | int32 | bottom |
| On entry | R3 (X3) | int32 | right |
| On entry | R4 (X4) | int32 | top |

The VDU driver sets it after reason 9 whenever there is more than one display (Doc.Plans.Displays 3.3); OS_Word 21,1 is the same box with the graphics origin.  The mouse is brought inside it.

#### OS_Screen &14: VSyncFrom

*Which display's VSync is the OS's: Event_VSync and OS_Byte 19.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &14 |
| On entry | R1 (X1) | int32 | the driver (bits 31-24 of GraphicsV's R4) and head (23-16) as driver &lt;&lt; 8 \| head, or -1 for none |
| On exit | R0 (X0) | int32 | what it was |

5.30's MOSGraphicsV acts on a VSync only from the current driver (Kernel s.vdu.vdugrafv:32-37); the VDU driver keeps which that is and tells the kernel with this whenever it changes (Doc.Plans.Displays, step N2: the head as well).  Before it is called, driver 0, head 0.

#### OS_Screen &11: ReadEDID

*Reads the monitor's EDID, for GraphicsV 14.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | uint32 | the byte to start at |
| On entry | R2 (X2) | pointer | a buffer |
| On entry | R3 (X3) | uint32 | how many bytes |
| On exit | R0 (X0) | int32 | how many were read, or -1 if the monitor did not answer |

HAL_VideoEDID: over DDC when the HAL drives the display, from the firmware's copy when the firmware does.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/screen.

### OS_Module32 (SWI &8C)

*The kernel's half of 32-bit modules: the area they live in, and the chain.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** UNSAFE: the dispatcher takes the RISC OS lock, so it never runs on two CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

RiscOS-64's own.  For the translator (Sources.Programmer.Translator), which runs 32-bit modules in its tasks: the kernel runs no 32-bit code (Doc.Interface.Desktop, rule 6).  The shared 32-bit module area is one set of pages at &0200_0000 to &0300_0000, below 64 MB so that 26-bit code can reach it, mapped at the same addresses in every task that asks for it (h.area32).  A 32-bit module the translator has started is in the chain like any other: *Modules lists it "(32-bit)" at its address in the area, *RMEnsure finds it by its help string's version, its commands and SWI names are known; the kernel keeps a copy of its image in the RMA for those and never runs it.  What only the translator can do, the kernel asks its handler for: X0 0 a command (X1 the module, X2 the code's offset, X3 the tail, X4 the count), 1 finalise it, 2 load one from a file (X2 the file, X3 its environment; X0 back its address), 3 enter it (X2 the tail), 4 a service call (X2 -&gt; the ten registers, in and out), which the kernel offers the 32-bit modules after the native ones, as s.ModHand CallService goes down the chain, when a 32-bit module's service table lists it or it has none; not Service_ResourceFSStarting (its R2 is AArch64 code), and not one whose registers do not fit 32 bits; a 32-bit caller's OS_ServiceCall comes this way too, and the handler offers it in that caller's own thread. Its SWIs are the translator's to call for 32-bit code; from AArch64 code they give an error, until blocks are converted for them.

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | MapArea | SAFE | on | Maps the shared 32-bit module area into the calling task. |
| &01 | SetHandler | UNSAFE | on | Says which code runs 32-bit modules for the kernel. |
| &02 | Add | UNSAFE | on | Adds a 32-bit module, loaded and started, to the end of the chain. |
| &03 | Remove | UNSAFE | on | Takes a 32-bit module out of the chain, without finalising it. |
| &04 | PageZero | SAFE | on | Gives the calling task page zero as its own RAM, for 26-bit code. |

#### OS_Module32 &00: MapArea

*Maps the shared 32-bit module area into the calling task.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On exit | R0 (X0) | address | where it starts |
| On exit | R1 (X1) | size | its size |

#### OS_Module32 &01: SetHandler

*Says which code runs 32-bit modules for the kernel.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | address | the handler, in an SMP-safe module's code, or 0 for none |
| On entry | R2 (X2) | uint64 | the R12 it is called with |

#### OS_Module32 &02: Add

*Adds a 32-bit module, loaded and started, to the end of the chain.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | pointer | its image, from which the kernel takes a copy |
| On entry | R2 (X2) | size | its size |
| On entry | R3 (X3) | address | where it is, in the area |
| On entry | R4 (X4) | address | its private word's address, in the area (0 if not started) |

#### OS_Module32 &03: Remove

*Takes a 32-bit module out of the chain, without finalising it.* UNSAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | address | where it is, in the area |

#### OS_Module32 &04: PageZero

*Gives the calling task page zero as its own RAM, for 26-bit code.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |

After MapArea: the page at &0, which MapArea lends read-only as RISC OS 5.30's compatibility page, becomes a page of the task's own, read-write and zeroed, as 26-bit RISC OS's page zero was RAM (the 3.71 SharedCLibrary keeps two words at &FEC and &FF0).  The translator asks for it for a 26-bit program.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/module.

### OS_Worker (SWI &8D)

*A module's own threads: started, woken and stopped.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

**Callers:** restricted; a caller of the wrong kind gets NotModule (&4B8): "OS_Worker is for SMP-safe modules".

RiscOS-64's own (Doc.Interface.Programs, "Module workers").  For SMP-safe modules: work that is too long for a ticker (which must not wait, and which every other ticker on its CPU waits behind) is done by a worker, a kernel thread of the module's own, which a ticker, an interrupt handler or a SWI wakes.  Each time it is woken the kernel calls the routine, at EL1 with X12 its R12 and X0 the worker's handle, as a ticker's is, and it returns as a ticker's does; wakes while it runs make one more call after it.  It runs on any CPU (or the one asked for), at time-shared level 1, as programs do, alongside other CPUs' code: never holding the RISC OS lock, as an SMP-safe module's SWIs do not.  Unlike a ticker it may wait: for a socket, a file, a lock or a sleep.  A worker the module has not stopped is stopped when the module is finalised, after its finalisation, before its code goes.  *Threads lists it by its name.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4B8 | NotModule | EPERM | OS_Worker is for SMP-safe modules |
| &4B9 | BadReason | EINVAL | Bad OS_Worker call |
| &4BA | NoWorker | ESRCH | There is no worker &lt;handle&gt; |
| &4BB | NoThreads | EAGAIN | Not enough memory for another worker |
| &4BC | StopSelf | EDEADLK | A worker cannot stop itself |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Start | SAFE | on | Starts a worker, waiting for its first wake. |
| &01 | Wake | SAFE | on | Wakes a worker: its routine is called once more. |
| &02 | Stop | SAFE | on | Stops a worker, waiting for its routine to return if it is running. |
| &03 | StartAt | SAFE | on | Starts a worker at a time-shared level above programs', waiting for its first wake. |

#### OS_Worker &00: Start

*Starts a worker, waiting for its first wake.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | address | its routine, in an SMP-safe module's code |
| On entry | R2 (X2) | uint64 | its R12 |
| On entry | R3 (X3) | string | its name, for *Threads: 23 characters are kept |
| On entry | R4 (X4) | int32 | the CPU it runs on, or -1 for any |
| On exit | R0 (X0) | uint32 | its handle |

#### OS_Worker &01: Wake

*Wakes a worker: its routine is called once more.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the handle |

From any module code at EL1, a ticker or an interrupt handler too: it does not wait.  Never from EL0: a module's own task wakes its worker through a SWI of the module's (the Translator's Translator_LogWake).

#### OS_Worker &02: Stop

*Stops a worker, waiting for its routine to return if it is running.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the handle |

It waits without the RISC OS lock, so a module's finalisation may stop its workers; it must not hold a lock of its own that the routine takes.  The handle is gone once it returns.

#### OS_Worker &03: StartAt

*Starts a worker at a time-shared level above programs', waiting for its first wake.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | address | its routine, in an SMP-safe module's code |
| On entry | R2 (X2) | uint64 | its R12 |
| On entry | R3 (X3) | string | its name, for *Threads: 23 characters are kept |
| On entry | R4 (X4) | int32 | the CPU it runs on, or -1 for any |
| On entry | R5 (X5) | uint32 | its level, 1 (programs', as Start) to 33 (below callbacks and timers) |
| On exit | R0 (X0) | uint32 | its handle |

For work with a deadline, which must not wait behind programs (the splash's copy at a VSync, Video.Render.VDU c.splash).  A level outside 1 to 33 gives "Bad OS_Worker call".

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/worker.

### OS_MessageQueue (SWI &8E)

*POSIX's message queues: opening, sending, receiving and being told.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Interface.Programs, "Message queues").  For programs: mq_open and the rest are these, as Linux's system calls are (c.mqueue).  A queue is named in a space of its own, not a file: the name is POSIX's without its leading "/", 1 to 255 characters with no "/".  A program has a queue through a descriptor, so mq_close is OS_Descriptor 3, a Fork shares it, and poll and epoll wait on it (readable with a message, writable with room); read and write on it are refused (&4F8).  A queue goes when it has neither its name (Unlink) nor a descriptor. Messages come out highest priority first, in the order they were sent within a priority.  Every task may do anything with every queue (one user, 0), and the limits are Linux's for such a task: 65536 messages of 16 MB at most, 10 of 8192 bytes if not asked. A wait ends with the error that says why if its task is stopped, a signal comes or its thread is cancelled (SA_RESTART does not restart it, as Linux's does not).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &4F0 | MQNotProgram | EPERM | OS_MessageQueue is for programs |
| &4F1 | MQBadReason | EINVAL | Bad OS_MessageQueue call |
| &4F2 | MQNotFound | ENOENT | There is no message queue '&lt;name&gt;' |
| &4F3 | MQExists | EEXIST | There is a message queue '&lt;name&gt;' already |
| &4F4 | MQBadName | EACCES | A message queue's name is '/' and a name without another '/' |
| &4F5 | MQNameLong | ENAMETOOLONG | A message queue's name is at most 255 characters |
| &4F6 | MQBadAttr | EINVAL | A message queue holds 1 to 65536 messages of 1 byte to 16 MB |
| &4F7 | MQNotQueue | EBADF | That descriptor is not a message queue |
| &4F8 | MQNotOpenFor | EBADF | That message queue is not open for that |
| &4F9 | MQMessageSize | EMSGSIZE | That message is longer than the queue's messages |
| &4FA | MQBadPriority | EINVAL | A message's priority is below 32768 |
| &4FB | MQFull | EAGAIN | That message queue is full |
| &4FC | MQEmpty | EAGAIN | That message queue is empty |
| &4FD | MQTimedOut | ETIMEDOUT | Timed out |
| &4FE | MQBadTime | EINVAL | Not a time: its nanoseconds are 0 to 999999999 |
| &4FF | MQBusy | EBUSY | Another task is told of that message queue's messages |
| &500 | SockNotSocket | ENOTSOCK | That descriptor is not an AF_UNIX socket |
| &501 | SockAddrInUse | EADDRINUSE | That address is in use |
| &502 | SockRefused | ECONNREFUSED | Nothing is listening at that address |
| &503 | SockNotConnected | ENOTCONN | That socket is not connected |
| &504 | SockConnected | EISCONN | That socket is connected already |
| &505 | SockBadAddress | EINVAL | That is not an AF_UNIX address |
| &506 | SockNotListening | EINVAL | That socket is not listening |
| &507 | SockWouldWait | EAGAIN | Nothing to accept yet |
| &508 | SockIsSocket | ENXIO | That is a socket, which is connected to, not opened |
| &509 | SockBound | EINVAL | That socket has an address already |
| &50A | SockNoType | EPROTOTYPE | The socket at that address is of another type |
| &50B | SockTooMany | EINVAL | At most 253 descriptors go with a message |
| &50C | SockNotBound | EINVAL | That socket has no address to listen at |
| &50E | SockNoName | ENOENT | There is no socket of that name |
| &459 | Interrupted | EINTR | Interrupted |
| &465 | Cancelled | ECANCELED | Cancelled |
| &184 | NoSpace | ENOMEM | Not enough memory for a message |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Open | SAFE | on | Opens a queue, or makes one (mq_open). |
| &01 | Unlink | SAFE | on | Takes a queue's name away (mq_unlink). |
| &02 | Send | SAFE | on | Puts a message on a queue, waiting for room; a cancellation point. |
| &03 | Receive | SAFE | on | Takes the oldest of the highest-priority messages, waiting for one; a cancellation point. |
| &04 | Notify | SAFE | on | Asks to be told of a message (mq_notify). |
| &05 | Attributes | SAFE | on | Reads a queue's attributes, and sets the descriptor's O_NONBLOCK (mq_getattr, mq_setattr). |
| &06 | SocketPair | SAFE | on | Two descriptors, each reading what the other writes (socketpair, AF_UNIX). |
| &07 | SocketInfo | SAFE | on | What getsockopt says of an end of a socket pair. |
| &08 | Socket | SAFE | on | Makes an AF_UNIX socket to bind, listen or connect (socket). |
| &09 | Bind | SAFE | on | Gives a socket its address (bind). |
| &0A | Listen | SAFE | on | Takes connections at a bound stream socket (listen). |
| &0B | Accept | SAFE | on | Takes the oldest connection waiting (accept4). |
| &0C | Connect | SAFE | on | Connects to the socket at an address (connect). |
| &0D | Name | SAFE | on | An address of a socket (getsockname, getpeername). |
| &0E | SendMsg | SAFE | on | Sends, with an address and descriptors (sendmsg). |
| &0F | RecvMsg | SAFE | on | Receives, with the sender's address and descriptors (recvmsg). |
| &10 | Shutdown | SAFE | on | Ends reading, writing or both on a connected socket (shutdown). |
| &11 | PeerCred | SAFE | on | Who is at the other end (SO_PEERCRED). |

#### OS_MessageQueue &00: Open

*Opens a queue, or makes one (mq_open).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | string | its name |
| On entry | R2 (X2) | bits32 | O_RDONLY, O_WRONLY or O_RDWR, and O_CREAT, O_EXCL, O_NONBLOCK, O_CLOEXEC |
| On entry | R3 (X3) | uint32 | the mode, for one made |
| On entry | R4 (X4) | pointer | for one made: Linux's struct mq_attr (mq_maxmsg at +8, mq_msgsize at +16), or 0 |
| On exit | R0 (X0) | uint32 | a descriptor on it |

#### OS_MessageQueue &01: Unlink

*Takes a queue's name away (mq_unlink).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | string | its name |

Those that have it open go on using it; it goes with the last.

#### OS_MessageQueue &02: Send

*Puts a message on a queue, waiting for room; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | the message |
| On entry | R3 (X3) | size | its length |
| On entry | R4 (X4) | uint32 | its priority, below 32768 |
| On entry | R5 (X5) | int64 | when to stop waiting: nanoseconds on clock 0, -1 never, -2 not a time |

R5 is the date and time to give up at; -2 says the program's time was not one, which is an error (&4FE) only if it has to wait, as POSIX says. The task registered with Notify is sent its signal if the message goes onto an empty queue that no thread is waiting to receive from, with siginfo's code SI_MESGQ (-3), the sender's task as its pid and the registered value; then it is registered no longer.

#### OS_MessageQueue &03: Receive

*Takes the oldest of the highest-priority messages, waiting for one; a cancellation point.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | where it goes |
| On entry | R3 (X3) | size | how much room is there: at least the queue's message size |
| On entry | R4 (X4) | int64 | when to stop waiting, as Send's R5 |
| On exit | R0 (X0) | size | the message's length |
| On exit | R1 (X1) | uint32 | its priority |

#### OS_MessageQueue &04: Notify

*Asks to be told of a message (mq_notify).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | int32 | 0 a signal, 1 nothing (SIGEV_NONE), or -1 to stop being told |
| On entry | R3 (X3) | uint32 | the signal |
| On entry | R4 (X4) | uint64 | its value |

One task at a time is told (&4FF while another is); -1 from any other task leaves it registered.

#### OS_MessageQueue &05: Attributes

*Reads a queue's attributes, and sets the descriptor's O_NONBLOCK (mq_getattr, mq_setattr).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | int64 | O_NONBLOCK (&800) or 0 to set it to, or -1 to leave it |
| On exit | R0 (X0) | bits32 | O_NONBLOCK if it is set, as it was before R2 |
| On exit | R1 (X1) | int64 | the most messages it holds |
| On exit | R2 (X2) | int64 | the most bytes in a message |
| On exit | R3 (X3) | int64 | how many messages it holds now |

#### OS_MessageQueue &06: SocketPair

*Two descriptors, each reading what the other writes (socketpair, AF_UNIX).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | bits32 | 1 a stream, 2 datagrams, 5 sequenced packets; &800 non-blocking, &80000 close-on-exec |
| On exit | R0 (X0) | uint32 | one end |
| On exit | R1 (X1) | uint32 | the other |

Two unnamed queues, one each way, of 212992 bytes (Linux's default send buffer).  A datagram is read whole or cut short; a stream's bytes are read as they come.  Writing waits for room and reading for something to read, as a pipe's do, with the pipe's errors; once the other end has gone a read gives the end of the file and a write EPIPE (and SIGPIPE, for a stream).

#### OS_MessageQueue &07: SocketInfo

*What getsockopt says of an end of a socket pair.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On exit | R0 (X0) | uint32 | its type, as R1 of SocketPair, or 0 if it is not an end of one |
| On exit | R1 (X1) | size | its send buffer (SO_SNDBUF) |
| On exit | R2 (X2) | size | its receive buffer (SO_RCVBUF) |
| On exit | R3 (X3) | uint32 | 1 if it is an AF_UNIX socket listening (SO_ACCEPTCONN), else 0 |

#### OS_MessageQueue &08: Socket

*Makes an AF_UNIX socket to bind, listen or connect (socket).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | bits32 | 1 a stream, 2 datagrams, 5 sequenced packets; &800 non-blocking, &80000 close-on-exec |
| On exit | R0 (X0) | uint32 | the descriptor |

Added 19/11/2026 (Doc.Plans.UnixEnv 5.6; c.mqueue).  Its name is bound by Bind: a path, which becomes an object of kind socket on a disc that holds FIFOs (RAMFS, ADFS G; kind 5 in a G entry), or, starting with a zero byte, a name in Linux's abstract space, which is the kernel's alone.  A stream connected is read and written as a socket pair's end is.  Every address is a struct sockaddr_un: sun_family 1 (2 bytes), then sun_path.

#### OS_MessageQueue &09: Bind

*Gives a socket its address (bind).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | the address |
| On entry | R3 (X3) | size | its length |

A path's object is made with mode 0777 less the umask and stays when the socket is closed, as on Linux: a second Bind there is EADDRINUSE until it is removed.

#### OS_MessageQueue &0A: Listen

*Takes connections at a bound stream socket (listen).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | int32 | how many may wait to be accepted (1 to 4096) |

#### OS_MessageQueue &0B: Accept

*Takes the oldest connection waiting (accept4).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | uint32 | the listening descriptor |
| On entry | R2 (X2) | bits32 | &800 non-blocking and &80000 close-on-exec for the new one |
| On entry | R3 (X3) | pointer | room for the connector's address, or 0 |
| On entry | R4 (X4) | size | its size |
| On exit | R0 (X0) | uint32 | the new descriptor |
| On exit | R4 (X4) | size | the address's whole length |

#### OS_MessageQueue &0C: Connect

*Connects to the socket at an address (connect).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | the address |
| On entry | R3 (X3) | size | its length |

A stream is connected as soon as its connection is queued at the listener, as on Linux; with the backlog full it waits for room, or with non-blocking set gives EAGAIN.  A datagram socket is given where an unaddressed send goes.  A path's object must be writable by the caller.

#### OS_MessageQueue &0D: Name

*An address of a socket (getsockname, getpeername).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | uint32 | 0 its own, 1 its peer's |
| On entry | R3 (X3) | pointer | a buffer |
| On entry | R4 (X4) | size | its size |
| On exit | R4 (X4) | size | the address's whole length (2 for an unnamed socket) |

#### OS_MessageQueue &0E: SendMsg

*Sends, with an address and descriptors (sendmsg).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | the bytes |
| On entry | R3 (X3) | size | how many |
| On entry | R4 (X4) | bits32 | 1 do not wait (MSG_DONTWAIT), 2 no SIGPIPE (MSG_NOSIGNAL) |
| On entry | R5 (X5) | pointer | the address to send to, or 0 (ignored when connected) |
| On entry | R6 (X6) | size | its length |
| On entry | R7 (X7) | pointer | descriptors to pass (SCM_RIGHTS), 32-bit numbers, or 0 |
| On entry | R8 (X8) | uint32 | how many, at most 253 |
| On exit | R0 (X0) | size | the bytes sent |

Each descriptor's open file goes with the message, held, and is given into the reader's table when the message's first bytes are read; one never read is let go of with the message.

#### OS_MessageQueue &0F: RecvMsg

*Receives, with the sender's address and descriptors (recvmsg).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | pointer | a buffer |
| On entry | R3 (X3) | size | its size |
| On entry | R4 (X4) | bits32 | 1 do not wait, 4 close-on-exec for descriptors received |
| On entry | R5 (X5) | pointer | room for the sender's address, or 0 |
| On entry | R6 (X6) | size | its size |
| On entry | R7 (X7) | pointer | room for descriptors (32-bit numbers), or 0 |
| On entry | R8 (X8) | uint32 | how many fit |
| On exit | R0 (X0) | size | the bytes received; 0 at the end of a stream |
| On exit | R6 (X6) | size | the address's whole length |
| On exit | R8 (X8) | uint32 | the descriptors received |
| On exit | R9 (X9) | bits32 | 1 a datagram cut short (MSG_TRUNC), 2 descriptors dropped (MSG_CTRUNC) |

#### OS_MessageQueue &10: Shutdown

*Ends reading, writing or both on a connected socket (shutdown).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On entry | R2 (X2) | uint32 | 0 reading, 1 writing, 2 both |

#### OS_MessageQueue &11: PeerCred

*Who is at the other end (SO_PEERCRED).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | uint32 | the descriptor |
| On exit | R0 (X0) | uint32 | the peer's task id |
| On exit | R1 (X1) | uint32 | its effective user id |
| On exit | R2 (X2) | uint32 | its effective group id |

For a connector, the listener's as it listened; for an accepted socket, the connector's; for a socket pair, the caller's own.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/mqueue.

### OS_Subsystem (SWI &8F)

*Subsystems: modules that run another system's programs, such as Linux's.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Plans.LinuxBinaries 7, Doc.Plans.LinuxSubSystem 2).  A subsystem is a module (LinuxSubsystem is the one) that registers a block naming it, its flags, its entry points and a helper: an ELF interpreter of its own that the kernel loads into each of its tasks.  A program the kernel knows to be another system's (for Linux: a static AArch64 ELF with EI_OSABI 3, the GNU ABI tag note, or a fixed address that is not RISC OS's) is claimed for the subsystem of that name as it is loaded; with none registered it is not run.  Every SVC #0 from such a task goes to the subsystem's system call entry, at EL1, except one from its native code: its helper, and any range added with AddCode.  A task keeps its subsystem across Fork; a new image decides again.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &516 | SubsystemBadReason | EINVAL | Bad OS_Subsystem call |
| &517 | SubsystemInUse | EBUSY | &lt;name&gt; is in use by &lt;n&gt; tasks |
| &518 | SubsystemName | EEXIST | There is a subsystem called &lt;name&gt; already |
| &519 | NoSubsystem | ENOEXEC | &lt;file&gt; is a Linux program, and Linux programs are turned off (LinuxSubsystem is not loaded) |
| &51A | SubsystemNotModule | EPERM | OS_Subsystem's registering reasons are for modules |
| &51B | SubsystemNone | ESRCH | There is no such subsystem |
| &51C | SubsystemCode | EINVAL | Bad code range, or too many |
| &51D | SubsystemBadBlock | EFAULT | Not a block that Resume can put back |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Register | SAFE | on | Registers a subsystem (modules only). |
| &01 | Deregister | SAFE | on | Takes a subsystem away (modules only). |
| &02 | Enumerate | SAFE | on | Lists the subsystems. |
| &03 | Read | SAFE | on | A task's subsystem. |
| &04 | Next | SAFE | on | Planned: the caller's next program offered to a subsystem first. |
| &05 | AddCode | SAFE | on | Marks a range of the caller's code as the other kind. |
| &06 | RemoveCode | SAFE | on | Takes a range AddCode gave away again. |
| &07 | Resume | SAFE | on | Puts back a program's registers from a block, as a signal handler's return does. |

#### OS_Subsystem &00: Register

*Registers a subsystem (modules only).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | pointer | the block, in the module's workspace: +0 name (16 bytes, NUL padded), +16 flags, +24 the version (1), +32 the system call entry, +40 the task-end entry or 0, +48 R12 for both, +56 the helper's name (a POSIX name, NUL terminated, up to 200 bytes) |
| On exit | R0 (X0) | uint32 | a handle |
| On exit | R1 (X1) | pointer | the kernel's table for subsystems (h.subsystem) |

The system call entry is called at EL1, interrupts on, on the calling thread, with X0 the exception frame and X1 and X12 the block's R12; it returns X0's new value, or SUBSYSTEM_FRAME_SET (-1024) having set the frame itself.  The block must stay put until Deregister.

#### OS_Subsystem &01: Deregister

*Takes a subsystem away (modules only).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the handle |

Refused while any task has it.

#### OS_Subsystem &02: Enumerate

*Lists the subsystems.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | 0 to start, or the last handle given |
| On exit | R0 (X0) | uint32 | the next handle, or 0 at the end |
| On exit | R1 (X1) | string | its name |
| On exit | R2 (X2) | uint32 | how many tasks have it |

#### OS_Subsystem &03: Read

*A task's subsystem.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the task, or 0 for the caller |
| On exit | R0 (X0) | uint32 | its subsystem's handle, or 0 for native |
| On exit | R1 (X1) | string | its name, or "" for native |

#### OS_Subsystem &04: Next

*Planned: the caller's next program offered to a subsystem first.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the handle |

Not yet: SubsystemBadReason.

#### OS_Subsystem &05: AddCode

*Marks a range of the caller's code as the other kind.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | address | its start |
| On entry | R2 (X2) | address | its end (exclusive) |
| On entry | R3 (X3) | uint32 | for a native task: the subsystem's handle (SubsystemNone if |

In a task with a subsystem (a claimed program), SVC #0 from the range is a SWI.  In a native task, the range is Linux code: SVC #0 from it is a system call for the subsystem named in R3, and the first AddCode gives the task that subsystem (OS_Subsystem 3 then names it).  CLib's loader gives each Linux-built object's text (Doc.Plans.LinuxBinaries 7.3).  Ranges may not overlap; 1024 a task at most, kept sorted, found by halving on the SVC path. Refused from the kernel (SubsystemCode). there is none, or it is not the one the task already has)

#### OS_Subsystem &06: RemoveCode

*Takes a range AddCode gave away again.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | address | its start |

#### OS_Subsystem &07: Resume

*Puts back a program's registers from a block, as a signal handler's return does.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | pointer | the block: X0 to X30, SP, PC, then PSTATE (NZCV only is taken) |

For a subsystem's helper, at the end of a system call it answered at EL0: the program carries on at PC with the block's registers.  The floating point registers are left as they are.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/subsystem.

### OS_SIMD (SWI &90)

*Claims the floating point and SIMD unit for privileged code.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Plans.KernelSIMD).  Privileged code is built -mgeneral-regs-only, because while a SWI or an interrupt runs the V registers hold the program's state.  A module that wants them claims the unit for a bounded section (Begin), uses V0-V31, FPCR and FPSR, and gives it back (End). The program's registers are kept in its thread meanwhile.  The claim belongs to the thread: it may be preempted, moved to another CPU or wait inside, and its own registers go with it.  Claims nest, counted; inside one, a SWI or a call into another module may use the registers too, so nothing is kept in them across one.  An interrupt handler may claim, and must give it back before it returns.  A thread going back to its program with a claim open has its program's registers put back, and the claim is dropped and logged.  Modules use KernelLib's h.simd, which calls Begin and End directly (Entries).

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &51E | SIMDNotPrivileged | EPERM | OS_SIMD is for modules; a program has its own floating point registers |
| &51F | SIMDBadReason | EINVAL | Bad OS_SIMD call |
| &520 | SIMDTooDeep | EOVERFLOW | FP/SIMD claims nested too deeply |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Begin | SAFE | caller | Claims the unit (modules only). |
| &01 | End | SAFE | caller | Gives it back (modules only). |
| &02 | Entries | SAFE | caller | The functions Begin and End call, for direct calls (modules only). |
| &03 | Features | SAFE | caller | The processors' floating point and SIMD features (programs too). |
| &04 | ModuleFeatures | SAFE | caller | What module code may use inside a claim, SVE among it (modules only). |

#### OS_SIMD &00: Begin

*Claims the unit (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |

Refused (SIMDTooDeep) beyond 255 deep.

#### OS_SIMD &01: End

*Gives it back (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |

#### OS_SIMD &02: Entries

*The functions Begin and End call, for direct calls (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On exit | R0 (X0) | address | int simd_begin(void): 0, or -1 if refused |
| On exit | R1 (X1) | address | void simd_end(void) |
| On exit | R2 (X2) | bits64 | the features, as Linux's AT_HWCAP |
| On exit | R3 (X3) | uint32 | a Begin and End pair's cost on this CPU, in nanoseconds |

Plain AAPCS64 functions at EL1: no lock, never waiting, X18 kept.

#### OS_SIMD &03: Features

*The processors' floating point and SIMD features (programs too).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On exit | R0 (X0) | bits64 | Linux's AT_HWCAP bits: what every CPU has |
| On exit | R1 (X1) | bits64 | Linux's AT_HWCAP2 bits |

#### OS_SIMD &04: ModuleFeatures

*What module code may use inside a claim, SVE among it (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On exit | R0 (X0) | bits64 | Linux's AT_HWCAP bits, as reason 3, with SVE (bit 22) if every CPU may run it at EL1 |
| On exit | R1 (X1) | bits64 | Linux's AT_HWCAP2 bits, with SVE2 (bit 1) likewise |
| On exit | R2 (X2) | uint32 | the shortest SVE vector among the CPUs, in bytes; 0 without SVE |

The features a module chooses its code by, from the ID registers (ID_AA64PFR0_EL1, ID_AA64ZFR0_EL1), never from a board's or CPU's name.  SVE is turned on at EL1 only (CPACR_EL1.ZEN 01) and only where EL2 is this kernel's stub, whose HAL leaves it untrapped and ZCR_EL2 at the longest vector; programs are not offered it (AT_HWCAP and reason 3 leave it out), since a thread's switch keeps only V0-V31.  So a claim keeps only those too: SVE code runs with IRQs masked (DAIF.I) for bounded stretches, so that nothing else on the CPU uses the Z, P or FFR registers meanwhile (KernelLib h.simd, _kernel_simd_sve_*).  A virtual machine's guest that uses SVE is not protected from this.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/simd.

### OS_Hypervisor (SWI &91)

*Virtual machines: create them, give them memory and CPUs, run them.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Plans.Hypervisor, Doc.Interface.Hypervisor).  The kernel stays at EL1 and a small EL2 stub switches between the host and a guest: a VM is a stage 2 map (guest physical to host memory), up to 8 virtual CPUs and the guest's registers.  A virtual CPU is run by the thread that calls Run, which returns when the guest does something the caller must act on; the exit block says what (MMIO with its address, size, direction and register; a hypercall that is not PSCI; WFI; a system register; shutdown; failure).  PSCI (CPU_ON, CPU_OFF, SYSTEM_OFF, SYSTEM_RESET and the queries) and physical interrupts are finished inside Run.  A guest reaches only the memory the hypervisor gave its map; a guest fault ends that VM and never the host.  Everything but Info needs an administrator, or an account in the group "may run VMs" (kvm); a VM belongs to the task that made it and goes when that task ends.  The call that makes the machine run is the one that needs the CPU's EL2: Info says if there is one.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &530 | HypNotAvailable | ENODEV | Virtual machines are not available: this computer did not start the OS at EL2 |
| &531 | HypNotPermitted | EPERM | Only an administrator, or an account that may run virtual machines, may do that |
| &532 | HypBadVM | ENOENT | There is no such virtual machine |
| &533 | HypBadVCPU | ENOENT | There is no such virtual CPU |
| &534 | HypNoMemory | ENOMEM | Not enough memory for the hypervisor |
| &535 | HypBadArgs | EINVAL | Bad argument to OS_Hypervisor |
| &536 | HypRange | EINVAL | That guest address range is not available |
| &537 | HypBusy | EBUSY | That virtual CPU is running already |
| &538 | HypNotRunnable | EINVAL | That virtual CPU cannot run: it is not started, or the virtual machine has ended |
| &539 | HypBadReason | EINVAL | Bad OS_Hypervisor call |
| &53A | HypTooMany | ENOSPC | Too many virtual machines or virtual CPUs |
| &53B | HypPrivileged | EPERM | That is for modules, not programs |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Info | SAFE | on | Whether virtual machines can run here (anyone may ask). |
| &01 | Create | SAFE | on | Makes a virtual machine with no memory and no CPUs. |
| &02 | Destroy | SAFE | on | Stops a machine, and gives back its memory and tables. |
| &03 | AllocMemory | SAFE | on | Gives the machine RAM at a guest address: zeroed, contiguous in the host. |
| &04 | MapPhysical | SAFE | on | Maps host physical memory into the machine (modules only). |
| &05 | Unmap | SAFE | on | Removes what is mapped in a range (RAM it allocated there goes back). |
| &06 | WriteMemory | SAFE | on | Copies bytes into the machine's memory. |
| &07 | ReadMemory | SAFE | on | Copies bytes out of the machine's memory. |
| &08 | AddCPU | SAFE | on | Adds a virtual CPU, off until started. |
| &09 | StartCPU | SAFE | on | Starts a virtual CPU at an address, in EL1 with the MMU off. |
| &0A | GetRegs | SAFE | on | Reads a stopped CPU's registers. |
| &0B | SetRegs | SAFE | on | Writes a stopped CPU's registers. |
| &0C | Run | SAFE | on | Runs a CPU until the guest needs the caller; the exit block says why. |
| &0D | Interrupt | SAFE | on | Asserts or clears a virtual IRQ or FIQ line to a CPU. |
| &0E | Stop | SAFE | on | Asks a machine's CPUs to leave the guest (Run returns 5), or lets them go on. |
| &0F | State | SAFE | on | How a machine and one of its CPUs stand. |
| &10 | SelfTest | SAFE | on | Runs the hypervisor's own checks (*VMTest); administrators only. |
| &11 | Option | SAFE | on | Sets an option of a machine. |
| &12 | Protect | SAFE | on | Changes the access of mapped pages (mprotect). |

#### OS_Hypervisor &00: Info

*Whether virtual machines can run here (anyone may ask).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On exit | R0 (X0) | bits32 | bit 0 available (EL2 was ours), bit 1 the CPU has the GICv3 system registers |
| On exit | R1 (X1) | uint32 | the stub's version (major in bits 8 up) |
| On exit | R2 (X2) | uint32 | virtual machines that exist |
| On exit | R3 (X3) | uint32 | the most there can be |
| On exit | R4 (X4) | uint32 | virtual CPUs in them |

#### OS_Hypervisor &01: Create

*Makes a virtual machine with no memory and no CPUs.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | bits32 | flags: 0 |
| On entry | R2 (X2) | uint32 | address bits of the guest physical space, 31 to 39 |
| On exit | R0 (X0) | uint32 | the machine's handle |

#### OS_Hypervisor &02: Destroy

*Stops a machine, and gives back its memory and tables.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the machine |

#### OS_Hypervisor &03: AllocMemory

*Gives the machine RAM at a guest address: zeroed, contiguous in the host.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | guest physical address, page aligned |
| On entry | R3 (X3) | uint64 | bytes, a multiple of 4096 |
| On entry | R4 (X4) | bits32 | bit 0 read, 1 write, 2 execute |

#### OS_Hypervisor &04: MapPhysical

*Maps host physical memory into the machine (modules only).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | guest physical address, page aligned |
| On entry | R3 (X3) | uint64 | host physical address, page aligned |
| On entry | R4 (X4) | uint64 | bytes |
| On entry | R5 (X5) | bits32 | bit 0 read, 1 write, 2 execute, 3 device memory |

#### OS_Hypervisor &05: Unmap

*Removes what is mapped in a range (RAM it allocated there goes back).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | guest physical address, page aligned |
| On entry | R3 (X3) | uint64 | bytes |

#### OS_Hypervisor &06: WriteMemory

*Copies bytes into the machine's memory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | guest physical address |
| On entry | R3 (X3) | pointer | the bytes |
| On entry | R4 (X4) | uint64 | how many |

#### OS_Hypervisor &07: ReadMemory

*Copies bytes out of the machine's memory.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | guest physical address |
| On entry | R3 (X3) | pointer | where to put them |
| On entry | R4 (X4) | uint64 | how many |

#### OS_Hypervisor &08: AddCPU

*Adds a virtual CPU, off until started.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | what the guest reads as its MPIDR (0: its number) |
| On exit | R0 (X0) | uint32 | the CPU's number in the machine |

#### OS_Hypervisor &09: StartCPU

*Starts a virtual CPU at an address, in EL1 with the MMU off.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the CPU |
| On entry | R3 (X3) | uint64 | guest physical entry address |
| On entry | R4 (X4) | uint64 | X0 for the guest |

#### OS_Hypervisor &0A: GetRegs

*Reads a stopped CPU's registers.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the CPU |
| On entry | R3 (X3) | uint32 | 0 X0-X30, SP_EL1, PC, PSTATE (34 words); 1 system registers (24 words: SCTLR, TTBR0, TTBR1, TCR, MAIR, AMAIR, VBAR, CONTEXTIDR, CPACR, TPIDR_EL0, TPIDR_EL1, TPIDRRO, ESR, FAR, PAR, AFSR0, AFSR1, CSSELR, SPSR_EL1, ELR_EL1, SP_EL0, CNTKCTL, CNTV_CTL, CNTV_CVAL); 2 FPCR, FPSR, V0-V31 (66 words) |
| On entry | R4 (X4) | pointer | words of 64 bits |
| On entry | R5 (X5) | uint32 | how many words there is room for |

#### OS_Hypervisor &0B: SetRegs

*Writes a stopped CPU's registers.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0B |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the CPU |
| On entry | R3 (X3) | uint32 | as GetRegs |
| On entry | R4 (X4) | pointer | the words |
| On entry | R5 (X5) | uint32 | how many there are |

#### OS_Hypervisor &0C: Run

*Runs a CPU until the guest needs the caller; the exit block says why.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0C |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the CPU |
| On entry | R3 (X3) | pointer | the exit block (112 bytes, Doc.Interface.Hypervisor): after an MMIO load or system register read, its data word is what the guest gets |
| On exit | R0 (X0) | uint32 | the exit reason: 1 MMIO, 2 HVC, 3 SMC, 4 WFI, 5 interrupted (run again), 6 system register, 7 shutdown, 8 failed |

The call may be long.  It is a thread's own: run each CPU on a thread of its own (OS_Thread), as the caller's.  A signal or *Kill ends the wait at the next exit.

#### OS_Hypervisor &0D: Interrupt

*Asserts or clears a virtual IRQ or FIQ line to a CPU.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0D |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the CPU |
| On entry | R3 (X3) | uint32 | 0 IRQ, 1 FIQ |
| On entry | R4 (X4) | uint32 | 1 asserted, 0 not |

#### OS_Hypervisor &0E: Stop

*Asks a machine's CPUs to leave the guest (Run returns 5), or lets them go on.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0E |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | 1 stop, 0 carry on |

#### OS_Hypervisor &0F: State

*How a machine and one of its CPUs stand.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0F |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the CPU to report |
| On exit | R0 (X0) | uint32 | the machine: 0 live, 1 shut down by its guest, 2 ended by a failure |
| On exit | R1 (X1) | uint32 | why it ended: the failure cause (1 instruction abort, 2 data abort without a syndrome, 3 permission, 4 stage 1 walk, 5 SError, 6 unknown, 7 illegal state, 8 undefined), or 0 off, 1 reset |
| On exit | R2 (X2) | uint32 | how many CPUs |
| On exit | R3 (X3) | uint32 | the CPU: 0 off, 1 ready, 2 running, 3 dead |

#### OS_Hypervisor &10: SelfTest

*Runs the hypervisor's own checks (*VMTest); administrators only.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &10 |
| On exit | R0 (X0) | uint32 | how many failed |

#### OS_Hypervisor &11: Option

*Sets an option of a machine.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &11 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint32 | the option: 0 Run returns (reason 5) after each physical interrupt that took the CPU out of the guest, for a caller that looks at its timers once a host tick |
| On entry | R3 (X3) | uint64 | the value: 1 on, 0 off |

#### OS_Hypervisor &12: Protect

*Changes the access of mapped pages (mprotect).* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &12 |
| On entry | R1 (X1) | uint32 | the machine |
| On entry | R2 (X2) | uint64 | guest physical address, page aligned |
| On entry | R3 (X3) | uint64 | bytes |
| On entry | R4 (X4) | bits32 | bit 0 read, 1 write, 2 execute, 3 device memory |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/oshypervisor.

### OS_Seat (SWI &92)

*Seats: where a login session is shown and worked (the console, or a remote screen).*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Plans.RDPServer 3 and 4; Doc.Interface.Seats).  Seat 0 is the console: the machine's displays and everything KeyV and PointerV carry.  Seats 1 to 7 are remote: each is made by a module (RDPServer, one for each connection) with a screen of its own that has no scan-out, and gets its input only from that module.  A login session is attached to at most one remote seat; a task whose session is attached to seat N reads seat N's keyboard buffer, key states, mouse and escape condition (OS_ReadC, OS_Byte 15, 21, 121, 128, 129, 145, 152, OS_Mouse, OS_Word 21, OS_Pointer 2), and the VDU answers OS_ReadModeVariable -1, OS_ReadVduVariables and OS_ScreenMode 1 with seat N's screen, and refuses it a mode change to another size.  Everything else is seat 0, exactly as before: the kernel's threads, the * prompt, the machine's tasks and every session not attached. The reasons that change a seat are for modules only; Input, Destroy and SetMode need the token Create gave.  KernelLib h.seat has the numbers.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &560 | SeatBadReason | EINVAL | Bad OS_Seat call |
| &561 | SeatNotPermitted | EPERM | OS_Seat's changing reasons are for modules |
| &562 | SeatNone | ENOENT | There is no such seat |
| &563 | SeatToken | EPERM | That seat is another module's |
| &564 | SeatFull | ENOSPC | Every seat is in use |
| &565 | SeatMode | EPERM | The screen of a remote seat is its client's: its mode cannot be changed from here |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Create | SAFE | caller | Makes a remote seat with a screen of the size given (modules only). |
| &01 | Destroy | SAFE | caller | Ends a remote seat; its session, if any, is shown nowhere (modules only). |
| &02 | Input | SAFE | caller | Gives a remote seat an event of input from its client (modules only). |
| &03 | ReadInput | SAFE | caller | The next event of input a remote seat was given, for the desktop (modules only). |
| &04 | Attach | SAFE | caller | Shows a login session on a remote seat, or no session (modules only). |
| &05 | Which | SAFE | caller | The seat a task is on. |
| &06 | Info | SAFE | caller | What a seat is. |
| &07 | SetMode | SAFE | caller | Gives a remote seat's screen a new size, the client's (modules only). |
| &08 | Use | SAFE | caller | The calling thread reads input from, and asks the VDU about, the seat given (modules only). |
| &09 | SessionSeat | SAFE | caller | The remote seat a login session is shown on. |
| &0A | StateWord | SAFE | caller | Two words that say, without a SWI, whether any task can be on a remote seat (modules only). |

#### OS_Seat &00: Create

*Makes a remote seat with a screen of the size given (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | bits32 | flags: 0 |
| On entry | R2 (X2) | uint32 | width in pixels, 64 to 8192 |
| On entry | R3 (X3) | uint32 | height in pixels, 64 to 8192 |
| On entry | R4 (X4) | address | the seat's framestore (32 bits a pixel), or 0 for none yet |
| On entry | R5 (X5) | uint32 | bytes from one row to the next, or 0 for width times 4 |
| On exit | R0 (X0) | uint32 | the seat, 1 to 7 |
| On exit | R1 (X1) | bits64 | its token, for Destroy, Input and SetMode |

Its mouse starts in the centre of its screen, two OS units a pixel.

#### OS_Seat &01: Destroy

*Ends a remote seat; its session, if any, is shown nowhere (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the seat |
| On entry | R2 (X2) | bits64 | its token |

#### OS_Seat &02: Input

*Gives a remote seat an event of input from its client (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | uint32 | the seat |
| On entry | R2 (X2) | bits64 | its token |
| On entry | R3 (X3) | uint32 | the kind: 0 key (R4 the low-level key number, R5 1 down or 0 up), 1 character (R4) for the keyboard buffer, 2 the pointer at R4, R5 in OS units from the bottom left of the seat's screen, 3 buttons (R4: bit 0 right, 1 middle, 2 left), 4 wheels (R4 x, R5 y, positive right and up) |
| On entry | R4 (X4) | uint32 | as R3 says |
| On entry | R5 (X5) | uint32 | as R3 says |

The escape character, with escape enabled, raises the seat's own escape condition.  No event is raised and KeyV and PointerV are not called: they are the console's.  The event is kept for ReadInput too.

#### OS_Seat &03: ReadInput

*The next event of input a remote seat was given, for the desktop (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | uint32 | the seat |
| On exit | R0 (X0) | uint32 | the kind, as Input's R3, or -1 for none |
| On exit | R1 (X1) | uint32 | as Input's R4 |
| On exit | R2 (X2) | uint32 | as Input's R5 |
| On exit | R3 (X3) | uint32 | when, in centiseconds of the monotonic time |
| On exit | R4 (X4) | uint32 | events lost since the seat was made, because nobody read them |

#### OS_Seat &04: Attach

*Shows a login session on a remote seat, or no session (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | uint32 | the seat, 1 to 7; 0 takes the session off any remote seat (back to the console) |
| On entry | R2 (X2) | uint32 | the login session, or 0 for none |
| On exit | R0 (X0) | uint32 | the remote seat the session was on before, or 0 |
| On exit | R1 (X1) | uint32 | the session the seat showed before, or 0 |

#### OS_Seat &05: Which

*The seat a task is on.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the task, or 0 for the caller |
| On exit | R0 (X0) | uint32 | its seat: 0 the console |

#### OS_Seat &06: Info

*What a seat is.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |
| On entry | R1 (X1) | uint32 | the seat |
| On exit | R0 (X0) | bits32 | bit 0 it exists, bit 1 it is the console (whose screen the VDU describes), bit 2 a session is attached |
| On exit | R1 (X1) | uint32 | the session attached, or the console's login session for seat 0 |
| On exit | R2 (X2) | uint32 | width in pixels (0 for the console) |
| On exit | R3 (X3) | uint32 | height in pixels |
| On exit | R4 (X4) | address | its framestore, to modules only (0 to programs) |
| On exit | R5 (X5) | uint32 | bytes from one row to the next |
| On exit | R6 (X6) | uint32 | XEigFactor |
| On exit | R7 (X7) | uint32 | YEigFactor |
| On exit | R8 (X8) | uint32 | the count of changes to every seat's screen and session |

#### OS_Seat &07: SetMode

*Gives a remote seat's screen a new size, the client's (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | uint32 | the seat |
| On entry | R2 (X2) | bits64 | its token |
| On entry | R3 (X3) | uint32 | width in pixels |
| On entry | R4 (X4) | uint32 | height in pixels |
| On entry | R5 (X5) | address | its framestore, or 0 |
| On entry | R6 (X6) | uint32 | bytes from one row to the next, or 0 |

#### OS_Seat &08: Use

*The calling thread reads input from, and asks the VDU about, the seat given (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | uint32 | the seat, or -1 to go back to its task's |
| On exit | R0 (X0) | uint32 | the seat it was told to use before, or -1 |

For the Window Manager, which serves every seat, and for the self-test.

#### OS_Seat &09: SessionSeat

*The remote seat a login session is shown on.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &09 |
| On entry | R1 (X1) | uint32 | the session |
| On exit | R0 (X0) | uint32 | the seat, or 0 for none |

#### OS_Seat &0A: StateWord

*Two words that say, without a SWI, whether any task can be on a remote seat (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &0A |
| On exit | R0 (X0) | address | the mask of remote seats with a session attached (bit N for seat N), then the count of changes |

While the first word is 0 every caller is on seat 0.

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/seat.

### OS_BootOrder (SWI &93)

*The start-up order: which discs the board's firmware starts from, read and changed.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Interface.BootDevices 3).  The sources are HAL_BootDevices' (HAL entry 153) numbers; an order is up to eight of them as bytes, first first, &FF after the last.  Every reason but Register is answered by the board's start-up module (BCM2712Start, BCM2837Start, RK3399Start, VirtStart), which registers with Register; with none registered they give BootOrderNone.  Apply, Undo, Recovery and Enable are an administrator's.  KernelLib h.bootorder has the records and numbers.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &570 | BootOrderBadReason | EINVAL | Bad OS_BootOrder call |
| &571 | BootOrderNotPermitted | EPERM | Only an administrator may change the start-up order |
| &572 | BootOrderNone | ENOTSUP | This computer's start-up order cannot be changed here |
| &573 | BootOrderNoRecovery | ENOTSUP | This computer's start-up firmware has no recovery disc |
| &574 | BootOrderKey | EACCES | The start-up order was not confirmed |
| &575 | BootOrderFrozen | EROFS | The start-up firmware will not take a change (it is frozen) |
| &576 | BootOrderFailed | EIO | The start-up order could not be changed |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Read | SAFE | caller | The order now, and the firmware's own words for it. |
| &01 | Plan | SAFE | caller | What changing to an order would do; nothing is written. |
| &02 | Apply | SAFE | caller | Makes the change a plan describes (administrators only). |
| &03 | Undo | SAFE | caller | Puts back the order the last Apply replaced (administrators only). |
| &04 | Recovery | SAFE | caller | Writes to a disc what returns the start-up firmware to its factory state (administrators only). |
| &05 | Enable | SAFE | caller | Enables a source that cannot be disabled again (administrators only). |
| &08 | Register | SAFE | caller | A start-up module offers to answer (modules only). |

#### OS_BootOrder &00: Read

*The order now, and the firmware's own words for it.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | address | 8 bytes for the order |
| On entry | R2 (X2) | address | a buffer for the firmware's words, or 0 |
| On entry | R3 (X3) | uint32 | its size |
| On exit | R0 (X0) | bits32 | flags: bit 0 the firmware will not take a change, bit 1 a change waits for the next start, bit 2 an earlier order is kept |

#### OS_BootOrder &01: Plan

*What changing to an order would do; nothing is written.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | address | the order wanted, 8 bytes |
| On entry | R2 (X2) | address | a boot_order_plan_t, its size word set |

#### OS_BootOrder &02: Apply

*Makes the change a plan describes (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | address | the plan, as Plan gave it |
| On entry | R2 (X2) | uint32 | its key: the plan's CRC-32 (h.bootorder boot_order_plan_crc) |

#### OS_BootOrder &03: Undo

*Puts back the order the last Apply replaced (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |

#### OS_BootOrder &04: Recovery

*Writes to a disc what returns the start-up firmware to its factory state (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | string | the disc, as "FatFS::RECOVERY" |

#### OS_BootOrder &05: Enable

*Enables a source that cannot be disabled again (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | uint32 | the source |
| On entry | R2 (X2) | uint32 | its key (h.bootorder boot_order_enable_key) |

#### OS_BootOrder &08: Register

*A start-up module offers to answer (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &08 |
| On entry | R1 (X1) | address | a boot_order_provider_t, or 0 to withdraw |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/bootorder.

### OS_Security (SWI &94)

*The protections' switches and the programs excepted from them.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

RiscOS-64's own (Doc.Plans.Security; Kernel h.security).  Each protection is a bit of CMOS &103, 0 for on (*Configure SecProgramCode, SecTrace, SecPrivateAreas, SecSafeBoot, SecRemoteDebugKey, SecModuleFaults, ModuleSigning); everything that enforces one reads it when it acts.  An exception is an application or program file, by its full name, that the protections for programs leave as it was before them.  Changing either is an administrator's, and said in the log.  Configure's Security page uses it.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &580 | SecurityBadReason | EINVAL | Bad OS_Security call |
| &581 | SecurityNotPermitted | EPERM | Only an administrator may change the protections |
| &582 | SecurityBadName | EINVAL | An exception is a full name, as ADFS::HardDisc4.$.Apps.!Old |
| &583 | SecurityFull | ENOSPC | There is no room for another exception |
| &584 | ModuleUnsigned | EPERM | The module is not signed, and this computer loads only signed modules |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Read | SAFE | caller | The switches. |
| &01 | Task | SAFE | caller | Whether a task is excepted. |
| &02 | Name | SAFE | caller | Whether a full name (an application or a file in one) is excepted. |
| &03 | List | SAFE | caller | The exceptions. |
| &04 | Add | SAFE | caller | Excepts an application (administrators only). |
| &05 | Remove | SAFE | caller | Ends an exception (administrators only). |
| &06 | Clear | SAFE | caller | Ends every exception (administrators only). |
| &07 | Set | SAFE | caller | Changes switches (administrators only). |

#### OS_Security &00: Read

*The switches.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On exit | R0 (X0) | bits32 | bit n protection n on (0 ProgramCode, 1 Trace, 2 PrivateAreas, 3 SafeBoot, 4 RemoteDebugKey, 5 ModuleFaults); bits 8-9 ModuleSigning (0 Off, 1 Log, 2 Refuse); bit 16 the caller is excepted |

#### OS_Security &01: Task

*Whether a task is excepted.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the task's id, or 0 for the caller |
| On exit | R0 (X0) | uint32 | 1 if it is excepted, else 0 |

#### OS_Security &02: Name

*Whether a full name (an application or a file in one) is excepted.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |
| On entry | R1 (X1) | string | the name |
| On exit | R0 (X0) | uint32 | 1 if it is excepted, else 0 |

#### OS_Security &03: List

*The exceptions.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | address | a buffer, or 0 |
| On entry | R2 (X2) | size | its size |
| On exit | R2 (X2) | size | the bytes needed: each name ending with a zero, then a zero |

#### OS_Security &04: Add

*Excepts an application (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On entry | R1 (X1) | string | its full name |

#### OS_Security &05: Remove

*Ends an exception (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &05 |
| On entry | R1 (X1) | string | its full name |
| On exit | R0 (X0) | uint32 | 1 if it was there |

#### OS_Security &06: Clear

*Ends every exception (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &06 |

#### OS_Security &07: Set

*Changes switches (administrators only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &07 |
| On entry | R1 (X1) | bits32 | which: Read's bits 0-5 and 8-9 |
| On entry | R2 (X2) | bits32 | their new values, as Read gives them |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/security.

### OS_Interrupts (SWI &95)

*Each device's interrupts, who has it, and the work its driver says it has done.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts as the caller had them.
Each reason has its own level, given in its heading.

RiscOS-64's own (Kernel h.irq, "Silent interrupts").  A driver with a polling fallback says with Work what it has finished that its interrupt should have announced; while the device it claimed has had no interrupt at all, the kernel says so once in the log, as "&lt;driver&gt;: interrupt N never came after M transfers: polling", after 32 transfers.  *Interrupts lists what Read gives.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &585 | InterruptsBadReason | EINVAL | Bad OS_Interrupts call |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Work | SAFE | caller | Counts work a device's interrupt should have announced (modules only). |
| &01 | Read | SAFE | caller | A device's interrupts, owner and reported work. |

#### OS_Interrupts &00: Work

*Counts work a device's interrupt should have announced (modules only).* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint32 | the device number |
| On entry | R2 (X2) | uint32 | transfers (or packets, frames, commands) finished since the last call; 0 only names |
| On entry | R3 (X3) | string | the driver's name for the device, as "EtherGEM", or 0 to keep the one given |
| On exit | R0 (X0) | uint64 | the device's interrupts since the start |

#### OS_Interrupts &01: Read

*A device's interrupts, owner and reported work.* SAFE; interrupts as the caller had them.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | uint32 | the device number |
| On entry | R2 (X2) | address | a buffer for two names, each ending with a zero: the owner (the claiming module's title, or the kernel's part), then the driver's name given with Work; or 0 |
| On entry | R3 (X3) | size | its size |
| On exit | R0 (X0) | uint64 | its interrupts since the start |
| On exit | R1 (X1) | uint64 | the transfers its driver has reported with Work |
| On exit | R2 (X2) | bits32 | bit 0 claimed, bit 1 by OS_ClaimDeviceVector, bit 2 said to be polled for want of its interrupt |
| On exit | R3 (X3) | int32 | how many devices there are (HAL_IRQMax, as the kernel uses it) |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/irq.

### OS_CrashLog (SWI &96)

*The facts of each crash since the start, for a crash reporter.*

**Status:** New in RiscOS-64 (number allocated by RiscOS-64; see Doc/Plans/Allocations).

**Safety:** SAFE: runs without the RISC OS lock, and may run on several CPUs at once; interrupts on while it runs.
Each reason has its own level, given in its heading.

RiscOS-64's own (Kernel h.crashlog; Desktop.CrashRep, the desktop's crash reporter, is built on it).  The kernel keeps the last 16 crashes it finds as fixed records: a program ended by a fault it did not handle or by a signal that dumps core, a program that says so itself (the translator, for a 26- or 32-bit program), a module stopped after a fault or a hang (and started again), and a module's OS_Debug 14.  Each record is written where the crash is found, with nothing allocated and no lock taken; nothing is sent anywhere.  A program's records are seen by its owner, its login session and the administrators; the others by anyone.  The record (2048 bytes, version 1) is crashlog_record_t in Kernel h.crashlog.

**Errors:**

| Error | Name | errno | Message |
|---|---|---|---|
| &590 | CrashLogBadReason | EINVAL | Bad OS_CrashLog call |
| &591 | CrashLogBadBuffer | EFAULT | That buffer is not the caller's to write |

**Reason codes** (in R0):

| Reason | Name | Safety | Interrupts | Summary |
|---|---|---|---|---|
| &00 | Read | SAFE | on | Reads the first record kept from a sequence number on. |
| &01 | LastBoot | SAFE | on | Reads the report of the stop the last boot ended in. |
| &02 | LetGo | SAFE | on | The last boot's report has been reported: LastBoot gives 0 from now. |
| &03 | Report | SAFE | on | The calling program has stopped after a fault it caught itself. |
| &04 | Info | SAFE | on | The next sequence, this start's identity and the record's size. |

#### OS_CrashLog &00: Read

*Reads the first record kept from a sequence number on.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &00 |
| On entry | R1 (X1) | uint64 | the sequence to read from (the first record is 1) |
| On entry | R2 (X2) | address | a buffer for the record |
| On entry | R3 (X3) | size | its size, at least 2048 |
| On exit | R0 (X0) | uint64 | the record's sequence, or 0 if there is none yet |
| On exit | R1 (X1) | uint64 | the sequence to ask for next |
| On exit | R2 (X2) | uint64 | how many from R1 on were overwritten before they could be read |

#### OS_CrashLog &01: LastBoot

*Reads the report of the stop the last boot ended in.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &01 |
| On entry | R1 (X1) | address | a buffer, or 0 |
| On entry | R2 (X2) | size | its size |
| On entry | R3 (X3) | uint64 | the offset in the report to copy from |
| On exit | R0 (X0) | uint64 | the report's length, 0 if the last boot did not end in a stop its last words kept |
| On exit | R1 (X1) | uint64 | the bytes copied |

The text *CrashDump writes (Kernel c.lastwords): the report of a CPU found stopped, a fault in the kernel, a spinlock that never came, or no progress (OS_Debug 14), with what led to it and the log's end. Nothing on a board whose HAL keeps no RAM across a reset.

#### OS_CrashLog &02: LetGo

*The last boot's report has been reported: LastBoot gives 0 from now.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &02 |

#### OS_CrashLog &03: Report

*The calling program has stopped after a fault it caught itself.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &03 |
| On entry | R1 (X1) | string | what happened, a line |
| On entry | R2 (X2) | address | its registers, or 0 |
| On entry | R3 (X3) | uint32 | how many: 32-bit words R0 to R15 (R4 bit 0), else 64-bit X0 to X30, SP, PC |
| On entry | R4 (X4) | bits32 | bit 0: a 32-bit ARM program's registers |
| On entry | R5 (X5) | string | the name it goes by (its Wimp task's), or 0 for the task's own |

#### OS_CrashLog &04: Info

*The next sequence, this start's identity and the record's size.* SAFE; interrupts on while it runs.

| | Register | Width | Meaning |
|---|---|---|---|
| On entry | R0 (X0) | uint32 | &04 |
| On exit | R0 (X0) | uint64 | the sequence the next record will have |
| On exit | R1 (X1) | uint64 | a number this start of the machine is known by (random) |
| On exit | R2 (X2) | uint32 | a record's size |
| On exit | R3 (X3) | uint32 | how many records are kept |

**Source:** Sources/Kernel/SWIs (definition); Sources/Kernel/c/crashlog.

