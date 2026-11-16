---
name: desktop-is-running
description: "01/10/2026 — RiscOS-64 has a working desktop: Wimp, ColourTrans, universal Filer, and a demo showing pre-emptive and cooperative tasks together"
metadata:
  node_type: memory
  type: project
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-01T18:49:46.129Z
---

01/10/2026: a desktop boots in QEMU and runs tasks of both kinds at once.
Built: `Sources/Video/Render/Colours` (ColourTrans, 36 SWIs at RISC OS's
numbers), per-thread output in the VDU (`Sources/Video/Render/VDU/c/output`,
OS_SpriteOp 60/61), `Sources/Desktop/Wimp` (62 SWIs, 44 doing something),
`Sources/Desktop/Filer` (one universal Filer, no per-filing-system filers),
`Sources/Desktop/Demo` (WimpDemo).

02/10/2026, the machine now boots into the desktop with nothing typed, and
four more modules exist, each named and placed as 32-bit RISC OS names and
places them: `Sources/Desktop/Desktop` (`*Desktop`, which starts the tasks
through Service_StartWimp), `Sources/Desktop/Pinboard` (the backdrop, and
where iconised windows go), `Sources/Desktop/Switcher` (the task manager and
the TaskManager SWIs) and `Sources/Video/UserI/Display` (DisplayManager, the
screen mode chooser).  Changing the screen mode works all the way down to
the VideoCore.  The commands are RISC OS's: Desktop_Filer, Desktop_Pinboard,
Desktop_TaskManager, Desktop_DisplayManager.

The command-line tests run against `work/test-prompt/kernel8.img`, the same
ROM without the Desktop module, because driving the * prompt with a desktop
running on top of it tests neither.

The MVP demonstration: `*Desktop Filer` then `*WimpDemo` gives one pre-emptive
task with three worker threads and two cooperative tasks. Clicking a
cooperative task makes it work without polling; the other cooperative task
freezes with it and the pre-emptive one does not miss a count.

**The translator does not exist**, so nothing 32-bit runs. The cooperative
task is native code asking for the cooperative model, which is the path a
translated task will take.

**Why:** the whole point of the rewrite is a pre-emptive desktop on a
pre-emptive kernel, and this is the first time that is visible.

**How to apply:** `Doc/Interface/Desktop`, "Where it stands", lists exactly
what is built, what is not, and seven things that were wrong and are not any
more. Read it before changing any of this. See [[desktop-preemptive-by-default]],
[[port-the-mechanism-not-the-name]],
[[how-far-the-desktop-is-from-the-original]] and
[[the-desktop-and-the-prompt-share-one-console]].
