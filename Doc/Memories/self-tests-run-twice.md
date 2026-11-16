---
name: self-tests-run-twice
description: "RiscOS-64 kernel self-tests run twice per boot test, so every check must be idempotent"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-09-29T16:24:36.129Z
---

Each kernel self-test (`selftest_*` in `Sources/Kernel/c/test*`) runs twice in
one `gmake -C Images/BCM2837 test`: once from `c/start` during boot, and again
from the `*` prompt via `c/commands` when `test/boot.input` asks for it. State
that lives outside the test function, such as a counter in a test module's
workspace, carries over from the first run to the second.

**Why:** a check written as "the count is now 1" passes at boot and fails from
the prompt, which looks like a kernel bug and is not one. This cost a debugging
cycle on the `OS_GenerateEvent` tests, where TestLegacy's event counters carried
over.

**How to apply:** make each test reset whatever it counts at its start, or
measure relative to a reading taken at the start. Where a test module holds the
state, give it a SWI that zeroes the counters and call that first, as
`TestLegacy_ClaimVectors` does.

Related: [[run-every-test-after-shared-changes]], [[boot-shows-everything]].
