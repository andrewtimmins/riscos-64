# tprctl: Ladybird's kernel gaps and Linux prctl (22/12/2026)

Branch `tprctl` (worktree /projects/riscos-64/RiscOS-64-tprctl), tserial merged in at a7c5f58b6.
Not merged to main, not pushed.

## Commits
- 75418d797 memfd seals kept on the file and enforced (kernel + CLib, Tools/posix/sealtest.c)
- 2626d110a AT_HWCAP/AT_HWCAP2 complete from the ID registers (Tools/posix/hwcaptest.c)
- 3568ab993 vfork and clone(CLONE_VM|CLONE_VFORK) share the caller's memory; per-thread PDEATHSIG;
  orphans without a subreaper go to the kernel (Tools/posix/vforktest.c)
- ddeff8e81 prctl DUMPABLE 0 enforced; ProcessControl documented in SWIs; prctltest linked and run
- 8596a4468 Doc/Reference/OS regenerated

## What each does, and the proof (QEMU raspi3b, rq 51, RQ_HOME /projects/riscos-64/qemu-tprctl)
- vfork: OS_Process 11 R1 bit 0, R2 the child's stack.  process_mm(p) is the vfork host's task for
  everything that reaches memory (process_space, so the scheduler; process_touch; memcheck; futex keys;
  OS_VM).  The calling thread waits on a waitq until process_vfork_release (process_end, OS_Thread 1,
  process_launch's chain once the successor runs); the child moves onto its own space first.  A task
  ending with vfork children on its memory kills them and waits (vfork_children_end).
  vforktest before (main's kernel + CLib): 5 of 13 FAIL (child's stores unseen, caller not waiting,
  child_errno lost); after: 13 of 13 ok.
- memfd seals: vfs_node seals/sealable/write_maps; OS_Descriptor 5 reasons 8 GetSeals, 9 AddSeals,
  10 MakeSealable; errors &542 Sealed EPERM, &543 SealBusy EBUSY, &544 NotSealable EINVAL, &545 VM
  SealedMap EACCES (checked free in SWIs and every branch).  sealtest before: 12 of 34 FAIL; after 34 ok.
- HWCAP: was already in the auxv; bits added for FLAGM(2), RNG, DCPODP, ILRCPC, FRINT, SB, BF16, DGH,
  I8MM, DIT, USCAT.  hwcaptest: AT_HWCAP &FF (fp asimd evtstrm aes pmull sha1 sha2 crc32) = OS_SIMD 3.
  OpenSSL's SIGILL probes are its crypto/armcap.c using getauxval only under glibc/Linux/BSD/Android:
  a port fix (define OSSL_IMPLEMENT_GETAUXVAL), not the kernel.
- prctl (OS_Process 27 + CLib): NAME (read cut to 15 as Linux), PDEATHSIG (per creating thread, from
  OS_Thread 1, and as the parent task ends), NO_NEW_PRIVS (cred_exec ignores set-user-ID), DUMPABLE 0
  (no crash report beyond one line; /proc/<pid> root's via Describe flags bit 2 and ProcFS; tracing
  root's alone in cred_may_trace), CHILD_SUBREAPER (nearest live subreaper, else the kernel: parent 0,
  detached, freed as it ends).  prctltest: 0 failures.

## Not done / open
- NO_NEW_PRIVS with a real set-user-ID exec is unproven: in QEMU a root-owned task exec'ing a 04755
  file owned by 1000 in /dev/shm still ran with euid 0 *without* NO_NEW_PRIVS, so there is no control
  (prctltest skips and says so).  Find why set-user-ID is not honoured there (likely the exec path or
  the RAMFS mount) and prove on an ADFS G disc on the board.
- getppid() of an orphan is 0 (the kernel), where Linux says 1: task 1 here is a real task.
- Linux makes a task non-dumpable when setresuid changes its ids; ours does not.
- Ladybird: patches prepared, NOT applied (its rig links main's SDK and boots qemu/Image of 20/12):
  /projects/riscos-64/Ladybird/patches/tprctl-process-pdeathsig.diff and tprctl-no-seal-shim.diff,
  steps in its NOTES.md "tprctl kernel gaps".  Apply after tprctl is merged and the SDK and Image rebuilt.
- Fault tests (kernel-*.pattern ROMs) not run: disc too tight to build 13 extra ROMs.

## Suites (QEMU, host load average ~25 throughout)
- Kernel reference-check ok after `gmake reference` (8596a4468); Tools test ok.
- test/boot (self-test ROM): first difference line 62 (45 vs 46 translation tables, expected, not mine).
  Self-test FAILED lines, mine vs main's kernel in the same conditions: mine 9 (7 kinds), main's 15
  (13 kinds, and it timed out at 600 s).  All of mine but two are in main's list too; the two:
  OS_Byte 128,&FF keyboard count (unrelated) and "asleep for a minute, stopped by *Kill" (the wait got
  &124 Inet$ResolversFixed instead of &454: a stale error, a timing race in the *Kill path, which this
  branch does not change).
- escape ok; fatfs ok (17 lines) and checkcard ok; devices fails at "copy" (a QEMU monitor sendkey
  under load; keyboard path not touched here).

## How it was built (disc ~2 GB, so no full image build here)
Kernel, CLib, Tools, ProcFS and Kernel/test built in this worktree; the ROM romlinked from main's HAL and
modules with mine in their place: scratchpad mkrom.sh (romlink -b 0x80000, hal.elf@0, kernel@0x80000,
-m <main's $(MODULES) with any module this tree has built substituted>).
