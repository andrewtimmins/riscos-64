---
name: run-every-test-after-shared-changes
description: "After changing anything shared (Tools/mk flags, linker scripts, libraries), clean-rebuild the whole RiscOS-64 tree and run every test suite, not just the one in hand"
metadata:
  type: feedback
---

On 26/09/2026, during milestone 2, I added -mstrict-align, -g and -mno-omit-leaf-frame-pointer to PRIVILEGED_CFLAGS in Tools/mk/aarch64.mk. I reran only the image tests. The tools test (Tools/test, TestMod) had broken: its relocation table moved from &648 to &690 because the code grew. The final clean rebuild caught it.

**Why:** Andy has said "we cant afford to be sloppy". Shared settings reach every component, so a partial test run can report success while something else is broken.

**How to apply:** After touching Tools/mk, Tools/shared, a linker script or a library, clean every component and run everything before reporting:
- gmake -C Tools test
- the RISCOS library build (gmake -C Sources/Lib/RISCOS)
- gmake -C Sources/Lib/CLib test
- gmake -C Images/BCM2837 test

When an expectation file must change, check the difference by hand and say why it changed.

Related: [[library-layering]].
