# tprctl: Linux prctl process controls (WIP, 20/12/2026 06:2x)

Branch `tprctl` from main f79d4ec1b, worktree /projects/riscos-64/RiscOS-64-tprctl.
Not merged, not pushed.

## Done
- Doc/Interface/Programs: OS_Process 27 ProcessControl (above "Groups and sessions"),
  and OS_Thread 11's read form for PR_GET_NAME. Doc/Plans/Allocations records 27
  (checked free in every local branch's c/osprocess).
- Kernel:
  - h/process: process_t fields pdeath_signal, no_new_privs, undumpable, subreaper;
    prototypes process_control_swi, process_parent_ended.
  - c/prctl (new, in GNUmakefile after osprocess): the SWI. R1 control (0 pdeathsig,
    1 no_new_privs, 2 dumpable, 3 subreaper), R2 0 read / 1 set, R3 value -> R0.
  - c/osprocess: case 27.
  - c/process: process_end calls process_parent_ended (before Service_ProcessEnded,
    not for a chained task); process_parent_ended (end of file) sends each live
    child's pdeath signal outside the ids lock and reparents children to the nearest
    live subreaper ancestor, then process_wake_child_waiters. launch's chain block
    carries subreaper, and pdeath/undumpable unless cred.exec_set (setuid chain).
  - c/fork: child inherits no_new_privs and undumpable; pdeath and subreaper cleared.
  - c/cred cred_exec: no_new_privs blocks set-user-ID/set-group-ID; inherited.
  - c/osthread: OS_Thread 11 with R2 0, R3 16-byte buffer reads the name.
- CLib sys_thread.c: SYS_prctl -> prctl_(): SET/GET_NAME, SET/GET_PDEATHSIG,
  SET/GET_NO_NEW_PRIVS, SET/GET_DUMPABLE, SET/GET_CHILD_SUBREAPER; others EINVAL.
- Tools/posix/prctltest.c: one check per option (fork inheritance, pdeath delivery
  plus subreaper reparenting via a grandchild, EINVAL cases).

## Compiled, nothing run
- Kernel c/osprocess, prctl, process, fork, cred, osthread compile with the kernel's
  own flags (-Werror) against main's work/inc plus this branch's headers (by hand
  into the scratchpad; the worktree has no work/ yet).
- CLib sys_thread.c compiles with musl's flags; prctltest.c passes -fsyntax-only on
  the SDK headers. No link, no image, no QEMU, no board, no suites.

## Untested / open questions
- Order checked for c/environment ~1055-1083: cred_exec runs before process_launch,
  so the chain block sees cred.exec_set. Confirm the other start path (~670-719)
  also calls cred_exec before launch.
- PDEATHSIG is task-level: Linux sends it when the *thread* that made the child ends.
  Follow-up: record the creating thread id in process_t (fork/start) and fire from
  thread exit too.
- No subreaper -> orphan keeps its dead parent's id (unchanged behaviour); Linux
  reparents to init. Decide whether the kernel should reparent to 0 / detach.
- Dumpable 0 not enforced (crash dump, OS_Debug attach).
- prctltest's setuid exec case is a TODO.

## Next steps (in order)
1. `gmake` the Kernel and CLib in this worktree (needs disc: ~4 GB free on / at 06:18).
2. Build prctltest with Tools/mk/sdk.mk flags + riscos64.specs; run it.
3. Memory rule "run every test after shared changes": clean rebuild, all suites
   (kernel *SelfTest, host tests, Tools/posix run), then QEMU, then the board.
4. Remove Ladybird's EINVAL tolerance for prctl(PR_SET_PDEATHSIG) in
   /projects/riscos-64/Ladybird src LibCore/Process.cpp once this is in.

## Next on this branch after prctl (Andy approved 20/12; not started)
1. clone(CLONE_VM|CLONE_VFORK): the child appears to get a copy, not shared memory
   (Ladybird's parent never saw the error the child wrote). Write a small probe
   first to prove it (child writes a word, parent reads after vfork returns), then fix.
2. memfd seals: fcntl F_ADD_SEALS / F_GET_SEALS give EINVAL. Keep seal bits per memfd
   and enforce F_SEAL_SHRINK / GROW / WRITE / FUTURE_WRITE / SEAL (refuse ftruncate,
   write and writable shared mmap as the seals say). Then remove Ladybird's shim
   /projects/riscos-64/Ladybird/toolchain/shims/fcntl_seals.c (claims all seals).
3. auxv: check the kernel passes AT_HWCAP / AT_HWCAP2 with the real CPU features
   (OpenSSL falls back to SIGILL probing without them); fix if not.
