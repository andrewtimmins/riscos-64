---
name: the-desktop-and-the-prompt-share-one-console
description: "The Wimp and the * prompt write down one serial console; every piece of console state the Wimp touches has to be per thread, and the CLI tests need a ROM with no boot sequence"
metadata:
  type: project
---

02/10/2026: the machine now boots into the desktop (SystemRes.Boot, run by
the kernel before the * prompt).  Making that work turned up four faults,
all from the desktop and the prompt sharing one console:

  - The "my output does not go to the port" flag (OS_Screen 4) was one
    flag for the machine.  The Wimp turns it off around its own drawing,
    and with four tasks compositing one of them is nearly always inside
    that bracket, so the prompt's output went in the bin too.  Per thread
    now (Kernel h.thread, quiet_port).

  - console_put asked the VDU-sequence filter about every character
    *before* deciding whether it was going to the port.  A sequence that
    was being discarded anyway still counted out the next few bytes, and
    those belonged to whoever wrote next.  That is why "Supervisor" came
    out as "pervisor", and why the test harness, which waits for that
    word, never started typing.  The order is the fix, not more state.

  - Desktop tasks were children of the * prompt, so a plain *Wait waited
    for tasks that never end.  They start detached now
    (PROCESS_ATTR_DETACHED, OS_Process Start attribute bit 4).

  - The console's input buffer was 256 bytes with no flow control, so
    anything pasted was truncated.  8 KB now.

**Why:** every one of these was invisible until the desktop ran from
boot, and every one of them would have bitten a person using the serial
console with a desktop up.

**How to apply:** the CLI tests run against `work/test-prompt/kernel8.img`,
the same ROM without the Boot module, because testing the command line
with a desktop on top of it tests neither.  The shipped image boots to
the desktop.  Before blaming the desktop for being slow, count: a
composite counter in *TaskInfo showed four composites in twenty seconds,
so the compositor was never the problem, and the "ten times slower" I
asserted was a test timeout misread.  See
[[regenerate-boot-expected-from-the-main-boot]] and
[[check-the-screen-not-the-code]].
