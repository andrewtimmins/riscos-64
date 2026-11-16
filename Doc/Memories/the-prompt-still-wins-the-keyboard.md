---
name: the-prompt-still-wins-the-keyboard
description: "The desktop takes the console's keyboard while anything has the caret and the kernel's * prompt yields; there is deliberately no F12"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-04T18:43:02.234Z
---

04/10/2026.  **Done**, and what follows is why it is arranged this way.

**What was wrong.**  There is one console input buffer in the kernel
(Kernel c.input).  The Wimp takes keys from it with OS_Byte 129 (timeout
0) from whichever task's `Wimp_Poll` runs the input pump, a hundred times
a second.  The `*` prompt left over from the boot was **blocked** in the
same buffer, and a blocked reader is woken the moment a byte arrives, so
it got there first nearly every time: typing into a writable icon landed
only in the gap while the prompt was busy with a command, which is what
made it look intermittent.

The foreground group did not settle it by itself, because the gate in
`input_read` is `p != NULL && timeout != 0 && p->pgid != foreground` and
the prompt reads with no task of its own.  It has a gate of its own now.

**What it does now.**  The Wimp claims the console's foreground for the
caret owner's group with `OS_Terminal 8` (naming terminal 0 outright,
since the pump runs in whichever task polled), and gives it back when the
caret leaves.  The kernel's prompt reads only while that group is 0.

**Escape needs its own handling.**  The console's interrupt character is
RISC OS's escape, so what arrives is the escape *condition*, not a key in
the buffer: the Wimp takes it in the pump (`OS_Terminal 3,1`) and drops
the caret.  Waiting for it in the key loop would wait for a byte that
never comes, and the desktop would keep a keyboard nobody could get back.

**Andy decided there is no F12** (04/10/2026): the prompt is always on the
serial line, a task window is the better command line inside the desktop,
and without F12 the Wimp only needs the keyboard while something has the
caret, which is what keeps `test/boot.input` working.  F12 comes back
when the machine has a screen and keyboard and no serial line.

Related: [[the-desktop-and-the-prompt-share-one-console]].
