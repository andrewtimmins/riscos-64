# Icon style (10/12/2026)

One house style for every icon we make. This is what the generators already
draw; this page names the rules so a new icon is drawn to them, and says
which generator makes which kind.

## Modern ("Paper")

- **Grid.** Everything is drawn on a 48 unit grid at four times the size and
  reduced (`Themes.mkpaper` `Icon`), each size drawn for itself, so small icons
  get fewer lines. 32 bits a pixel, straight alpha.
- **Sizes** (pixels at 90 x 90 dpi): large 34, small 17, Configure page 40,
  error box 42, Filer toolbar 24, Studio/TaskWindow toolbars 22. 180 dpi is
  double. The classic names are kept (`!app`, `sm!app`, `file_xxx`,
  `small_xxx`, `co_page`).
- **Application and Configure tile.** A rounded square, 4.5 to 43.5 on the
  grid, corner radius 10, a vertical gradient (top lighter, bottom darker, the
  pair in `TILES`), a one pixel white highlight at 35% along the top edge
  (large sizes only), a soft contact shadow (alpha 0.22, 1 unit down, blur 1.4).
  The glyph is white, flat, about 24 units across, centred; secondary
  parts are white at 50 to 70% alpha or the tile's dark colour at 20 to 30%.
  No letters, no outlines, no gradients inside the glyph.
- **Palette.** Gradient pairs from the `TILES` table: blue 4FA8FF/2F74E6
  (network, display, help), slate 8E99AA/5E6A7D (storage, input, bins),
  green 4FBF73/25975A (power, board, certificates), teal 3FC1C9/0F8B96,
  orange FFA24C/E0702B, red FF6B6B/D8394B, violet B794FF/7D52D9, pink
  FF7AC0/D23F8D, graphite 4C5566/2B313C (terminals, Unix), and !Studio's slate
  454E66/232838 for every developer tool. A new tile takes one of these pairs.
- **File types.** A white page (8,3 to 40,45, radius 3.5, folded corner,
  hairline edge, shadow alpha 0.14) with a one-colour glyph from `COL`
  18 units across. Folders are the blue "A" folder, `!Boot` the green one.
- **Devices and symbols.** Drives, the Bin, the paired phone and the icon bar
  helpers (Wi-Fi, Bluetooth, volume, battery, search) are drawn as objects or as
  a symbol in the text colour (dark ink on light, light ink on dark), not on
  a tile.
- **Toolbar glyphs** (Filer `tb_/td_`, !Studio `tb_/td_`, TaskWindow `tw_/tl_`):
  line drawings on a 24 unit grid, 2 units of stroke, round ends, dark ink for
  light themes and light ink for dark, one accent colour at most.
- **Light and dark** differ only where an icon is a symbol in the text colour.
- **Exceptions.** The Task Manager is RISC OS's green cog, the genuine 5.30
  artwork (Andy 05/12/2026). Third-party applications keep their own upstream
  icon (Paper tile via `png2sprite !SpritesP`).

## Classic

Classic icons are the 5.30 originals: 8 bits a pixel, black outline, flat
shaded colours, the 5.30 palette; the Configure page icons are
`CoSprite/22/11` made by `Configure/mkicons` in 5.30's standard (40 x 40
at 90 dpi, a mask). Classic is never redrawn in Modern's style. Applications
with their own classic RISC OS identity (Draw, Paint, Edit, Chars) keep the
5.30 artwork in Classic and the familiar glyph on a Paper tile in Modern.

## Which generator

| Kind | Generator |
|---|---|
| Modern application, Configure page, file-type, device, icon bar and error-box icons | `DesktopBoot/Themes/mkpaper` (add a glyph `g_*`, a `TILES` entry, then `APPS`, `CONFIGURE` or `TYPES`); writes `IconsSVG`/`IconsLSVG`; `mkpaper --bitmaps` writes the sprite files and a contact sheet |
| Modern window furniture | `Themes/mktools` (Tools, ToolsSVG) |
| Draw and Paint tool buttons | `Themes/mkapptools` (called by mkpaper) |
| Error-box marks | `Themes/mkmarks` |
| Classic Configure page icons | `DesktopBoot/Configure/mkicons` (`PAGES`) |
| Filer toolbar | `Desktop/Filer/Bin/mktoolbar` |
| !Studio toolbars / TaskWindow bar | `Apps/Studio/mktools`, `Desktop/TaskWindow/mktw` |
| An application's own Classic sprites | its own `mkapp`/`mksprite` (Classic only; Modern comes from the layer) |

A new application or page needs both: a Classic sprite from its own
generator and a Paper tile in `mkpaper`. A name missing from the layer
falls back to the Classic bitmap and looks wrong beside Paper.
