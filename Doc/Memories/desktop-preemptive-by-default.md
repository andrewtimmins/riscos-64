---
name: desktop-preemptive-by-default
description: "RiscOS-64's desktop is pre-emptive by default; cooperative is only what translated 32-bit tasks get"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-01T16:45:50.710Z
---

01/10/2026, Andy: "id like our new modern pre-emptive environment to be the
default with the older cooperative/32bit stuff the translated stuff". This
reverses what Doc/Kernel/Architecture originally said. How a task started
decides its model, not what it asks for: a native AArch64 task is pre-emptive,
a translated task is cooperative, and Wimp_Initialise's version number keeps
its 32-bit meaning and chooses nothing.

The split for who writes what: the Wimp, ColourTrans, SpriteExtend, Draw and
the Font Manager are ours in C; 32-bit *applications* run on top via the
translator; no 32-bit module is translated into the middle of the OS.

The consequence that drives the work: no task draws on the screen. Each window
has its own sprite buffer, the task draws into it with output switched to a
sprite, and the Wimp composites. That is why the VDU module's output state has
to become per thread rather than per module.

**Why:** cooperative multitasking is the most visible way RISC OS is old, and
a pre-emptive kernel buys nothing while the desktop serialises everything.

**How to apply:** the full fourteen-step worklist is Doc/Interface/Desktop;
don't re-derive it. See [[tasks-model]] and [[hal-and-kernel-are-ours]].
