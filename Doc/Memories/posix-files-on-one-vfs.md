---
name: posix-files-on-one-vfs
description: 27/09/2026: step 4 slice 1; OS_Descriptor and OS_Path are POSIX's front end on the same VFS as FileSwitch; /FSNAME/DiscName; POSIX mode and RISC OS access are derived from each other, never stored twice
metadata:
  type: project
---

Step 4's first slice, built 27 Sep 2026.

- **Two front ends, one VFS.** OS_Descriptor (&87) and OS_Path (&88) are
  POSIX's; FileSwitch is RISC OS's. A file written through one is read
  through the other, which a self-test checks both ways round.
- **Names**: "/" is made up by the kernel and lists the mounts;
  /RAM/RamDisc0, and /Resources where a filing system's one disc has no
  name (VFS_MOUNT_NO_DISC_NAME). Each task has its own current
  directory; RISC OS's CSD stays FileSwitch's, for the machine.
- **POSIX mode and RISC OS access are the same thing said two ways** and
  are derived from each other, never stored twice: owner read/write are
  bits 0 and 1, everyone else's are bits 4 and 5. Creating a file with
  access 0 makes one RISC OS refuses to open, which is how this was
  found.
- OS_Path and OS_Descriptor are **for programs only**, so kernel
  self-tests cannot call them: those checks go in TestProg.
- The C library gained `<unistd.h>` and stdio's files. `put_locked` in
  c.stdout had to learn about file-backed FILEs, or fprintf to a file
  went to the console.

**Why:** everything else in POSIX waits on descriptors, and the terminal
module stays dormant without them.

Slice 2, pipes (27/09/2026): OS_Descriptor 9 gives a pair with a 4 KB
buffer; reads and writes wait and are interruptible like every other
kernel wait; SIGPIPE and EPIPE with nothing reading, which closes step
2's last gap. Pipes keep a global list so a blocked thread can be woken
when its task is stopped — a wait that nothing can reach is a hang.

Slice 3, waiting on many (28/09/2026): an event queue (OS_Descriptor 10
to 12), plus timers (13, 14) and signals (15) as descriptors, so one wait
covers everything; this closed step 3's timerfd. **A waiter needs a
record of its own**, as futexes have: linking waiters by `thread->next`
collides with the scheduler's sleep list, which uses the same field, and
corrupted it — six failures in the *threads* self-test, nothing to do
with descriptors.

Slice 4, the terminal through descriptors (28/09/2026): OS_Descriptor 16
passes a POSIX termios block to the terminal driver **without looking
into it** — the kernel knows only the size. VINTR and OS_Byte 220 stay
one setting, tested from both sides.

**Verify with the full boot.input session, never the short one**: the
short input ends before the self-tests finish, so failures never appear
and a pass means nothing.

**How to apply:** still to come in step 4: openat, eventfd,
links and the POSIX attributes the VFS does not keep.

Regenerate boot.expected **last**, after the source has settled: doing it
before a TestProg change compares a new program against an old
expectation, which looks like nondeterminism and is not. See [[terminal-is-a-module]] and
[[storage-linux-style-vfs]].
