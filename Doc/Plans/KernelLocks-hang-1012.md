# Pinebook lock-up on the tinst TryBoot kernel (10/12/2026)

Kernel: origin/ticons + ttheme (with tmutex 05698de1c: mutex hand-over, RISC OS lock
queue, deferred SWI faults) + tufs.  Board: Pinebook Pro, TryBoot at 12:10.

Trigger: at about 175 s of uptime, VS Code, LibreOffice and GIMP were started with
*Filer_Run one after another.  About 20 s later the kernel's stall report fired and the
machine reset itself (U-Boot started again; "SD UHS: ... power cycled" is the reset path).

Dump: Backups/serial/pinebook-1012-hang-1215.txt (full serial log:
Backups/serial/pinebook-1012.log).

What the dump shows:

* CrBrowserMain (&6FD) says it is blocked for kernel mutex &FFFFFE00003160E8 held by
  thread &7AB; CrRendererMain (&7AB) says it is blocked for the same mutex
  &FFFFFE00003160E8 held by &6FD.  Each names the other as holder of one mutex.  That is
  impossible unless the holder field is stale or a hand-over gave the mutex to a waiter
  that was not waiting.  This is the code tmutex changed.
* Thread &30F (Pinboard) was "running on CPU 1" for more than 16 s with the Wimp's lock
  (taken at &807CC4A0, ticket 56307); about 20 threads queued behind it for 6 to 16 s.
* A thread (&738) was blocked for a kernel mutex held by &4A in ADFS; the reclaimer was
  "blocked for memory to give back".  Memory and SD pressure from three big GUI apps may
  also play a part.

Open: addr2line and nm against Sources/Kernel/work/kernel.elf gave nonsense for the dump
PCs (say_threads, timers_watch, ...): the kernel's load offset must be worked out first
(the ELF is linked at 0, the dump shows &FFFFFF80000xxxxx).  The stack of &30F was not
resolved.

Action taken: tinst backs tmutex's kernel commit out (ccf6cf72f), keeps 699e7c201
(*IconSprites outside the Wimp lock).
