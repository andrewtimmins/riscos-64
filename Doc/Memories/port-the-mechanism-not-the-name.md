---
name: port-the-mechanism-not-the-name
description: "Before adding anything to RiscOS-64, check whether RISC OS already solved it; if it did, take its mechanism and not only its name, because the mechanism carries the design decision"
metadata:
  type: feedback
---

02/10/2026, Andy: "we're also creating modules like Boot that don't exist in
the original riscos code... we need to try to keep as close to the original
as possible when porting... we're trying to replace the bits we need to with
modern updated versions, whilst keeping familiarity, and as much
compatability as possible".

I had invented a `Boot` module to start the desktop.  RISC OS already has a
`Desktop` module (Sources/Desktop/Desktop) that owns `*Desktop`, and it
starts tasks with `Service_StartWimp`: the service is issued over and over,
a module that wants to be a desktop task claims it once and hands back its
command, which is run with Wimp_StartTask, and `Service_StartedWimp` ends it
(s.Desktop, PumpOneModuleApp).

The name was the small part.  The mechanism was the point: **RISC OS has no
list of desktop tasks anywhere**, because each module volunteers.  My Boot
module hard-coded five names in one place, which is exactly what that design
avoids.

The same check caught a worse one.  I had added `*ScreenModes` to the mode
chooser; `ScreenModes` is a different real RISC OS module
(Video/UserI/ScrModes) with its own commands and SWI chunk &487C0, so the
name was a compatibility hazard and not merely unfamiliar.  The original's
mode chooser is titled `DisplayManager` and has one command,
`Desktop_DisplayManager`.

Andy then drew the line properly: "we can shuffle things around as long as
the *commands and SWIs are provided."  That is the test, and it is narrower
and sharper than "keep the same layout":

  What must match, because software and people see it:
    - * command names and their syntax
    - SWI numbers, their registers and their meaning
    - service call numbers and the protocols on them
    - message action numbers and their protocols
    - file and data formats: templates, sprites, fonts, mode selectors
    - module titles, because RMEnsure, RMKill and *Modules work on them

  What is ours to arrange as the 64-bit SMP design wants:
    - which module implements what, and how many modules there are
    - whether a thing is a module at all or lives in the kernel
    - data structures, threading, address spaces, the language

Applying that found two module titles that were wrong and would have broken
real software: ours said `Wimp` where RISC OS says **WindowManager**, and
`Switcher` where RISC OS says **TaskManager** (the source directories are
called Wimp and Switcher in the original too, but the module titles are
not).  `RMEnsure WindowManager 3.98` is in the !Run file of a great deal of
RISC OS software and would have failed against a module called Wimp however
complete it was.

**Why:** a mechanism in the original usually encodes a decision somebody
made for a reason, and copying only the name keeps the familiarity while
throwing the reason away.  And the interface is the contract: internals are
free, names and numbers are not.

**How to apply:** check the published interface first, then arrange the
insides to suit this system.  Before writing a new module, command or SWI,
grep
`~/Projects/riscos-64/RiscOS/Sources` for it.  If RISC OS has it, take its
module name, its place in the tree, its command names and its protocol.
Deviate only where this system makes the original impossible (64-bit,
separate address spaces, no single application slot), and say so at the
point of difference.  The deviations that stand: Wimp_ReadSysInfo 20 (a
module cannot read the Wimp's workspace here), OS_Process attribute bit 4
"detached" (RISC OS has no process model), and TaskManager_EnumerateTasks
carrying names inline rather than by pointer.

Related: [[desktop-is-running]], [[hal-and-kernel-are-ours]].
