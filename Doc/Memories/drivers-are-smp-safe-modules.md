---
name: drivers-are-smp-safe-modules
description: 27/09/2026 decision: format drivers, block drivers and FileSwitch are SMP-safe modules; ramfs is a module too, not in the kernel
metadata:
  type: project
---

Filing system (format) drivers, block drivers and FileSwitch are SMP-safe modules. RAMFS too: Andy, 27/09/2026, "ramfs shouldnt be in the kernel". The kernel keeps only the VFS core (see [[storage-linux-style-vfs]]).

**Why:** Andy chose modules for drivers so that porting 32-bit modules and adding filesystems happen in one module world, and wants the kernel lean.

**How to apply:** New drivers go in Sources/ as modules flagged module-is-smp-safe. Milestone 9 stages: 1 VFS core + OS_VFS + vectors, FileSwitch module, RAMFS; 2 ResourceFS; 3 *Run ELF / *RMLoad; 4 block layer + SD + FAT32.
