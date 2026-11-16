---
name: modules-have-no-threads
description: 27/09/2026: OS_Thread is programs-only, so a module cannot use thrd_create; a module that needs work done off the caller's thread uses OS_CallEvery, whose routine runs in the kernel's timer thread
metadata:
  type: project
---

Found while building the Debugger module (step 3a, 27 Sep 2026).

- **OS_Thread refuses modules** ("OS_Thread is for programs' threads"),
  so CLib's `thrd_create`, `mtx_*` and the rest of <threads.h> are not
  available to module code. There is no SWI for a module to make a
  kernel thread.
- **The way a module gets work done off the caller's thread is
  OS_CallEvery** (step 3). Its routine runs in the kernel's timer thread,
  holding the RISC OS lock, never at interrupt time, which is exactly
  what a module needs for anything that may block or print.
- A module that needs a lock of its own uses a plain atomic spin on a
  word, not a mutex: `mtx_*` is built on OS_Futex, which is also
  programs-only.

**Why:** the kernel's thread and futex interfaces are deliberately the
POSIX ones, for programs at EL0. Modules are kernel-side and use RISC
OS's own mechanisms.

**How to apply:** if a module seems to need a thread, reach for
OS_CallEvery first. If something genuinely needs a module-owned thread
later, that is a new kernel interface and a decision for Andy. See
[[deadlines-in-hardware]] and [[debugger-is-a-module]].
