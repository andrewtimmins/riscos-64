/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* mono.h: text in the editor's own (monospaced) font on a grid of cells,
 * for the windows that show program output and code without a Scintilla
 * view: the terminal and build panels, the diff tab.  One Font_Paint a
 * run, placed by its column, so that columns line up whatever the font
 * does with a glyph it lacks. */

#ifndef STUDIO_MONO_H
#define STUDIO_MONO_H

#include "wimp.h"
#include "../parts/studio_parts.h"

namespace mono {

struct Font {
	long regular = 0, bold = 0;
	int cellW = 16, lineH = 40, base = 10;
	std::string name;
	int size = 0;
};

inline Font &Get() {
	static Font f;
	int size = 11;
	const char *name = studio_font(&size);
	if (f.regular != 0 && f.name == name && f.size == size)
		return f;
	if (f.regular != 0)
		(void)_swix(Font_LoseFont, _IN(0), f.regular);
	if (f.bold != 0 && f.bold != f.regular)
		(void)_swix(Font_LoseFont, _IN(0), f.bold);
	f.regular = f.bold = 0;
	f.name = name;
	f.size = size;
	const long size16 = size * 16L;
	const std::string face = f.name.substr(0, f.name.find('.'));
	auto find = [&](const std::string &id) {
		long h = 0;
		const std::string full = id + "\\EUTF8";
		if (_swix(Font_FindFont, _INR(1, 5) | _OUT(0), full.c_str(), size16, size16, 0L, 0L, &h) != nullptr)
			return 0L;
		return h;
	};
	for (const std::string &id : { face + ".Regular", face + ".Medium", face, std::string("Corpus.Medium") })
		if ((f.regular = find(id)) != 0)
			break;
	for (const std::string &id : { face + ".Bold", std::string("Corpus.Bold") })
		if ((f.bold = find(id)) != 0)
			break;
	if (f.bold == 0)
		f.bold = f.regular;
	/* a point is 2.5 OS units at 180 to the inch */
	f.lineH = std::max(16, (size * 13 / 4 + 3) & ~3);
	f.base = f.lineH / 4;
	f.cellW = size * 3 / 2;
	long x = 0;
	if (f.regular != 0 && _swix(Font_ScanString, _INR(0, 4) | _IN(7) | _OUT(3), f.regular, "M", (1L << 8) | (1L << 7),
				    0x7FFFFFFFL, 0x7FFFFFFFL, 1L, &x) == nullptr && x > 0)
		f.cellW = std::max(4, static_cast<int>((x + 200) / 400));
	return f;
}

/* n bytes of UTF-8 with the left of the first cell at x and the bottom
 * of the line at y (screen OS units). */
inline void Paint(int x, int y, const char *s, size_t n, uint32_t fg, uint32_t bg, bool bold = false) {
	const Font &f = Get();
	const long h = bold ? f.bold : f.regular;
	if (h == 0 || n == 0)
		return;
	/* The Font Manager's colours are the whole machine's, and another
	 * task's text can be painted between ours being set and our paint
	 * (Sources.Lib.Scintilla riscos64 PlatRISCOS.cxx, Paint, has the
	 * story): if they are not what was set once the paint is done, it is
	 * done again. */
	for (int attempt = 0; attempt < 3; attempt++) {
		long saysBack = -1, saysFore = -1, nowBack = -2, nowFore = -2;
		(void)_swix(ColourTrans_SetFontColours, _INR(0, 3), h, wimp::Palette(bg), wimp::Palette(fg), 14L);
		const bool known = _swix(Font_CurrentRGB, _OUTR(1, 2), &saysBack, &saysFore) == nullptr;
		(void)_swix(Font_Paint, _INR(0, 4) | _IN(7), h, s, (1L << 4) | (1L << 7) | (1L << 8), static_cast<long>(x),
			    static_cast<long>(y + f.base), static_cast<long>(n));
		if (!known || _swix(Font_CurrentRGB, _OUTR(1, 2), &nowBack, &nowFore) != nullptr ||
		    (nowBack == saysBack && nowFore == saysFore))
			break;
	}
}

/* The redraw loop every window of ours has: draw is given the screen
 * position of the work area's origin and the clip box. */
template <typename Draw> void Redraw(int32_t window, int32_t *b, Draw draw) {
	long more = 0;
	b[0] = window;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	while (more != 0) {
		draw(b[1] - b[5], b[4] - b[6], b[7], b[8], b[9], b[10]);
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

/* Scroll a nested window of ours to a place without moving it. */
inline void ScrollTo(int32_t window, int sy) {
	wimp::State s {};
	if (!wimp::IsOpen(window) || !wimp::GetState(window, s))
		return;
	int32_t b[8] = { window, s.x0, s.y0, s.x1, s.y1, s.sx, sy, s.behind };
	(void)_swix(Wimp_OpenWindow, _IN(1), b);
}

}

#endif
