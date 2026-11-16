---
name: dont-kill-qemu-while-the-suite-runs
description: "pkill of qemu for a screenshot kills the running suite; never do both at once"
metadata:
  node_type: memory
  type: feedback
---

02/10/2026: I killed `gmake test` four times in one session by running
`pkill -f "qemu-system-aarch64 -M raspi3b"` to take a screenshot while the
suite was running. The suite dies with exit 144 and looks like a test
failure when nothing failed.

**Why:** the suite drives its own QEMU; a pkill by pattern cannot tell the
suite's emulator from mine.

**How to apply:** screenshots and the suite are mutually exclusive. Finish
the visual work, then run `gmake test` once and leave the emulator alone
until it reports. If a suite run exits 144, it was killed, not failed:
re-run it rather than investigating a phantom failure.
