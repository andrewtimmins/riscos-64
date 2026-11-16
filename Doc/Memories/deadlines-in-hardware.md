---
name: deadlines-in-hardware
description: 27/09/2026: step 3 built; all kernel deadlines are monotonic ns, soonest set in CPU 0's virtual timer (HAL timer 4, taken by the kernel); timer work runs in a timer thread; CPU-time timers charged with measured time
metadata:
  type: project
---

Step 3 of Doc/Interface/Programs, built 27 Sep 2026.

- Every deadline (sleep, timed wait, timer) is nanoseconds on the
  monotonic clock. The soonest is set one-shot in **CPU 0's virtual timer,
  the HAL's timer 4**, which the kernel now owns: it is no longer free for
  drivers (5 to 7 still are). No new HAL entries were needed:
  HAL_TimerSetPeriod(time left) acts as one-shot if it is set again (or
  to 0) when it fires, never HAL_TimerIRQClear. Other CPUs ask CPU 0 by
  IPI. The tick still looks, as a backstop.
- Timer work (signals, OS_CallAfter/OS_CallEvery routines) runs in one
  kernel "timers" thread at the top level, never at interrupt time.
  Ticker routines run holding the RISC OS lock.
- CPU-time timers are charged at each tick with the thread's **measured**
  CPU time since last charged (cpu_ticks + now - ran_since), not a whole
  tick: charging whole ticks made SIGVTALRM fire up to 10 ms early.
- **And charged again as a timer is armed** (tasktimers_charge), or the
  first charge after arming includes CPU time from before the timer
  existed, up to a whole tick. Found 27/09/2026 by a test that fired at
  49.37 ms instead of 50. This biases setitimer and any profiling timer,
  not just the test.
- **Test a timer against the clock it was made on**, never a proxy: the
  flaky test was asserting a CPU-time timer against the wall clock, which
  is not what it promises, and that hid the bug for two steps.

**Why:** POSIX sleeps and timers at centisecond granularity were not
good enough; the Pi's spare per-CPU timers give microseconds for free.

**How to apply:** anything that waits for a time should take monotonic
ns, not centiseconds. Never do timer work at interrupt time. See
[[signals-are-linux-shaped]].
