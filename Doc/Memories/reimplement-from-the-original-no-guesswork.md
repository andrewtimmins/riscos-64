---
name: reimplement-from-the-original-no-guesswork
description: "Standing instruction from Andy, 03/10/2026: always reimplement from the 32-bit original in C, never guess, and do not over-test — the project is behind"
metadata:
  node_type: memory
  type: feedback
---

03/10/2026, Andy, after testing the desktop: "its slow, flickers a lot, the
layout isnt pixel perfect ... its like youve guessed somethings and not
really read and understood the original 32bit code to do the ocnversion...
we cant show this as an mvp and we've missed out deadline because of it."

The standing instruction that came out of it:

> "always use the original code as a guide to reimplement in c. we cannot
> have any more guess work, and now we're behind we cannot afford to spend
> hours chasing the wrong thing or over testing."

So, for every piece of OS behaviour:

1. Find the original in the 32-bit RISC OS source tree (`RiscOS`, beside this one) and read it
   before writing anything. Constants, layout metrics and algorithms come
   from there, not from what looks reasonable.
2. Reimplement it in C, keeping its structure so it can be checked against
   the source later.
3. Do not invent a number. If the original measures something at runtime
   (it measures its tool sprites rather than hard-coding furniture sizes),
   measure it too.
4. Test once, enough to show it works. Do not loop on screenshots or re-run
   the suite repeatedly; that is the time sink that put us behind.

What this came from: our Wimp's compositor, its furniture metrics
(`TITLE_HEIGHT 40`, `SCROLL_WIDTH 40`, `BORDER 4`) and its mouse pointer were
all written from first principles rather than from the original, and all
three are visibly wrong. The Switcher port, which was read from the source,
was not.

**Why:** guessing produces work that has to be done twice, and we have no
time for that.

**How to apply:** before writing, say which file in the original this comes
from. If I cannot name one, I am guessing. See
[[test-against-the-originals-files]] and [[measure-dont-describe]].
