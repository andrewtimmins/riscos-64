---
name: check-the-screen-not-the-code
description: "For graphics work, screenshot QEMU and read the pixels; reasoning about the code found none of the real bugs"
metadata:
  node_type: memory
  type: feedback
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-02T00:00:00.000Z
---

Every graphics bug on 01/10/2026 was found by taking a QEMU screendump and
reading pixel values, and none by reasoning about the source. Static analysis
sent me down several wrong paths; a pixel value settled each one in one step.

The method: run QEMU with `-monitor unix:/tmp/rq/mon.sock -serial unix:...`
(a short socket path, `/tmp/...` — the scratchpad path is too long for
AF_UNIX), drive the serial socket to type commands, then send `screendump
/tmp/rq/x.ppm` to the monitor. `mouse_move dx dy` and `mouse_button 1` work
the emulated mouse, which is how clicks are tested. Parse the PPM in Python
to compare colours exactly; `sips -s format png` to look at it.

Two traps this caught: a "missing" title bar that was drawn in exactly the
backdrop colour, and screenshots taken from a stale image because the kernel
link had been failing and my build check grepped only for "error:" (a linker
"undefined reference" has no such prefix).

The same trap twice more, so grep the build output for `error|undefined|no
rule|No targets|romlink:` and confirm the image's timestamp moved. On
02/10/2026 I reported a clean rebuild that never ran: there is no makefile at
the top of the tree, the build is `gmake` in `Images/BCM2837`, and gmake's
"No targets specified and no makefile found" matched none of my patterns.

A third time on 05/10/2026, and the lesson is sharper than "grep for
error": the build was inside a long script whose whole output went
through `tail -60`, so the failure (a `-Werror=shadow` in the Display
Manager) was printed but not visible until the script had finished —
by which time it had booted the image from before the change and was
about to merge that boot into the expectations.  **Check gmake's exit
status**, not its text: `gmake > build.log 2>&1 || { tail build.log;
exit 1; }`, and print the image's timestamp before and after.

**Why:** a wrong pixel is evidence; a reading of the code is a hypothesis.

**How to apply:** when something looks wrong on screen, screenshot it and
measure before theorising, and always confirm the image actually rebuilt.
