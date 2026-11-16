---
name: the-console-lock-is-the-inner-one
description: "Nothing waits under the console's lock: the display driver's entry never waits (a busy VDU lock queues the run), and the VDU never holds its lock across OS_File, malloc, GraphicsV, service calls or anything that logs; how to read a stopped machine"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-10T12:00:00.000Z
---

**The rule, as built since 09/10/2026** (the section of that date at the
end says how): nothing waits under the console's lock, which masks
interrupts.  The display driver is still entered under it, but its entry
never waits: a busy VDU lock means the run is queued for the lock's
holder.  A writer whose caller had interrupts on waits after the console
is let go, with them on; nothing else waits.  And the VDU never holds its
own lock across OS_File, malloc, GraphicsV, a service call or anything
that logs.  The 04/10 and 05/10 paragraphs below are the history, and
where they state a rule it has been superseded.

04/10/2026.  Found after the machine stopped three times, twice written
off as "intermittent" before it was pinned down.

**The inversion.**  `console_put` used to call the registered display
driver while the caller held the console's spinlock, and that lock masks
interrupts.  The VDU module's `vdu_put` takes a lock of its own.  So:

  - one CPU echoing a typed character: console lock held, interrupts
    masked, spinning for the VDU lock;
  - the thread inside the VDU module: VDU lock held, waiting for the
    console lock, because the kernel logs from anywhere, a page fault
    taken mid-draw included.

Neither can finish, and the CPU with interrupts masked never yields, so
the machine is gone.

**The rule as first written (superseded 09/10/2026).**  The console's lock
was to be the inner one by never entering the display driver while it was
held: `console_put` would queue the bytes per CPU and `console_unlock`
hand the queue over.  That version deadlocked on every boot in the
hourglass self-test and was taken back out; the code went back to calling
the driver under the lock, and the deadlock stayed until 09/10.  What is
built instead is in the 09/10 section: the driver is entered under the
lock and its entry never waits.

**How it was found**, which is the part worth keeping: on the stopped
machine, QEMU's monitor `info registers` gave `PC` in a module's
`ldaxr/stxr` spin and `X30 = &FFFFFF8000014DB8`.  Subtracting the kernel's
base and running `aarch64-elf-addr2line -f -e Sources/Kernel/work/kernel.elf`
on the offset named `console_put` outright, and `X01 = &4D` was the letter
being echoed.  The base was `&FFFFFF8000010000` then; **it is
`&FFFFFF8000018000` now** (the boot log's "the OS header, now at &..."
line says what it is on any build, and that line is the one to read).
`info registers -a` then showed what the other three CPUs were doing.
Module addresses come from the boot log's "started at &80..." lines, or
`*Modules`; a module ELF has symbols, so addr2line works on it too once
the module's base is subtracted.

What was then still open, narrow (closed 09/10/2026): a klog from inside a
VDU operation while the log was drawn on the screen met the VDU module's
own lock again.  Now the log's run is queued for that operation's own
unlock to draw, and nothing waits.

**05/10/2026: that narrow case is real, and a mode change is it.**  The
first `*WimpMode X800 Y600 C16M` stopped the machine every time.  The
thread held the VDU module's lock, went out through GraphicsV to the
driver and down to the firmware, and the kernel logged the remapping on
the way; the log came back into the same module as a character to draw
and waited for the lock its own caller was holding.  `info registers`
showed CPU 0 in `vdu_lock` called from `vdu_put` called from
`console_put`, and the other three CPUs idle in `sched_idle`, which is
what a self-deadlock looks like.

Two fixes then, both since replaced (09/10): `screen_set_mode`
turned the log off the screen for the duration (there is no screen to draw
on between the old framestore going and the new one arriving), and the
VDU clears `w->ready` before it calls the driver, which `vdu_put` looks
at **before** it waits for anything.  The rule to remember: anything that
holds a module's lock while re-entering the OS must first make that
module's "no" path lock-free.

**09/10/2026: what "the rule now" said was not true, and now is.**  The
rule above was written on 04/10, but the code went back to calling the
driver under the console's lock (the hand-over version deadlocked every
boot in the hourglass self-test), with a comment saying the deadlock it
could still meet was recorded rather than papered over.  It met it: the
suite stalled twice on 09/10 at "Desktop: ended", when four desktop tasks
start painting at once.  Task 1.6 had widened the window by making each
OS_WriteN one run under the VDU's lock.  The reading of the code (the
stalls did not reproduce in 25 runs) was a CPU holding the console's lock,
masked, spinning for the VDU's lock in `vdu_put_run`, while the VDU's
holder was inside OS_SpriteOp doing OS_File or malloc (which grows the
RMA and klogs), or had simply been descheduled with interrupts on.

The ordering now, and what holds it:

  - **The console's lock is inner and nothing waits under it.**  The
    driver is still called under it (so screen and port see one order),
    but `put_run` never waits: `vdu_trylock`, and if that fails the run
    is queued (one bounded FIFO, 16 KB and 512 runs, in console order,
    each run with the workspace its writer's output was going to) and
    `put_run` returns how much it took.  Whoever takes the VDU's lock
    draws the queue first; whoever lets it go draws it, releases, and
    looks again (both sides fence, so a run queued in the gap is never
    stranded).  One queue rather than one for each CPU: a thread queued
    on one CPU can write next from another, and per-CPU queues drained
    in CPU order would draw its second run before its first.
  - **Waiting happens after the console is let go, with interrupts
    enabled, or not at all.**  `console_write` (c.console; OS_WriteC and
    the rest, and the kernel's terminal) unlocks, and if the caller's
    interrupts were on (the SWI's SPSR: the writing SWIs themselves run
    masked, so they are turned on for the wait) calls the driver's
    `settle`, which takes and drops the VDU's lock (spin, then sleep on
    OS_Clock 3) so the bytes are drawn before the SWI returns, and offers
    the run again if the queue was full.  A run is queued whole or not at
    all, so a re-offered run cannot have another writer's bytes inside
    one of its VDU sequences; a re-offer that makes no progress (the
    writer holds the VDU's lock itself) is counted and given up.  A masked caller, and the log, never wait: the port has
    the bytes and `console_screen_lost` counts what the screen missed.
  - **The VDU's lock is never held across OS_File, malloc, GraphicsV, a
    service call or OS_CallEvery.**  Sprite files are read into a block
    of their own before the lock and copied in under it (saves copied
    out under it and written after); the column ops get their scratch
    block before it; flips swap through the stack.  OS_ScreenMode and
    OS_CheckModeValid are no longer run under the dispatcher's lock:
    each reason takes it for the module's state only.  The mode change
    clears `ready` under the lock (the "no" path: every drawer checks
    it under the lock and does nothing), lets go, calls GraphicsV, takes
    the lock again and refuses if a driver started or stopped meanwhile
    (a generation count, as a guard); since 10/10 everything that reads
    or changes the mode, a second mode change and a driver start or stop
    included, waits for the change outside the lock, sleeping on
    OS_Clock 3, for up to 2 s, then gives &4F0 (Doc.Interface.Gaps,
    section 13).  A hardware pointer's GraphicsV 5 is deferred to
    `vdu_pointer_tell`, after the unlock.
  - **OS_Byte runs with interrupts masked**, and OS_Byte 106 reaches the
    VDU through Service_UKByte, so it never waits for the lock (10/10):
    it asks for the shape and the lock's next holder puts it in place.
    `vdu_lock` counts any call made masked, and *CPUs prints the count
    with the queue's ("masked waits", which should be 0).  Its spin then
    sleeps on OS_Clock 3 as `wimp_lock` does; OS_Thread 5 is for
    programs and did nothing for kernel threads.
  - **So the 05/10 patch is gone.**  `screen_set_mode` no longer turns
    the log off the screen: a klog from inside the mode change reaches
    `vdu_put_run`, finds `ready` clear, and is not drawn, without
    waiting for anything.

`console_lock_holder` and `vdu_lock_holder` stay, and `test/boot` now
reads them for you: on a timeout it dumps `info cpus`, `info registers
-a` twice, both holder words and every PC and X30 decoded with addr2line
into `stall-dump.txt` beside the log, through a monitor socket it starts
QEMU with.  `c.testconsole` is the liveness self-test for all of this.

Related: [[the-prompt-still-wins-the-keyboard]].
