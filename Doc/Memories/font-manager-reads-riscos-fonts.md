---
name: font-manager-reads-riscos-fonts
description: RiscOS-64 has a Font Manager that renders RISC OS's own outline fonts; the format notes and the three traps
metadata:
  type: project
---

02/10/2026: `Sources/Video/Render/Fonts/FontManager` renders RISC OS's own
outline fonts (Homerton), anti-aliased, and the Wimp draws the whole desktop
with it. Format documentation is in the 32-bit tree at
`Video/Render/Fonts/FontManager/Doc/Formats` and is complete — read it rather
than guessing.

Three things that are not obvious and cost time:
- `Outlines0`/`IntMetric0` are in the font's **internal** encoding, not Latin 1.
  The `Encodings/_Base0` and `Encodings/Latin1` files map between them. Letters
  and digits coincide; `$` does not.
- A character can be built from others: a colon is two full stops, via the
  inclusion list after the terminator. An included glyph's bounding box must
  not overwrite the parent's.
- Without a glyph cache the desktop re-rasterises every character on every
  repaint and grinds to a halt.

**Why:** the outline font is most of what makes a RISC OS desktop look like
one; the system font looks like 1987.

**How to apply:** see `Doc/Interface/Desktop`, "Where it stands". Prototype
format work in Python against the real files first — it is far quicker than
iterating in C through QEMU. See [[desktop-is-running]] and
[[check-the-screen-not-the-code]].
