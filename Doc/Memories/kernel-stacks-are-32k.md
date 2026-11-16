---
name: kernel-stacks-are-32k
description: "Kernel thread stacks are 32 KB with a 32 KB guard; nested * commands need it, and the vectors test bit 15"
metadata:
  node_type: memory
  type: project
---

02/10/2026: `STACK_SIZE` went from 16 KB to 32 KB and `STACK_SLOT` from
32 KB to 64 KB (`Sources/Kernel/h/memmap`), and the overflow check in
`Sources/Lib/AArch64/s/vectors` moved from `tbnz x0, #14` to `#15`.

A `*` command may run a command, which may run another. The boot does
exactly that: the boot action runs `!Boot`, which is an obey file, whose
lines are commands. 16 KB was not enough and the `*` prompt's stack
overflowed in the middle of MessageTrans building an error.

The other half of the lesson: a module's command runs on the *caller's*
stack. The Obey module's first version had 5 KB of local buffers and blew
the stack on its own; its buffers are now malloc'd, and so are
FileSwitch's in `bootup_fs`.

**Why:** both numbers are a contract between the kernel and the AArch64
library, and changing one without the other silently breaks overflow
detection.

**How to apply:** keep per-frame locals small in anything reachable from
`OS_CLI`; if a stack overflow report names a module, look at its locals
before anything else. See [[boot-sequence-is-riscos-shaped]].
