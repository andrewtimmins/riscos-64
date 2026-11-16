---
name: tasks-model
description: 27/09/2026: every program is a task (process id); OS_CLI from a program chains as on 32-bit; " { & }" / *Spawn run in the background; *Tasks lists all, *Kill any (ask, -Force), *Wait parent only
metadata:
  type: project
---

Andy's decisions, 27 Sep 2026, made in steps:

- "i guess we should keep this the same": OS_CLI of a program from a program chains, as on 32-bit RISC OS. The new program takes the caller's place.
- "it would be nice to allow us to run tasks in the background etc, we're aiming for posix compatability here ... keeping compatability with older code". Background running uses " { & }" at the end of an OS_CLI line (braces were redirection, where "&" meant nothing) and *Spawn. A bare trailing "&" is not used, because "&" is the URD and hex prefix in RISC OS. A POSIX shell will have its own "&".
- "if we're doing a *kill then we should open this up to all tasks ... jobs should be *tasks ... how linux/un*x behaves", then "perfect lets go":
  - *Tasks lists every task, like ps.
  - *Kill <id> asks the task to stop: it gets the error &454 through its error handler. *Kill -Force ends it at once.
  - *Wait and OS_Process 2 work only for the task's parent.
- The SWIs are OS_Process 1 Start (how: 0 as the caller, 1 wait, 2 background), 2 Wait, 3 Kill, 4 Enumerate and 5 Identify. OS_FSControl 4 takes R2 as how.

- 27 Sep 2026, later: the full program interface is designed in Doc/Interface/Programs (OS_Thread &82, OS_Futex &83, OS_Signal &84, OS_Clock &85, OS_VM &86, OS_Descriptor &87, OS_Path &88, plus OS_Process extended). The rule, in Andy's words: "we cant go bodging shit into a c library later and claiming posix compatability". Every POSIX service must be a kernel service, done the RISC OS way.
- Andy's answers: Escape keeps its meaning (it ends the foreground program; for POSIX programs it is SIGINT) and there is no stop key; epoll; discs appear as /FSNAME/DiscName, and a filing system without disc names as /FSNAME; chaining keeps the task id (exec semantics).

**Why:** Andy wants compatibility with 32-bit RISC OS kept, plus Unix-like multitasking for POSIX.

**How to apply:**
- Sys$ReturnCode is set by the waiter, never by OS_Exit.
- The temporary filing system (*fs:command) belongs to each thread.
- Wimp_StartTask and posix_spawn will be built on Start with how 2.
- See [[riscos-64-is-64-bit-only]] and [[sdk-is-stock-gnu-plus-tree]].
