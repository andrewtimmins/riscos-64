# 9. System information, debugging, self-tests and the boot

## Introduction

This chapter collects the kernel's facilities for finding out about the machine and
about what it is doing: OS_ReadSysInfo's reasons and RiscOS-64's additions, the
module log queue, OS_Debug for debugger modules, the watchdog, the kernel's
self-tests, the boot log on the card, and the boot sequence itself.

## Overview

| Facility | Interface | Source |
|---|---|---|
| Machine description | OS_ReadSysInfo 1, 8, 9, 11, &40 | `Sources/Kernel/c/sysinfo` |
| Module log lines | OS_ReadSysInfo &56, &57; KernelLib `h/modlog` | `Sources/Kernel/c/modulelog` |
| Debugger support | OS_Debug (&89) | `Sources/Kernel/c/osdebug` |
| Watchdog | OS_Debug &0D, &0E; `*Configure Watchdog` | `Sources/Kernel/c/watchdog` |
| Self-tests | at boot and `*SelfTest` | `Sources/Kernel/c/start`, `c/commands` |
| Boot log | `BOOTLOG.TXT` on the card | `Sources/Kernel/c/bootlog` |
| Kernel log | the serial port; every boot step | `Sources/Kernel/c/log` |

## Technical details

### OS_ReadSysInfo

RISC OS 5.30 answers sixteen reasons, eleven of which describe 1990s Acorn hardware
(CMOS screen size, IOC, IOMD, VIDC, Super I/O, the ROM's Ethernet address, kernel
workspace, the last abort, the extended machine ID, key handlers, IIC buses, the
extended ROM footer). None describes this machine, so none is answered: they give
&1EC "Unknown OS_ReadSysInfo call". The reasons answered (`Sources/Kernel/SWIs`, &58):

| Reason | Name | Status | Result |
|---|---|---|---|
| 1 | Configured | As 5.30 | R0 configured mode, R1 current monitor type, R2 configured sync |
| 8 | Platform | Changed | R0 = 5 (a machine with a HAL); R1 flags: bit 0 expansion cards, 1 PCI, 2 more than one processor, 3 software power off, 4 the OS runs from RAM, 5 rotated loads, 6 unaligned loads and stores; R2 which flags are defined (bits 0 to 6) |
| 9 | ROMString | Changed | R1 = 0 or 6 the OS's name ("RISC OS 8.00"), 2 its build date, 7 the board (from `HAL_PlatformName`) |
| 11 | Debug | Changed | R0 a function writing the character in X0 to the debug port, R1 one reading a character or giving -1. Both are ordinary AArch64 functions following AAPCS64 |
| &40 | MemoryTotals | New | Fills a 96-byte block: +0 RAM, +8 free, +16 page cache, +24 kept program images, +32 block cache, +40 RMA mapped, +48 system heap mapped, +56 all application space paged in, +64 all private ranges given memory, +72 the most compressed memory may hold (0 if off), +80 what it holds, both before compression, +88 the memory that takes (OS_Memory &42) |
| &56 (86) | InCommand | New | R0 = 1 if the calling thread is inside a module's `*` command or configuration keyword |
| &57 (87) | ModuleLog | New | R1 a line (ended by a zero or control character). R0 = 1: the caller is in a command and should write the line on the VDU itself; 0: the line was taken for the kernel's log |
| &58 (88) | Random | New | R1 a buffer, R2 how many bytes (at most 65536); R0 on exit how many were written. The same bytes as `/dev/urandom` (ChaCha20 keyed from HAL_Random, or timing jitter where the HAL has none), for a module on a thread with no task, which has no descriptors to open `/dev/urandom` with (`Sources/Kernel/c/random`) |

### The module log queue (reasons &56 and &57)

What a module says inside a `*` command is the answer to the person who typed it, and
belongs on the VDU; anything it says elsewhere is a log line. Reason &56 tells the two
apart, from a per-thread count the kernel keeps around every module command call
(`thread_t.command_depth`, `Sources/Kernel/c/cli`). Reason &57 takes a log line,
copies it into a ring, and returns at once; the kernel's "module log" thread says it in
the kernel's log, stamped as the kernel's own lines are, so the caller never waits for
the serial port (`Sources/Kernel/h/modulelog`). A full ring loses the line, and the next
line said reports how many were lost. Modules use it through KernelLib's `h/modlog`.

### OS_Debug: debugger support

Full entry: [OS_Debug](11-SWIs-New.md#os_debug-swi-89). For modules, not programs
(&484). The Debugger module is built on it, and any other debugger may be. The kernel
keeps no breakpoints and disassembles nothing: it stops the task, says why, and lets the
module look at it and start it again.

- A debugger is known by a **handle**, which Attach (0) gives out; every other reason
  takes it in R8, so debuggers do not take each other's events or tasks. One debugger
  at a time per task (&486), at most 16 tasks per debugger, and a task cannot debug
  itself.
- **Event** (2) waits for the next event (a cancellation point): R2 = 0 breakpoint,
  1 step finished, 2 watchpoint, 3 fault (R3 its signal), 4 the task ended; R4 where.
  The thread is then stopped.
- **ReadRegisters/WriteRegisters** (3, 4) use a 288-byte block laid out as Linux's
  `mcontext`: +0 fault address, +8 X0 to X30, +256 SP, +264 PC, +272 PSTATE. The thread
  stays at EL0 whatever PSTATE's mode bits say. **FloatingPoint** (5) reads or writes
  the V registers.
- **ReadMemory/WriteMemory** (6, 7) see the task's memory as the task sees it.
- **Resume** (8) starts a stopped thread, optionally for one instruction.
- **SetPoint/ClearPoint** (9, 10) use the CPU's hardware breakpoints and watchpoints.
- **Tasks** (11) lists the debugger's tasks; **Threads** (12) says every thread on the
  debug port.
- **Progress** (13) and **Stalled** (14) are the watchdog's (below).

A fault in an attached task goes to the debugger first (chapter 7).

### The watchdog

From `Sources/Kernel/c/watchdog`: the HAL arms the hardware watchdog at its entry, at
the longest the hardware waits (about 16 s on the Pi). CPU 0's tick pats it once a
second while the machine is alive: every online CPU has taken a tick recently, the boot
has finished within its time (the desktop is up, Service_StartedWimp, or the `*` prompt
is reached), and nothing has stopped the pats on purpose (an exception that stopped a
CPU, `*Reboot -hang`). So a machine that locks hard restarts itself.

Modules take part through OS_Debug: **Progress** (13) names a source and the seconds
(5 to 600) it may stay silent; once the boot has finished, a source that says nothing
for that long ends the pats (the Internet module says it from its protocol timers).
**Stalled** (14) says the module's own work has stopped for good: every thread is said
on the debug port, then the pats end (the Wimp says it when a thread has waited 30 s
for its lock). `*Configure Watchdog <seconds> | Off` sets the count, or stops it once
the boot has finished.

### Self-tests

A normal kernel runs only **the boot checks** at boot: the minimum whose failure means
carrying on could damage data or the boot cannot be trusted. Every self-test runs
**from `*SelfTest`**, and at boot as well in a kernel built with `BOOT_SELFTESTS=1`
(the QEMU test image, `Images/Common.mk`). Each check is written to be idempotent (it
must pass the second time on a machine that has been in use).

- At boot, `RISCOS_Start` runs `selftest_swis` once the MMU and locks are on, then the
  boot thread runs threads, files (the VFS core on RAMFS and ResourceFS), string and
  memory checks, trimmed to their core (`selftest_minimum`), and logs "boot checks: 5
  passed (SWIs, threads, files, string, memory); the boot goes on", or what failed
  (`Sources/Kernel/c/start`, `BOOT_CHECK`). The boot screen's `selftest=off` skips them
  ("boot checks: skipped").
- With `BOOT_SELFTESTS=1` the boot thread runs every suite in order (threads, modules,
  processes, files, messages, and so on to the boot log's own test), each logging a
  "milestone" line or "the ... self-test failed (above)" (`BOOT_TEST`).
- `*SelfTest` runs the same checks on a kernel thread of its own (the "self-test run"
  thread), always, because the checks are written for the kernel's own context: a
  kernel thread of no task with no redirection, whose children are "started by the
  kernel". Typed into a task (a TaskWindow, or a remote command) it would otherwise
  meet that task's redirection, group and keyboard. The caller waits on a kernel futex
  for the run to end. Runs go one at a time (`Sources/Kernel/c/commands`,
  `self_test_runs`).
- From the prompt, checks that draw do so into an off-screen sprite of the screen's
  size, not on the desktop; checks that write files use `RAM::RamDisc0`, made for the
  run if there is none and removed after; the run is root's if its caller is root or an
  administrator.
- A run with failures asks for the boot log to be written at once.

### The boot log: BOOTLOG.TXT

From `Sources/Kernel/c/bootlog`:

- Every byte sent to the serial port is kept: the log, and what is said straight to the
  port when something has stopped (the timer threads, the watchdog, spinlock reports,
  exception reports). The first 128 KB is kept in the kernel's own memory from the first
  byte, before the MMU is on; once the system heap exists, 2 MB: the first megabyte for
  good and the last megabyte as a ring. A boot to the desktop is about 600 KB.
- It is written to `BOOTLOG.TXT` at the root of the card's first FAT partition (the
  firmware's, which any PC can read), **only if that file is already there**: the file is
  the request, and a card without one is never written to.
- A thread of its own writes it through the VFS straight to the FAT driver, not
  FileSwitch, so neither the RISC OS lock nor a module holding it can stop it: every 15 s
  for the first five minutes, then every minute for half an hour, then every ten
  minutes, and at once when a self-test fails, when a CPU goes quiet or the RISC OS lock
  is held too long, and when the boot finishes. Each write first logs the machine's
  counters (per-CPU ticks and interrupts, the busiest interrupts, the RISC OS lock, the
  throttling).
- The file has a fixed 16 KB header describing the machine, then the log.
- `*BootLog` reads the same kept bytes back at any time (`c/bootlog`, `bootlog_lines`), so a
  board with neither serial nor BOOTLOG.TXT still shows every line the boot logged.

### The boot sequence

```mermaid
flowchart TD
    A["HAL: RISCOS_InitARM, RISCOS_AddRAM, RISCOS_Start (CPU 0, MMU off)"] --> B["exceptions, CPU block, RAM and pages, page tables"]
    B --> C["MMU on, relocate to virtual address, spinlocks on, HAL_Init, identity map off"]
    C --> D["SWI table described; selftest_swis"]
    D --> E["interrupts, scheduler, tick, IPI, deadline timer, timer and callback threads on CPU 0"]
    E --> F["smp_start: CPUs 1..n one at a time"]
    F --> G["identity map freed; RMA, system heap, clock page; per-CPU timer threads"]
    G --> H["screen, system variables, legacy interrupt threads, input, mouse, terminal, module log"]
    H --> I["module_start: every ROM module in order, then Service_PostInit"]
    I --> J["boot log armed (BOOTLOG.TXT), console input"]
    J --> K["boot self-tests (milestones)"]
    K --> L["supervisor thread: configuration from !Boot.Loader.CMOS, boot file (!Boot), configured language (Desktop)"]
    L --> M["* prompt on the console"]
```

Source: `Sources/Kernel/c/start` (`RISCOS_Start`, `start_virtual`, `start_threads`),
`c/supervisor`.

- **Every step is logged** over the serial port; nothing is started or skipped
  silently. The splash screen shows only the lines that say something went wrong.
- **The configuration** (RISC OS's CMOS) is read from `!Boot.Loader.CMOS` in the
  firmware's partition, mounted at the boot disc's `$.!Boot.Loader`, as soon as a filing
  system can read it. Until then the HAL's defaults apply. With no filing system
  configured, every filing system that has a disc is tried.
- **The boot action**, in RISC OS 5.30's order (`s.NewReset`): run the boot file if
  configured to, keeping any error in Boot$Error for the desktop to show, then enter the
  configured language. With none configured, the Desktop module is entered, so a
  machine with no disc still reaches a desktop. A ROM without it falls through to the
  `*` prompt and says why.
- The boot thread's stack depth is measured and logged, because the boot file, the
  desktop it starts and every interrupt meanwhile run on it.

### Configuration keywords added (new)

The kernel's `*Configure` table is RISC OS 5.30's (`s.Arthur3`, Config_Table) in its
order, with these added (`Sources/Kernel/c/configure`; locations in `h/cmos`). Writing
any of them needs an administrator, as every CMOS write does.

| Keyword | Values | Effect |
|---|---|---|
| `BootScreen` | `Splash` (default), `Text` | The start-up screen: the splash, or the log as text (CMOS &100 bit 0; `c/bootscreen`) |
| `BootLook` | `Paper` (default), `Dark`, `Classic` | The splash's look. The Desktop module sets it from the theme it starts with, so the next start looks like the desktop it leads to (&100 bits 1 and 2) |
| `BootAccent` | `Blue`, `Teal`, `Green`, `Amber`, `Orange`, `Red`, `Pink`, `Purple`, `Graphite` | Paper's accent colour on the splash, the Theme page's nine in its order (&100 bits 3 to 6) |
| `Watchdog` | `<seconds>` or `Off` | The watchdog's count (above) |
| `PCIeSpeed` | `Default`, `Gen3`, `Gen2`, `Gen1` | The PCIe connector's link speed, as Linux's `dtparam=pciex1_gen`; on the Pi 5 a link asked for at Gen 3 that does not hold is trained again at Gen 2 (CMOS &104 bits 0 and 1; `Sources/HWSupport/PCI/c/halpcie`, `Sources/HAL/HAL_BCM2712/c/pcie`). The Board page's PCIe group sets it |
| `SDSpeed` | `Default`, `SDR104`, `SDR50`, `HighSpeed` | The fastest UHS-I mode the SD card is taken to where the board can switch it to 1.8 V (the Pinebook Pro's slot: Default is SDR104, stepping down to SDR50 and then high speed on any failure; the Pi 5's: Default is SDR50). Read as the card starts; the boot arguments' `sduhs=` is capped by it, a TryBoot's `sduhstry=` is not (CMOS &104 bits 2 and 3; `Sources/HWSupport/SDCard/c/sd`) |
| `ModuleSigning` | `Off` (default), `Log`, `Refuse` | What `*RMLoad` does with a native module from a file, none of which is signed yet: load it; load it and say so in the log; refuse it. The ROM's modules, and those in its ResourceFS, always load. 26-bit and 32-bit modules run at EL0 in the translator and are never checked (CMOS &103 bits 6 and 7) |
| `SecProgramCode` | `On` (default), `Off` | A program's code and HAL calls are kept out of EL1 (OS_ClaimDeviceVector, OS_Hardware, OS_Module32 1 from a program); excepted programs run as before |
| `SecTrace` | `On`, `Off` | The debugger and Wimp_TransferBlock follow who may trace whom |
| `SecPrivateAreas` | `On`, `Off` | Dynamic areas a module asks to be private are EL1 only |
| `SecSafeBoot` | `On`, `Off` | The Filer runs only the safe part of a `!Boot` it sees away from the boot disc |
| `SecRemoteDebugKey` | `On`, `Off` | RemoteDebug asks for its key |
| `SecModuleFaults` | `On`, `Off` | A module's fault or hang ends the module, not the machine |

The six `Sec` switches are bits 0 to 5 of CMOS &103, 0 for on, so a machine with nothing
saved has every protection on. Everything reads them when it acts, so a change is used
at once; each change is logged with who made it. OS_Security (&94, chapter 11) reads
them and manages the exceptions: applications or program files for which the
protections that concern a program are as they were before (`*SecException`, made at
every start from `Choices:Boot.PreDesk.Security`, which the Configure Security page
writes). Design: `Doc/Plans/Security`; source `Sources/Kernel/h/security`,
`c/security`.

## Service calls

| Service | Issued |
|---|---|
| Service_ModulePreInit | Before each module's first initialisation |
| Service_PostInit | After every ROM module has started |
| Service_StartedWimp | (the Wimp's) marks the boot finished for the watchdog |

## SWI calls

| SWI | Notes |
|---|---|
| [OS_ReadSysInfo (&58)](12-SWIs-Existing.md#os_readsysinfo-swi-58) | Reasons above |
| [OS_Debug (&89)](11-SWIs-New.md#os_debug-swi-89) | New |
| [OS_BootOrder (&93)](11-SWIs-New.md#os_bootorder-swi-93) | New: which discs the board's firmware starts from |
| [OS_Security (&94)](11-SWIs-New.md#os_security-swi-94) | New: the protections' switches and exceptions |
| OS_Reset (&6A) | `*Reboot` |

## * Commands

| Command | Syntax | Effect |
|---|---|---|
| `*SelfTest` | `*SelfTest` | Runs the boot's checks again on a kernel thread; reports the number of failures |
| `*Threads`, `*Tasks`, `*CPUs` | | Chapters 3 to 5 |
| `*Profile` | `*Profile Start [<rate>] \| Stop \| Report [-Raw]` | Sampling profiler |
| `*Watch` | `*Watch [<address> [<size>] [-Read\|-Any] \| -Off [<n>] \| -Peek <address> [<bytes>] \| -Hit <n>]` | Hardware watchpoints for every thread |
| `*BootLog` | `*BootLog [-Last <n>] [<text>]` | Lists the kernel's log as kept in memory (the boot's first MB and the last MB since, the same bytes BOOTLOG.TXT gets): every line, or those holding the text; with `-Last`, only the last n. Reads back what the boot said on any board, through rd, with no serial line and no BOOTLOG.TXT |
| `*Reboot` | `*Reboot [-hang]` | Restarts; `-hang` stops the watchdog's pats instead |
| `*Configure Watchdog` | `*Configure Watchdog <seconds> \| Off` | The watchdog's count |
| `*SafeMode` | `*SafeMode` | Restarts in safe mode for one start: only the ROM's modules start, none is loaded from a file, and RemoteDebug does not listen. For administrators; `safemode` in `cmdline.txt` does the same at every start |
| `*SecException` | `*SecException [Add <application> \| Remove <application> \| Clear]` | Lists or changes the programs excepted from the protections for programs (above). Changing them is for administrators |
| `*CrashDump` | `*CrashDump <directory>` | Writes the report of the stop the last boot ended in, if its last words kept one, to a text file in the directory (Crash1, Crash2 ...), once a boot. The desktop's start runs it into `<Choices$Write>.CrashDumps` |
| `*ReadAhead` | `*ReadAhead [<map> [<seq> [<worker> [<gap> [<chunk> [<during>]]]]]]` | Shows or sets how far the kernel reads ahead of what is asked for, and lists the disc reads by size since the last `*DropCaches` |
| `*HibernateInfo` | `*HibernateInfo` | Describes the hibernation file, its image, and what this start found in it |
| `*VMBoot` | `*VMBoot <file> [<seconds>]` | Runs a RiscOS-64 image for QEMU's `virt` machine as a guest of the hypervisor, with a small VMM in the kernel, and shows its console output in the log (chapter 11, OS_Hypervisor) |

## Programmer notes

- Log from modules through KernelLib's `h/modlog` (OS_ReadSysInfo &57), never by writing
  to the VDU: a line written during the boot reaches the serial log and the boot log,
  and a line written inside a command reaches the person who typed it.
- Make every self-test idempotent: it runs at boot and again on a machine in use.
- To get a boot log from a machine without a serial lead, create an empty `BOOTLOG.TXT`
  at the root of the card's first FAT partition.

## Related

- [Chapter 5](05-Multicore-and-SMP.md) (the CPUs' start),
  [chapter 13](13-Programmer-Notes.md).
- `Doc/Plans/Boot`, `Sources/Kernel/ReadMe`.
