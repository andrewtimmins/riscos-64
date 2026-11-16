---
name: drive-the-ui-before-handing-it-over
description: "Click it yourself with the scripted mouse and prove the screen changed before telling Andy to test; and how to aim QEMU's relative mouse"
metadata:
  node_type: memory
  type: feedback
  originSessionId: e672e21d-fb51-4a8b-88eb-79a2a6eef60e
  modified: 2026-10-05T01:13:29.618Z
---

05/10/2026. I handed Andy a build to test with three things broken: the
Apps icon did nothing when clicked, an application on the disc did
nothing when double-clicked, and opening a Filer window killed the
desktop. His words: "this is fucking piss poor considering how much time
and tokens youve spent". He was right. I had the mouse-driving harness in
front of me and had used it earlier in the same session.

**The rule.** Anything the person reaches with a pointer is not done
until I have clicked it myself in QEMU and measured that the screen
changed. Booting it, seeing the icon appear in a screenshot and reasoning
that the click handler looks correct is not evidence: the icon drawn and
the icon working are two different things, and the second is the one
being claimed.

A click that reaches nobody looks exactly like a click that was never
made, so when nothing happens, instrument rather than re-read the code.
The Wimp now has `*WimpClicks`, which prints where each click landed,
which window and icon it hit and which task owns that icon.

**Aiming QEMU's mouse**, measured on 05/10/2026, because `-device
usb-mouse` is *relative* and "move to x,y" is not a thing:

  - `mouse_move -3000 -3000` parks the pointer at the **top left**:
    OS units 0,1535 on a 1024x768 screen (2048x1536 OS units).
  - From there, **positive dy moves down**, negative moves up.
  - One QEMU unit is one pixel, which is two OS units: `mouse_move 42
    745` from the corner lands at OS 84,45, which is pixel 42,745.
  - `*USBInfo` prints the pointer's position, so the aim can be checked
    rather than assumed: "Mouse: device 3 at 84,45, buttons &0".
  - A click is `mouse_button 1` then `mouse_button 0`, about 0.15s apart;
    two of those in quick succession is a double click.

**Why:** the whole point of these ports is that a person uses them with a
mouse. Testing everything except the mouse tests everything except the
product.

Related: [[check-the-screen-not-the-code]] and
[[measure-dont-describe]].
