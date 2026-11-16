---
name: signals-are-linux-shaped
description: "27/09/2026: OS_Signal uses Linux's AArch64 numbers, actions, siginfo and rt_sigframe verbatim so musl needs no translation; RISC OS Escape and *Kill behaviour is kept for tasks that do not use signals"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-09-27T17:55:27.968Z
---

Step 2 of Doc/Interface/Programs, built 27 Sep 2026.

Decisions that are not obvious from the code:

- **Everything a signal touches is laid out exactly as Linux's is on
  AArch64**: the numbers, `k_sigaction` (handler, flags, restorer, mask,
  in that order), the 128-byte `siginfo_t`, `stack_t`, and the handler's
  block (`rt_sigframe`: siginfo, then a ucontext with `uc_mcontext` at
  offset 176). The point is that musl, in step 6, needs no translation
  layer. CLib's own `struct sigaction` is therefore the kernel's block,
  not glibc's different field order.
- **A signal set is a 64-bit word in one register**, not a pointer to an
  opaque type, because a register holds it. `sigset_t` in CLib is
  `unsigned long`.
- **RISC OS behaviour is the default, not a compatibility mode.** Escape
  stays the escape condition and goes to the escape handler unless the
  task has an action for SIGINT or asks with OS_Signal 8. The C library
  deliberately does *not* ask at start-up, so a program that knows
  nothing of signals behaves exactly as before. *Kill keeps its errors:
  SIGTERM and SIGKILL give "Stopped by *Kill" (&454) through the error
  handler; any other signal that ends a task gives &47E.
- **A signal is acted on when it is sent**, not when it is delivered, if
  nothing of the program's would run for it. Otherwise a task stuck in a
  loop could not be stopped or ended.
- **Faults become signals only when the task has a handler** for that
  signal and doesn't block it; otherwise they go to the RISC OS error
  handler as ever, and only the status records the signal. Tests of the
  fault path use made-up exception frames for the mapping, and a
  breakpoint (BRK) for the end-to-end case: never a program that faults
  on memory on purpose (see the classifier stops in this project).
- **A keyboard read from outside the console's foreground group is
  SIGTTIN**, which stops the reader until *Fg. This replaced the old
  behaviour, where a background task just waited.

**Why:** Andy's rule is that POSIX must be a kernel service, not a
library fake ("we cant go bodging shit into a c library later and
claiming posix compatability"), and that 32-bit RISC OS software keeps
working unchanged.

**How to apply:**
- Never take the task's lock twice: the wake path (c.signal's `rouse`)
  runs under it, so it ends joins and signal waits in place rather than
  calling `process_interrupt`.
- A wait that can be woken needs a generation counter, not just a
  re-scan, or the wake is missed (c.process's `child_news`).
- See [[tasks-model]] and [[run-every-test-after-shared-changes]].
