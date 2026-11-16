---
name: boot-shows-everything
description: "RiscOS-64 boot must log every step visibly over serial: nothing starts, is configured or is skipped without a line saying so"
metadata:
  node_type: memory
  type: feedback
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-09-26T17:54:32.584Z
---

Andy, 26 Sep 2026, starting kernel milestone 1: "when booting, i would like to see everything so no running things hidden".

**Why:** He wants a transparent boot. The 32-bit OS starts almost everything silently, and he doesn't want that. Every CPU started, every memory region, every device, every module initialised and every decision taken at boot should be visible, both for debugging and as a principle.

**How to apply:**
- Every boot stage prints what it is doing and what it found (exception level, memory, CPUs, devices, modules), with timestamps.
- A skipped or failed step says so explicitly; nothing silent.
- Each module's initialisation is logged by the kernel, not left to the module.
- Keep the log on by default. A quieter mode may exist later, but only as an option, not the default.

Related: [[riscos-64-is-64-bit-only]].
