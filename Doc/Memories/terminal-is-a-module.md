---
name: terminal-is-a-module
description: 27/09/2026: Andy chose the console as a driver module; kernel keeps only OS_Terminal (which driver it is) plus its own fallback and the serial port, because klog writes before modules exist; VINTR is OS_Byte 220, one setting
metadata:
  type: project
---

Andy, 27 Sep 2026, asked for the console "as its own module away from the
kernel" and chose option 2 over adding termios to the kernel.

- **The kernel keeps three things only**: which driver the terminal is
  (OS_Terminal &8A), its own built-in driver, and the serial *port*.
- **The port cannot move.** klog writes to it from the first line of
  boot, long before any module starts, and the fault-test images have no
  modules. A driver reaches the port with OS_Terminal 2 to 5; one with
  its own screen and keyboard will not need them.
- **The built-in driver is not waste**: the boot log and the * prompt
  must work before modules start.
- **The Terminal module owns the line discipline**: cooked (a line with
  editing) and raw (each key), echo, and the modes laid out exactly as
  termios has them so nothing is translated later.
- **VINTR is RISC OS's escape character (OS_Byte 220)**, kept there, not
  duplicated: one setting seen from both worlds, on Andy's decision. The
  kernel turns it into the escape condition and that into SIGINT for the
  foreground group.
- A module **cannot** call OS_Signal (programs only), so the module
  raises an interrupt by setting the escape condition and letting the
  kernel's step 2 path do the rest.

**Why:** drivers are modules here; and termios in the kernel would grow
it for no reason.

**How to apply:** tcgetattr/tcsetattr, isatty and the window size wait
for OS_Descriptor (step 4). See [[modules-have-no-threads]] and
[[drivers-are-smp-safe-modules]].
