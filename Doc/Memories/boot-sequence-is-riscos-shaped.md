---
name: boot-sequence-is-riscos-shaped
description: "02/10/2026 — RiscOS-64 boots like RISC OS 5 on a Pi: HAL CMOS, *Configure/*Status/*Opt, !Boot on the card through Obey, Desktop as the configured language"
metadata:
  node_type: memory
  type: project
---

02/10/2026, Andy: "use the loader approach, same as riscos 5 on a pi - then
can you implement 2,3,4 - and yes !Boot.Loader seems to be perfect".

Built, and all of it runs in QEMU:

- The configuration is the HAL's 2048 bytes (`HAL_BCM2837 c/cmos`, entries
  23-30), reached by `OS_Byte &A1`/`&A2`, saved to `!Boot.Loader.CMOS`.
- `*Configure`, `*Status`, `*Opt`, `*LoadCMOS`, `*SaveCMOS` in the kernel
  (`c/configure`, `c/cmos`); `*Configure FileSystem` is FileSwitch's status
  keyword, so cmhg grew `configure:`/`status:`.
- The kernel's boot action replaces the old direct `*Desktop`
  (`c/supervisor`): read the configuration, `OS_FSControl 16` if configured
  to boot, then enter the configured language (`OS_Module 2`), which with
  none configured is the Desktop module.
- A new `Sources/Programmer/Obey` module, because nothing script-like could
  run without it; `test/mkcard --boot` makes a card with `!Boot`.

**Why:** the machine now boots the way a RISC OS machine boots, from a card
or from nothing, instead of the kernel calling `*Desktop` directly.

**How to apply:** `Doc/Interface/Boot` has all of it, including what is not
done (the boot option is not written to the disc, no `*Exec`, no Shift to
suppress the boot). See [[desktop-is-running]] and
[[port-the-mechanism-not-the-name]].
