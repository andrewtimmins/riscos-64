---
name: measure-dont-describe
description: "When Andy says something looks wrong, crop both images and measure pixels; describing the difference in words finds nothing"
metadata:
  node_type: memory
  type: feedback
---

02/10/2026, Andy: "are you actually comparing or are you pissed? ours looks
like a poor effort compared to the real screenshots", after I had twice
answered a visual complaint with prose about what differed.

Cropping our menu and a real RISC OS menu and measuring them took one
command and found the fault immediately: ours was **407 pixels wide against
the real 133**, because the width was hard-coded instead of taken from the
longest item. The same method then found the title text sitting with 1 pixel
of space above the ink and 6 below.

The method: `sips -c <h> <w> --cropOffset <y> <x> in.png --out crop.png` to
cut both, `sips -z` to enlarge, and a few lines of Python over the PPM to
find the first and last rows holding dark pixels. Scan the whole width, not
one column: measuring a single column caught an x-height letter and
understated the error.

**Why:** a described difference is an opinion; a measured one is a number
that names the line of code to change.

**How to apply:** when Andy says something looks wrong, measure before
touching anything, and show him the crops so he can judge rather than take
my word. See [[check-the-screen-not-the-code]].
