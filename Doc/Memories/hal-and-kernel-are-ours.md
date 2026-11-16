---
name: hal-and-kernel-are-ours
description: The RiscOS-64 HAL interface and kernel internals need not follow 32-bit RISC OS; change them as the design needs
metadata:
  node_type: memory
  type: feedback
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-09-26T21:22:54.492Z
---

The HAL interface (entries, numbering, descriptor) and the kernel's internals are RiscOS-64's own: add or change them as the design needs, without keeping 32-bit RISC OS or RISC OS 5 HALs working, and without asking RISC OS Open to register anything. 32-bit sources stay a guide to behaviour, not a constraint there.

**Why:** Andy, 26/09/2026, when adding HAL_IPISend: "we dont have to adhere to the old 32bit riscos we're working on the new hal and kernel so we're good to make changes as we need".

**How to apply:** Source compatibility still holds where software meets the OS (SWIs, services, module format, Wimp messages; see [[riscos-64-is-64-bit-only]]). Below that line, prefer the cleanest design and record the change in Doc.Interface.ABI or the Architecture document.
