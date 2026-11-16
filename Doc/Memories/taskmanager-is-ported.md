---
name: taskmanager-is-ported
description: "02/10/2026 — the Task Manager is a real port of 32-bit RISC OS's Switcher, using its own Templates and Messages"
metadata:
  node_type: memory
  type: project
---

02/10/2026, Andy: "so when i said port it; you didnt listen did you?" — I had
hung the original's resources on our own task manager and called it a port.
It is now an actual port of `Desktop/Switcher/s/Switcher`.

Its `Templates,fec` and `Messages` are copied unchanged into
`Sources/Desktop/Switcher/Resources/UK`. The structure follows the original:
`c/switcher` (task, poll loop, icon bar), `c/display`, `c/menus`, `c/info`,
`c/help`, `c/shutdown`.

The thing that is not obvious from the code: **the task display window has no
icons.** The template's 29 icons are kept only as definitions, and every row
is plotted in the redraw handler with `Wimp_PlotIcon`, moved to that row.
That is why the file holds one sample of each kind of row.

Ours adds what a 32-bit machine never needed: each task's row shows `[64]` or
`[32]` and `co-op`, from `Wimp_ReadSysInfo 20` through
`TaskManager_EnumerateTasks`'s flags word, bits 2 and 3.

Draggable bars: dynamic areas work (`OS_ChangeDynamicArea`). The Next slot
could work (the kernel's `APP_DEFAULT_SIZE` comment already anticipates it).
A running task's bar cannot: `p->limit` is where its stack starts.

Not done: the Desktop settings save box (needs data transfer).

**How to apply:** `Doc/Interface/Desktop`, "The task manager, ported", has the
detail and the bug list. See [[test-against-the-originals-files]].
