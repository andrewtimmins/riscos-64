---
name: library-layering
description: "RiscOS-64 libraries: one C library, Sources/Lib/CLib, in two parts (the RISC OS interface, using no standard C, and standard C on it); Lib/AArch64 is the kernel's and HAL's machine layer; one concern per file, names by role"
metadata:
  node_type: memory
  type: feedback
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-09-26T17:33:52.685Z
---

On 26 Sep 2026 Andy pushed back four times in a row on library structure:

- "RO64 and ModRT ... could be merged" (they became one library).
- "it feels like the RISCOS lib is also providing standard clibrary functions???" (split out as CLib).
- "RISCOS lib doesnt seem logically laid out/organised and feels very thrown together" (refactored to one concern per file).
- "start.c doesnt feel correctly named" (renamed modstart, with modbadswi beside it).

He also said to remove the Norcroft !MkClean/!MkExport/amu Makefile files: "not needed".

He then asked for the same review "over the entire set of libaries", and challenged memcpy in RISCOS: "isnt that a standard c libary set of functions???"

27 Sep 2026: Andy asked "im failing to see the point of our riscos and aarch64 libraries - cant they just be folded into the clib?" and agreed to fold Lib/RISCOS into CLib. As in 32-bit RISC OS, kernel.h and _swix belong to the C library. Lib/AArch64 stays separate: it holds EL1-only machine code (caches, page tables, vectors, relocation) for the kernel and HAL, and programs must never link it. The two concerns stay apart inside CLib. The RISC OS interface objects (the makefile's OS_SOURCES) call nothing outside themselves, main excepted, and the build checks this with nm.

The rules, as they were first set (RISCOS is now CLib's RISC OS interface):
- All standard C goes in Sources/Lib/CLib, including memcpy, memmove, memset and memcmp (c.string).
- The RISC OS interface goes in Sources/Lib/RISCOS: riscos_swi (c.swi), kernel.h, swis.h, swinums.h, and module.h with c.modbadswi and c.modstart.
- RISCOS calls nothing it does not define (main excepted). Its build enforces this with nm. So avoid "= {0}" on arrays there, since GCC turns it into memset; use riscos_clear_regs().
- CLib depends on RISCOS, never the reverse.
- Names describe the role, not the library. Veneer entry points are __module_start and __module_bad_swi, like cmhg's __module_header. CLib internals are __vformat and __assert_fail. Andy rejected the __riscos_ and __clib_ prefixes.
- Everything uses the RISC OS source layout, c/ and h/ folders with no extensions, including host tools. Andy asked why Tools/lib did not follow it; then he rejected "HostLib" as sloppy because it broke Tools' lower-case naming ("we cant afford to be sloppy"). Tools folders are lower case and named for what they are: a command (cmhg, modlink, romlink) or a role (shared, mk, test). Tests use c/ h/ s/ cmhg/ too. Before presenting any new name, check it against its neighbours. Shared build rules live in Tools/mk: base.mk (make version, link_headers) and aarch64.mk (toolchain, PRIVILEGED_CFLAGS).
- Architecture helpers (timer, cpuid, barriers) go in Sources/Lib/AArch64, header-only, shared by kernel and HALs. A HAL never includes kernel-internal headers, only the kernel's exported halapi.h.
- Every AArch64 makefile includes Tools/mk/aarch64.mk, never its own copy of the toolchain settings and flags.

**Why:** He wants the code organised like a real OS source tree, logical and reusable, not accreted as it happened to get written.

**How to apply:**
- Before adding code to either library, decide which layer it belongs to.
- Give every file one concern and a name that says what it is.
- Don't mix generic code with RISC OS-specific code.
- Don't leave Norcroft/DDE build files anywhere in the new tree.

Related: [[riscos-64-is-64-bit-only]].
