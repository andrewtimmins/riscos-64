---
name: debugger-is-a-module
description: 27/09/2026: the debugger is its own SMP-safe module (RISC OS commands + GDB remote stub) on a small kernel OS_Debug &89; built after step 3; *Continue is the Debugger's
metadata:
  type: project
---

Andy, 27 Sep 2026: "we probably should add a debugger - but not in the
kernel; as its own module".

- The kernel gives only OS_Debug (&89): attach/detach a task, debug
  events (BRK, step, watchpoint, unhandled fault) delivered in a module
  thread with the task stopped, read/write a stopped thread's registers
  (mcontext layout) and the task's memory, resume or single-step, and
  per-thread hardware breakpoints and watchpoints.
- The Debugger module does the rest, with both front ends Andy chose:
  RISC OS's commands (*Memory, *MemoryI, *BreakSet, *BreakClr,
  *BreakList, *Continue, *ShowRegs) and a GDB remote stub over serial
  (network later).
- An attached debugger sees a breakpoint before the program's SIGTRAP
  handler (as ptrace does).
- *Continue belongs to the Debugger, as on RISC OS; step 2's SIGCONT
  *Continue was removed, *Bg does that job.
- Built 27/09/2026, complete: OS_Debug's twelve reasons, and the module
  with its commands, an AArch64 disassembler (*MemoryI) and a GDB remote
  stub (*GDB).
- **Each debugger needs a handle** (OS_Debug Attach gives one, passed in
  R8 by every other reason). Without it two debuggers silently steal each
  other's events: the module's polling ticker took the self-test's. The
  handle goes when its last task does.
- A planted breakpoint stops every time round: *Continue restores the
  task's instruction, single-steps it (OS_Debug 8 with 1), then plants
  the BRK again behind it.
- Writing to a task's *code* must not require the task to be able to
  write it: the kernel writes through its own mapping, as ptrace does.
- *GDB takes the console, since the HAL has one serial line; it gives it
  back on detach. A second line or the network would avoid that.
- The module has no thread: it collects events with OS_CallEvery, see
  [[modules-have-no-threads]].

**Why:** RISC OS's Debugger has always been a module; the kernel stays
small, and the SDK is stock GNU, so GDB must work.

**How to apply:** build it the way step 2 went (spec first, small files,
cooperative test targets only) — see [[signals-are-linux-shaped]] and
[[drivers-are-smp-safe-modules]].
