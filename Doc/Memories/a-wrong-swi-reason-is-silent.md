---
name: a-wrong-swi-reason-is-silent
description: A SWI called with the wrong reason returns success and does nothing; QEMU at ~400% CPU means something is spinning that meant to sleep
metadata:
  node_type: memory
  type: feedback
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-05T01:13:43.617Z
---

05/10/2026. The desktop locked up with five tasks on four CPUs, and had
felt slow for days before that. The cause was one number.

`wimp_lock` spins briefly and then sleeps, so a waiter hands the CPU back
to whoever holds the lock; the Wimp's poll idles the same way between
events. Both asked for that sleep with

    _swix(OS_Thread, _INR(0, 1), 4L, 100000L);   /* "a tenth of a ms" */

**OS_Thread reason 4 is Self**, which reads the calling thread's id and
returns at once. The sleep is `OS_Clock 3`. So every waiter had always
spun at full speed and every idle task had burned a core, for as long as
the desktop had existed. The comment above the code even described the
failure the sleep was there to prevent ("it stopped the desktop dead the
first time a third task was started") while the fix it described was
never running.

**What makes this class of bug nasty:** the call succeeded. No error, no
warning, no log line. The code reads correctly, the comment says what was
intended, and the only symptom is a behaviour that never happens. Reading
it again does not help, and I read it several times.

**How to apply.**

  - When calling a SWI by reason number, check the reason against
    `Sources/Kernel/SWIs`, which is the single description of every OS
    SWI. The name in the comment is not evidence; the table is.
  - **QEMU at 300-400% CPU is a diagnosis**: four vCPUs pinned means
    something is spinning. An idle RiscOS-64 desktop sits around 40%.
    `ps -o %cpu= -p <qemu>` answers it in one command, before any
    register dumps.
  - Three CPUs stopped at the *same* PC inside a module, with the fourth
    elsewhere, is a spin lock whose holder is not running. The PC decodes
    through the module's base from the boot log, as
    [[the-console-lock-is-the-inner-one]] describes.

Related: [[the-console-lock-is-the-inner-one]] and
[[drive-the-ui-before-handing-it-over]].
