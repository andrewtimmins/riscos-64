---
name: storage-linux-style-vfs
description: 26-27/09/2026 decision: storage is Linux-style; kernel keeps only the VFS core (later page cache, block layer); FileSwitch module is the RISC OS front end via file vectors; drivers are modules; no FileCore
metadata:
  type: project
---

Storage is layered like Linux. Recorded in Doc.Kernel.Architecture "Storage" (Decided) and milestone 9.

- Kernel: the VFS core only (mounts, nodes, open files, locking; later the page cache and block layer), reached by modules through one privileged SWI, OS_VFS, which checks caller memory as the program sees it.
- FileSwitch module (Sources.FileSys.FileSwitch, SMP-safe): all RISC OS filing: names, CSD/Lib, file types, handles 1-255, OS_File etc. (the kernel routes them via FileV, FindV, GBPBV, ArgsV, BGetV, BPutV, FSCV), *Cat and the file commands. POSIX layer later, on the same core.
- Format drivers (RAMFS, ResourceFS, FAT, exFAT, ext4 pending) and block drivers (SD, USB) are SMP-safe modules. The device gives the RISC OS filing system name (SDFS::Card), whatever the format.
- FileCore is NOT carried over: Andy, 27/09/2026, "filecore is old 80s technology". ADFS formats maybe one optional driver much later.

**Why:** Andy, 26/09/2026: "a much more modern, linux style system"; 27/09/2026 objected when I put the RISC OS layer in the kernel ("shouldnt that be on its own outside of the kernel?"), asked how Linux does it, then approved this split.

**How to apply:** Never put RISC OS filing semantics in the kernel. See [[drivers-are-smp-safe-modules]].
