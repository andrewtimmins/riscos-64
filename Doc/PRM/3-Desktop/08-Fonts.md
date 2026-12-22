# 8. Fonts

## Introduction

The Font Manager (module title `FontManager`, SWI chunk &40080) is a C
implementation of RISC OS 5.30's: every SWI from Font_CacheAddr to
Font_EnumerateCharacters is present at the same number, and RISC OS outline
fonts (Outlines and IntMetrics files, encodings, `Font$Path`) work as before
(`Sources/Video/Render/Fonts/FontManager/cmhg`). The module is SMP-safe.

**New:** TrueType, OpenType, WOFF, WOFF2 and Type 1 files dropped into a
font directory are fonts like any other; colour glyphs (emoji) are painted
as pictures; a UTF-8 font, RISC OS or modern, borrows missing characters
and emoji from fallback faces (a colour font, Noto Sans, Noto Sans CJK). **Changed:** the desktop's own fonts are installed before the
Window Manager first looks for the desktop font.

## Overview

| Format | Leaf name suffix | Source |
|---|---|---|
| TrueType | `/ttf`, `/ttc` (collections) | `c/sfnt` |
| OpenType (CFF outlines) | `/otf`, `/otc` | `c/sfnt`, `c/cff` |
| WOFF, WOFF2 | `/woff`, `/woff2` | `c/woff` (WOFF2 uses Brotli, `upstream/brotli`) |
| Type 1 | `/pfb`, `/pfa` | `c/type1` |
| Colour glyphs | COLR/CPAL layers, CBDT and sbix PNGs | `c/colour`, `c/png` |

The suffix test is on the text after the last `/` (or `,`) in the leaf,
case-insensitive (`c/faces`, `font_face_leaf`).

## Technical details

### Where modern font files are found

Each prefix in `Font$Path` is scanned, up to six directories deep (an
`Encodings` directory at the top is skipped). Every file whose leaf has one
of the suffixes above is opened and each face in it becomes a font
(`c/listfonts`, `scan_faces`). The list is rebuilt on a font recache, and
an identifier not yet known causes one recache before Font_FindFont gives
up (`font_listfonts_face`).

### How such fonts are named

A face's identifier is built from its family and style names
(`c/faces`, `font_face_identifier`):

1. The family name with everything but letters, digits, `-` and `_` removed
   (the PostScript name if the family is empty; `Font` if both are).
2. Each word of the style name, cleaned the same way, appended after a `.`.
3. If no style word was added, `.Regular`.

So DejaVu Sans Bold is `DejaVuSans.Bold`, and a face with style "Bold
Italic" is `<Family>.Bold.Italic`. **A name a RISC OS font already has is
that RISC OS font**: a modern file with the same identifier is not listed
(`listed`). These fonts appear in Font_ListFonts and the font menus like
any other, grouped by family.

### What the rest of the Font Manager sees

A modern face is turned into the same internal font as a RISC OS font
(`c/faces`, header):

- characters are the face's glyphs (internal code = glyph index), 32 to a
  chunk, as the cache keeps them;
- the alphabet's codes go to glyphs through the face's cmap: Unicode for a
  UTF8-encoded font, RISC OS Latin 1 otherwise, a symbol font's own codes;
  code &99 (minus) falls back to the hyphen and &A0 to the space;
- design units are the face's units per em; outlines are given flattened or
  as curves to the rasteriser, matrices, cache and Draw output unchanged;
- metrics are an IntMetrics file built in memory (widths and the
  miscellaneous area in thousandths of an em, kern pairs among Latin 1), so
  Font_ReadFontMetrics and everything that reads widths works unchanged;
  kerning while painting asks the face for any pair;
- a file opened at several sizes is loaded once.

### Font_FindFont and the `\F` form (changed)

Font_FindFont accepts an identifier either as the leading text of the font
string or in a `\F` field, as RISC OS 5.30's font strings do
(`"\FDejaVuSans.Bold\EUTF8"`, which Font_DecodeMenu gives back and Edit and
Draw pass on). The identifier ends at a space, a control character or the
next `\`. `\M` (a matrix, six integers) is honoured
(`c/outlines`, `identifier`, `parse_matrix`). Modern faces are found by the
same identifiers.

Font_ReadDefn with R3 = "FULL" (&4C4C5546) returns `\F<identifier>` and
`\E<encoding>` if the font has one, zero-terminated in R1, or the size
needed in R2 if R1 = 0. No `\f` (no territory supplies one) and no `\M`
(`c/font`, `F_ReadDefn`).

### Colour glyphs and emoji fallback (new)

A colour font's glyph is a picture: COLR layers (each a glyph outline in a
CPAL colour or the text's own), or a CBDT or sbix PNG. Font_Paint paints it
as a picture **only** on a 16 or 32 bits per pixel screen or sprite with an
untransformed paint; anywhere else (fewer colours, a transformed paint,
output to a Draw buffer) the glyph is drawn as any other, by its monochrome
outline if it has one. Pictures are cached in an arena of their own (half a
megabyte, 512 entries, up to 256 pixels a side), emptied when full or when
any font is lost (`c/colour`, header; `ARENA`, `ENTRIES`, `MAX_SIDE`).

**Fallback faces.** A **UTF8-encoded** font, a RISC OS font (Outlines
files) or a non-colour modern face, has an ordered list of fallback faces,
set when it is found (`c/faces`, "fallback faces", `font_fallback_open`,
`font_fallback_map`, `font_face_resolve`; `c/listfonts`,
`font_listfonts_fallbacks`):

1. the first colour face in the font list (emoji), if any;
2. each font named by the system variable **Font$Fallback** (new):
   identifiers separated by spaces, each used if it is a modern font
   file's face, listed or hidden behind a RISC OS font of the same name.
   If Font$Fallback is unset the list is
   `NotoSans.Regular NotoSansCJKJP.Regular`; set to "" it adds nothing.

A face the same as the font itself is skipped; a font has at most four.
Then:

- a character the font has no glyph for is taken from the first fallback
  that has one;
- characters U+1F000 to U+1FAFF (emoji presentation by default) are taken
  from a colour fallback **even if the font has a glyph**.

A fallback glyph's internal code is past the font's own (from 512 for a
RISC OS font), given out the first time any font asks for that glyph; at
most 16384 different fallback glyphs are given out while the module runs
(further ones draw nothing). Fallback glyphs are not kerned. Under
`*Configure Alphabet UTF8` every font the desktop finds is UTF8-encoded,
so Greek, Cyrillic, Chinese, Japanese and Korean file names and text
show in the desktop font's place from Noto Sans (the TTF in
`!Boot.Resources.!Fonts.NotoSans`) and Noto Sans CJK
(`!Boot.Resources.!Fonts.NotoSansCJK`) (Regular weight only; a bold
font's CJK characters are Regular). Fonts found with the Latin 1 encoding
have no fallback.

### The font start-up order (changed)

The Window Manager looks for the desktop font (Wimp$Font) at the first
Wimp_Initialise. On RISC OS 5.30 the boot fonts in `!Boot.Resources.!Fonts`
are installed only when the boot sequence Filer_Boots the resources, after
the desktop has started, so the desktop draws in the system font until
Message_FontChanged. RiscOS-64's **Desktop** module installs `!Fonts`
first: before starting the desktop (and again after a log-in, whose
PreDesk may name another font) it runs `*FontInstall <BootResources$Dir>.!Fonts.`
in a task of its own, if Wimp$Font is set and the directory exists
(`Sources/Desktop/Desktop/c/module`, `theme_font`). *FontInstall adds a
prefix only once, so the later Filer_Boot changes nothing.

If the font is still missing when the Wimp first looks, the Wimp tries
again at the next poll after Service_FontsChanged (&6E), which the Font
Manager issues after scanning a directory (`Sources/Desktop/Wimp/c/wimp`,
`wimp_service`).

The Desktop module sets Wimp$Font to `Homerton.Medium`, Wimp$FontSize and
Wimp$FontWidth to 192 if they are unset (`default_font`); the Modern theme
page sets Inter (`Configure/c/themesetup`).

## SWI calls

All Font Manager SWIs are **unchanged** in their interfaces. Behaviour
differences are those above (modern faces, colour paint, FindFont's `\F`,
ReadDefn "FULL"). Font_ReadInfo returns the box the glyphs actually occupy
(the ink box), which desktop layout depends on.

## * Commands

*FontInfo, *FontInstall, *FontLibrary, *FontRemove and the *Configure
FontMax keywords are **unchanged**. *FontPaintTest is a test command.

## Application notes

- To use a TrueType or OpenType font, copy the file into a directory on
  Font$Path (for example the `!Fonts` directory) and run *FontInstall on
  its prefix, or recache. Select it by its identifier,
  `<Family>.<Style words>`.
- For emoji and other non-Latin text, open a font with the UTF8 encoding
  (`\EUTF8`) and paint UTF-8 strings: characters the font lacks come from
  its fallback faces (Font$Fallback).
- Expect colour glyphs only on 16 and 32 bpp output; printing (Draw
  output) uses the outlines.

## Related

- [Chapter 2: the desktop font in Modern](02-Themes.md)
- `Doc/Plans/Fonts` (design)
