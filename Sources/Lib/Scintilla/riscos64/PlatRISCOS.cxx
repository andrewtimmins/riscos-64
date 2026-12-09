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

/* PlatRISCOS.cxx: Scintilla's Platform.h on the Font Manager, ColourTrans
 * and OS_Plot (Doc.Plans.DevTools 1.2; PlatRISCOS.h has the coordinates).
 *
 * Text is measured one character at a time with Font_ScanString and the
 * advances cached per font (ASCII in a table, the rest in a map), so a
 * style run costs no SWI once its characters have been seen; painting is
 * one Font_Paint per run at millipoint positions.  Line height comes from
 * the font's ascender and descender (Font_ReadFontMetrics' miscellaneous
 * area), not from Font_ReadInfo, which is the ink box of every glyph.
 * Scintilla is told to draw straight to the screen (no buffered drawing),
 * so a pixmap surface only remembers the colour it was filled with, which
 * is what the few patterns Scintilla makes with them need. */

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <ctime>

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <unordered_map>
#include <optional>
#include <algorithm>
#include <memory>
#include <array>

#include "ScintillaTypes.h"
#include "ScintillaMessages.h"
#include "Debugging.h"
#include "Geometry.h"
#include "Platform.h"
#include "UniConversion.h"

#include "PlatRISCOS.h"

extern "C" {
#include "kernel.h"
#include "swis.h"
}

using namespace Scintilla;
using namespace Scintilla::Internal;

#ifndef OS_Plot
#define OS_Plot 0x45
#endif
#ifndef OS_WriteN
#define OS_WriteN 0x46
#endif

/* --- the mode, time and counters ------------------------------------------------- */

namespace {

int xeig = 1, yeig = 1, screenW = 1920, screenH = 1080;
RiscOS::Counters counters;

/* The clock, only while the harness is timing. */
inline uint64_t T0() noexcept { return RiscOS::timing ? RiscOS::NowNs() : 0; }
inline void T1(uint64_t &sum, uint64_t t0) noexcept { if (RiscOS::timing) sum += RiscOS::NowNs() - t0; }

long ModeVar(long n, long dflt) {
	long v = dflt;
	if (_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, n, &v) != nullptr)
		return dflt;
	return v;
}

}

namespace Scintilla::Internal::RiscOS {

bool timing = false;

void ReadMode() noexcept {
	xeig = static_cast<int>(ModeVar(4, 1));
	yeig = static_cast<int>(ModeVar(5, 1));
	screenW = static_cast<int>(ModeVar(11, 1919)) + 1;
	screenH = static_cast<int>(ModeVar(12, 1079)) + 1;
}

int XEig() noexcept { return xeig; }
int YEig() noexcept { return yeig; }
int ScreenWidthPx() noexcept { return screenW; }
int ScreenHeightPx() noexcept { return screenH; }

uint64_t NowNs() noexcept {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return static_cast<uint64_t>(ts.tv_sec) * 1000000000u + static_cast<uint64_t>(ts.tv_nsec);
}

Counters &Count() noexcept { return counters; }
void ResetCounters() noexcept { counters = Counters{}; }

void SetGraphicsWindow(const int32_t clip[4]) noexcept {
	/* VDU 24 takes the inclusive corners. */
	const int32_t x0 = clip[0], y0 = clip[1];
	int32_t x1 = clip[2] - 1, y1 = clip[3] - 1;
	if (x1 < x0) x1 = x0 - 1;
	if (y1 < y0) y1 = y0 - 1;
	unsigned char v[9] = { 24,
		static_cast<unsigned char>(x0), static_cast<unsigned char>(x0 >> 8),
		static_cast<unsigned char>(y0), static_cast<unsigned char>(y0 >> 8),
		static_cast<unsigned char>(x1), static_cast<unsigned char>(x1 >> 8),
		static_cast<unsigned char>(y1), static_cast<unsigned char>(y1 >> 8) };
	(void)_swix(OS_WriteN, _INR(0, 1), v, 9L);
}

}

/* --- fonts ----------------------------------------------------------------------- */

namespace {

/* A character's UTF-8 at s (n bytes left): its code point and length; a
 * byte that does not start a valid sequence is that byte, alone. */
unsigned int DecodeUTF8(const unsigned char *s, size_t n, size_t &len) noexcept {
	const unsigned char c = s[0];
	if (c < 0x80) { len = 1; return c; }
	const int width = UTF8BytesOfLead[c];
	if (width <= 1 || static_cast<size_t>(width) > n) { len = 1; return c; }
	for (int i = 1; i < width; i++)
		if ((s[i] & 0xC0) != 0x80) { len = 1; return c; }
	len = static_cast<size_t>(width);
	if (width == 2) return ((c & 0x1Fu) << 6) | (s[1] & 0x3Fu);
	if (width == 3) return ((c & 0x0Fu) << 12) | ((s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
	return ((c & 0x07u) << 18) | ((s[1] & 0x3Fu) << 12) | ((s[2] & 0x3Fu) << 6) | (s[3] & 0x3Fu);
}

size_t EncodeUTF8(unsigned int cp, char *out) noexcept {
	if (cp < 0x80) { out[0] = static_cast<char>(cp); return 1; }
	if (cp < 0x800) {
		out[0] = static_cast<char>(0xC0 | (cp >> 6));
		out[1] = static_cast<char>(0x80 | (cp & 0x3F));
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = static_cast<char>(0xE0 | (cp >> 12));
		out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
		out[2] = static_cast<char>(0x80 | (cp & 0x3F));
		return 3;
	}
	out[0] = static_cast<char>(0xF0 | (cp >> 18));
	out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
	out[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
	out[3] = static_cast<char>(0x80 | (cp & 0x3F));
	return 4;
}

class FontRISCOS : public Font {
public:
	long handle = 0;
	double ascent = 10, descent = 3, average = 7;
	double ascii[128];
	std::unordered_map<unsigned int, double> wide;

	explicit FontRISCOS(const FontParameters &fp) {
		for (double &w : ascii)
			w = -1;
		Find(fp);
		Metrics();
	}
	~FontRISCOS() noexcept override {
		if (handle != 0)
			(void)_swix(Font_LoseFont, _IN(0), handle);
	}

	/* A character's advance, in pixels. */
	double Advance(unsigned int cp) {
		if (cp < 128 && ascii[cp] >= 0)
			return ascii[cp];
		if (cp >= 128) {
			auto it = wide.find(cp);
			if (it != wide.end())
				return it->second;
		}
		char u[4];
		const size_t n = EncodeUTF8(cp, u);
		double w = Scan(u, n);
		if (cp < 128)
			ascii[cp] = w;
		else
			wide[cp] = w;
		return w;
	}

	/* A string's width, in pixels, from one Font_ScanString. */
	double Scan(const char *s, size_t n) {
		long x = 0;
		if (handle == 0 || n == 0)
			return 0;
		const uint64_t t0 = T0();
		if (_swix(Font_ScanString, _INR(0, 4) | _IN(7) | _OUT(3), handle, s, (1L << 8) | (1L << 7),
			  0x7FFFFFFFL, 0x7FFFFFFFL, static_cast<long>(n), &x) != nullptr)
			x = 0;
		RiscOS::Count().scanCalls++;
		T1(RiscOS::Count().scanNs, t0);
		return static_cast<double>(x) / 400.0 / static_cast<double>(1 << xeig);
	}

private:
	bool Try(const std::string &name, long size16) {
		long h = 0;
		const std::string id = name + "\\EUTF8";
		if (_swix(Font_FindFont, _INR(1, 5) | _OUT(0), id.c_str(), size16, size16, 0L, 0L, &h) != nullptr || h == 0)
			return false;
		handle = h;
		return true;
	}

	void Find(const FontParameters &fp) {
		const bool bold = static_cast<int>(fp.weight) >= 600;
		const bool italic = fp.italic;
		long size16 = static_cast<long>(std::lround(fp.size * 16.0));
		if (size16 < 16)
			size16 = 16;
		std::string face = fp.faceName != nullptr && *fp.faceName ? fp.faceName : "JetBrainsMono";
		if (face.find('.') != std::string::npos) {           /* a RISC OS name: as given */
			if (Try(face, size16))
				return;
			face = face.substr(0, face.find('.'));
		}
		const char *styles[4][3] = {
			{ ".Regular", ".Medium", "" },
			{ ".Bold", ".Medium", ".Regular" },
			{ ".Italic", ".Medium.Oblique", ".Regular" },
			{ ".Bold.Italic", ".Bold.Oblique", ".Bold" },
		};
		const int which = (bold ? 1 : 0) + (italic ? 2 : 0);
		for (const char *style : styles[which])
			if (Try(face + style, size16))
				return;
		/* The ROM's monospaced font, then anything. */
		const char *fallback[4] = { "Corpus.Medium", "Corpus.Bold", "Corpus.Medium.Oblique", "Corpus.Bold.Oblique" };
		if (Try(fallback[which], size16) || Try("Corpus.Medium", size16))
			return;
		(void)Try("Homerton.Medium", size16);
	}

	void Metrics() {
		if (handle == 0)
			return;
		/* The miscellaneous area: words 10 and 11 are the descender and
		 * ascender in millipoints (FontManager c.scan, font_readfontmetrics). */
		int32_t misc[256] = {};
		long r4 = 0;
		const double unit = 400.0 * static_cast<double>(1 << yeig);
		if (_swix(Font_ReadFontMetrics, _INR(0, 7) | _OUT(4), handle, 0L, 0L, 0L, misc, 0L, 0L, 0L, &r4) == nullptr &&
		    r4 >= 48 && misc[11] > 0) {
			ascent = std::ceil(misc[11] / unit);
			descent = std::ceil(-static_cast<double>(misc[10]) / unit);
			if (descent < 1)
				descent = 1;
		} else {
			/* Font_ReadInfo: the ink box, in OS units. */
			long x0 = 0, y0 = 0, x1 = 0, y1 = 0;
			if (_swix(Font_ReadInfo, _IN(0) | _OUTR(1, 4), handle, &x0, &y0, &x1, &y1) == nullptr) {
				ascent = std::ceil(static_cast<double>(y1) / (1 << yeig));
				descent = std::ceil(-static_cast<double>(y0) / (1 << yeig));
			}
		}
		average = Advance('n');
		if (average <= 0)
			average = 7;
	}
};

const FontRISCOS *FontOf(const Font *f) noexcept {
	return static_cast<const FontRISCOS *>(f);
}

FontRISCOS *FontOf(Font *f) noexcept {
	return static_cast<FontRISCOS *>(f);
}

}

std::shared_ptr<Font> Font::Allocate(const FontParameters &fp) {
	return std::make_shared<FontRISCOS>(fp);
}

/* --- the surface ----------------------------------------------------------------- */

namespace {

uint32_t PaletteOf(ColourRGBA c) noexcept {
	return (static_cast<uint32_t>(c.GetBlue()) << 24) | (static_cast<uint32_t>(c.GetGreen()) << 16) |
	       (static_cast<uint32_t>(c.GetRed()) << 8);
}

/* What the Font Manager and the VDU were last told, so that a run of the
 * same colour costs nothing. */
uint32_t gcolNow = 0xFFFFFFFFu;
bool gcolValid = false;
long fontColourHandle = -1;
uint32_t fontFore = 0, fontBack = 0;
/* What the Font Manager says its colours are once ours are set
 * (Font_CurrentRGB): see Paint. */
long fontSaysBack = -1, fontSaysFore = -1;

bool FontColoursOurs() noexcept {
	long b = 0, f = 0;
	return _swix(Font_CurrentRGB, _OUTR(1, 2), &b, &f) != nullptr || (b == fontSaysBack && f == fontSaysFore);
}

void Plot(long code, long x, long y) noexcept {
	(void)_swix(OS_Plot, _INR(0, 2), code, x, y);
	RiscOS::Count().plotCalls++;
}

class SurfaceRISCOS : public Surface {
	bool initialised = false;
	bool pixmap = false;              /* remembers a colour, draws nothing */
	RiscOSDrawTarget *target = nullptr;
	std::vector<std::array<int32_t, 4>> clips;
	SurfaceMode mode;
public:
	ColourRGBA patternColour = ColourRGBA(0, 0, 0);

	SurfaceRISCOS() noexcept = default;
	~SurfaceRISCOS() noexcept override { Release(); }

	void Init(WindowID) override { initialised = true; }
	void Init(SurfaceID sid, WindowID) override {
		target = static_cast<RiscOSDrawTarget *>(sid);
		initialised = true;
		gcolValid = false;
		fontColourHandle = -1;
	}
	std::unique_ptr<Surface> AllocatePixMap(int, int) override {
		auto s = std::make_unique<SurfaceRISCOS>();
		s->pixmap = true;
		s->initialised = true;
		s->mode = mode;
		return s;
	}
	void SetMode(SurfaceMode mode_) override { mode = mode_; }
	void Release() noexcept override {
		if (target != nullptr && !clips.empty())
			RiscOS::SetGraphicsWindow(target->clip);
		clips.clear();
		target = nullptr;
		initialised = false;
	}
	int SupportsFeature(Supports) noexcept override { return 0; }
	bool Initialised() override { return initialised; }
	int LogPixelsY() override { return 180 >> yeig; }
	int PixelDivisions() override { return 1; }
	int DeviceHeightFont(int points) override { return points * LogPixelsY() / 72; }

	bool Drawing() const noexcept { return target != nullptr && !pixmap; }

	void Colour(ColourRGBA c) {
		const uint32_t p = PaletteOf(c);
		if (gcolValid && p == gcolNow)
			return;
		(void)_swix(ColourTrans_SetGCOL, _IN(0) | _INR(3, 4), static_cast<long>(p), 0L, 0L);
		RiscOS::Count().colourCalls++;
		gcolNow = p;
		gcolValid = true;
	}

	long X(XYPOSITION x) const noexcept { return target->ox + (static_cast<long>(std::floor(x)) << xeig); }
	long Y(XYPOSITION y) const noexcept { return target->oy - (static_cast<long>(std::floor(y)) << yeig); }

	void FillRect(PRectangle rc, ColourRGBA c) {
		if (pixmap) { patternColour = c; return; }
		if (!Drawing())
			return;
		const long l = static_cast<long>(std::floor(rc.left)), r = static_cast<long>(std::ceil(rc.right));
		const long t = static_cast<long>(std::floor(rc.top)), b = static_cast<long>(std::ceil(rc.bottom));
		if (r <= l || b <= t)
			return;
		const uint64_t t0 = T0();
		Colour(c);
		Plot(4, target->ox + (l << xeig), target->oy - (b << yeig));
		Plot(96 + 5, target->ox + (r << xeig) - 1, target->oy - (t << yeig) - 1);
		T1(RiscOS::Count().plotNs, t0);
	}

	void Line(Point a, Point b, ColourRGBA c) {
		if (pixmap) { patternColour = c; return; }
		if (!Drawing())
			return;
		Colour(c);
		Plot(4, X(a.x), Y(a.y) - 1);
		Plot(5, X(b.x), Y(b.y) - 1);
	}

	void LineDraw(Point start, Point end, Stroke stroke) override {
		/* Scintilla's lines run to just short of their end. */
		Point e = end;
		if (e.x > start.x) e.x -= 1; else if (e.x < start.x) e.x += 1;
		if (e.y > start.y) e.y -= 1; else if (e.y < start.y) e.y += 1;
		Line(start, e, stroke.colour);
	}
	void PolyLine(const Point *pts, size_t npts, Stroke stroke) override {
		for (size_t i = 1; i < npts; i++)
			Line(pts[i - 1], pts[i], stroke.colour);
	}
	void Polygon(const Point *pts, size_t npts, FillStroke fillStroke) override {
		if (pixmap) { patternColour = fillStroke.fill.colour; return; }
		if (!Drawing() || npts < 3)
			return;
		Colour(fillStroke.fill.colour);
		for (size_t i = 2; i < npts; i++) {
			Plot(4, X(pts[0].x), Y(pts[0].y) - 1);
			Plot(4, X(pts[i - 1].x), Y(pts[i - 1].y) - 1);
			Plot(85, X(pts[i].x), Y(pts[i].y) - 1);
		}
		for (size_t i = 0; i < npts; i++)
			Line(pts[i], pts[(i + 1) % npts], fillStroke.stroke.colour);
	}
	void RectangleDraw(PRectangle rc, FillStroke fillStroke) override {
		FillRect(rc, fillStroke.fill.colour);
		RectangleFrame(rc, Stroke(fillStroke.stroke.colour));
	}
	void RectangleFrame(PRectangle rc, Stroke stroke) override {
		const ColourRGBA c = stroke.colour;
		const XYPOSITION w = stroke.width < 1 ? 1 : std::floor(stroke.width);
		FillRect(PRectangle(rc.left, rc.top, rc.right, rc.top + w), c);
		FillRect(PRectangle(rc.left, rc.bottom - w, rc.right, rc.bottom), c);
		FillRect(PRectangle(rc.left, rc.top + w, rc.left + w, rc.bottom - w), c);
		FillRect(PRectangle(rc.right - w, rc.top + w, rc.right, rc.bottom - w), c);
	}
	void FillRectangle(PRectangle rc, Fill fill) override { FillRect(rc, fill.colour); }
	void FillRectangleAligned(PRectangle rc, Fill fill) override { FillRect(PixelAlign(rc, 1), fill.colour); }
	void FillRectangle(PRectangle rc, Surface &surfacePattern) override {
		FillRect(rc, static_cast<SurfaceRISCOS &>(surfacePattern).patternColour);
	}
	void RoundedRectangle(PRectangle rc, FillStroke fillStroke) override { RectangleDraw(rc, fillStroke); }
	void AlphaRectangle(PRectangle rc, XYPOSITION, FillStroke fillStroke) override {
		/* No alpha in 2a: an opaque fill when it is mostly opaque, and the
		 * frame when the frame is. */
		if (fillStroke.fill.colour.GetAlpha() >= 0x80)
			FillRect(rc, fillStroke.fill.colour.Opaque());
		if (fillStroke.stroke.colour.GetAlpha() >= 0x80)
			RectangleFrame(rc, Stroke(fillStroke.stroke.colour.Opaque(), fillStroke.stroke.width));
	}
	void GradientRectangle(PRectangle rc, const std::vector<ColourStop> &stops, GradientOptions) override {
		if (!stops.empty())
			FillRect(rc, stops[stops.size() / 2].colour.Opaque());
	}
	void DrawRGBAImage(PRectangle, int, int, const unsigned char *) override {}
	void Ellipse(PRectangle rc, FillStroke fillStroke) override {
		if (pixmap) { patternColour = fillStroke.fill.colour; return; }
		if (!Drawing())
			return;
		const Point c = rc.Centre();
		const XYPOSITION r = std::min(rc.Width(), rc.Height()) / 2;
		Colour(fillStroke.fill.colour);
		Plot(4, X(c.x), Y(c.y));
		Plot(157, X(c.x + r), Y(c.y));
	}
	void Stadium(PRectangle rc, FillStroke fillStroke, Ends) override { RectangleDraw(rc, fillStroke); }
	void Copy(PRectangle, Point, Surface &) override {}

	std::unique_ptr<IScreenLineLayout> Layout(const IScreenLine *) override { return {}; }

	/* --- text --- */

	void Paint(const Font *font_, PRectangle rc, XYPOSITION ybase, std::string_view text, ColourRGBA fore,
		   std::optional<ColourRGBA> back) {
		if (!Drawing() || text.empty())
			return;
		const FontRISCOS *f = FontOf(font_);
		if (f->handle == 0)
			return;
		const uint64_t t0 = T0();
		const uint32_t fp = PaletteOf(fore);
		const uint32_t bp = back ? PaletteOf(*back) : PaletteOf(fore);
		/* x to the millipoint, y on the baseline's pixel boundary */
		const long xm = static_cast<long>(std::lround((static_cast<double>(target->ox) +
							       rc.left * static_cast<double>(1 << xeig)) * 400.0));
		const long ym = Y(ybase) * 400L;
		long flags = (1L << 8) | (1L << 7);
		if (!back)
			flags |= 1L << 11;                    /* blended on what is there */
		std::string converted;
		const char *s = text.data();
		size_t n = text.size();
		if (mode.codePage != CpUtf8) {        /* Latin 1 to the font's UTF-8 */
			converted.reserve(n * 2);
			for (unsigned char c : text) {
				char u[4];
				converted.append(u, EncodeUTF8(c, u));
			}
			s = converted.data();
			n = converted.size();
		}
		/* The Font Manager's colours are one setting for the whole
		 * machine, and tasks are pre-emptive: another's text can be
		 * painted between these colours being set and this Font_Paint,
		 * and the run then comes out in the other's ink (seen on the
		 * Pinebook, 09/12/2026: words in a flat near-black all over the
		 * dark theme, where it shows; on a white page it passed for
		 * text).  So what was set is not trusted: the Manager is asked
		 * what its colours are (a read) before the paint, and again
		 * after; if they were changed under the paint the run is done
		 * again, its background first when it has one. */
		for (int attempt = 0; attempt < 3; attempt++) {
			if (attempt > 0 || fontColourHandle != f->handle || fontFore != fp || fontBack != bp || !FontColoursOurs()) {
				(void)_swix(ColourTrans_SetFontColours, _INR(0, 3), f->handle, static_cast<long>(bp),
					    static_cast<long>(fp), 14L);
				RiscOS::Count().colourCalls++;
				fontColourHandle = f->handle;
				fontFore = fp;
				fontBack = bp;
				fontSaysBack = fontSaysFore = -1;
				(void)_swix(Font_CurrentRGB, _OUTR(1, 2), &fontSaysBack, &fontSaysFore);
			}
			(void)_swix(Font_Paint, _INR(0, 4) | _IN(7), f->handle, s, flags, xm, ym, static_cast<long>(n));
			RiscOS::Count().paintCalls++;
			if (FontColoursOurs())
				break;
			RiscOS::Count().colourClashes++;
			if (back)
				FillRect(rc, *back);
		}
		T1(RiscOS::Count().paintNs, t0);
	}

	void DrawTextNoClip(PRectangle rc, const Font *font_, XYPOSITION ybase, std::string_view text, ColourRGBA fore,
			    ColourRGBA back) override {
		FillRect(rc, back);
		Paint(font_, rc, ybase, text, fore, back);
	}
	void DrawTextClipped(PRectangle rc, const Font *font_, XYPOSITION ybase, std::string_view text, ColourRGBA fore,
			     ColourRGBA back) override {
		FillRect(rc, back);
		SetClip(rc);
		Paint(font_, rc, ybase, text, fore, back);
		PopClip();
	}
	void DrawTextTransparent(PRectangle rc, const Font *font_, XYPOSITION ybase, std::string_view text,
				 ColourRGBA fore) override {
		Paint(font_, rc, ybase, text, fore, std::nullopt);
	}
	void MeasureWidths(const Font *font_, std::string_view text, XYPOSITION *positions) override {
		FontRISCOS *f = FontOf(const_cast<Font *>(font_));
		if (mode.codePage == CpUtf8) {
			MeasureWidthsUTF8(font_, text, positions);
			return;
		}
		XYPOSITION x = 0;
		for (size_t i = 0; i < text.size(); i++) {
			x += f->Advance(static_cast<unsigned char>(text[i]));
			positions[i] = x;
		}
	}
	XYPOSITION WidthText(const Font *font_, std::string_view text) override {
		if (text.empty())
			return 0;
		std::vector<XYPOSITION> p(text.size());
		MeasureWidths(font_, text, p.data());
		return p.back();
	}
	void DrawTextNoClipUTF8(PRectangle rc, const Font *font_, XYPOSITION ybase, std::string_view text,
				ColourRGBA fore, ColourRGBA back) override {
		DrawTextNoClip(rc, font_, ybase, text, fore, back);
	}
	void DrawTextClippedUTF8(PRectangle rc, const Font *font_, XYPOSITION ybase, std::string_view text,
				 ColourRGBA fore, ColourRGBA back) override {
		DrawTextClipped(rc, font_, ybase, text, fore, back);
	}
	void DrawTextTransparentUTF8(PRectangle rc, const Font *font_, XYPOSITION ybase, std::string_view text,
				     ColourRGBA fore) override {
		DrawTextTransparent(rc, font_, ybase, text, fore);
	}
	void MeasureWidthsUTF8(const Font *font_, std::string_view text, XYPOSITION *positions) override {
		FontRISCOS *f = FontOf(const_cast<Font *>(font_));
		const unsigned char *s = reinterpret_cast<const unsigned char *>(text.data());
		const size_t n = text.size();
		XYPOSITION x = 0;
		size_t i = 0;
		while (i < n) {
			size_t len = 1;
			const unsigned int cp = DecodeUTF8(s + i, n - i, len);
			x += f->Advance(cp);
			for (size_t k = 0; k < len; k++)
				positions[i + k] = x;
			i += len;
		}
	}
	XYPOSITION WidthTextUTF8(const Font *font_, std::string_view text) override {
		if (text.empty())
			return 0;
		std::vector<XYPOSITION> p(text.size());
		MeasureWidthsUTF8(font_, text, p.data());
		return p.back();
	}
	XYPOSITION Ascent(const Font *font_) override { return FontOf(font_)->ascent; }
	XYPOSITION Descent(const Font *font_) override { return FontOf(font_)->descent; }
	XYPOSITION InternalLeading(const Font *) override { return 0; }
	XYPOSITION Height(const Font *font_) override { return Ascent(font_) + Descent(font_); }
	XYPOSITION AverageCharWidth(const Font *font_) override { return FontOf(font_)->average; }

	/* --- clipping: the Wimp's rectangle, narrowed --- */

	void SetClip(PRectangle rc) override {
		if (!Drawing())
			return;
		const int32_t *now = clips.empty() ? target->clip : clips.back().data();
		std::array<int32_t, 4> c = {
			std::max(now[0], static_cast<int32_t>(X(rc.left))),
			std::max(now[1], static_cast<int32_t>(Y(rc.bottom))),
			std::min(now[2], static_cast<int32_t>(X(rc.right))),
			std::min(now[3], static_cast<int32_t>(Y(rc.top))),
		};
		clips.push_back(c);
		RiscOS::SetGraphicsWindow(c.data());
	}
	void PopClip() override {
		if (!Drawing() || clips.empty())
			return;
		clips.pop_back();
		RiscOS::SetGraphicsWindow(clips.empty() ? target->clip : clips.back().data());
	}
	void FlushCachedState() override {
		gcolValid = false;
		fontColourHandle = -1;
	}
	void FlushDrawing() override {}
};

}

std::unique_ptr<Surface> Surface::Allocate(Technology) {
	return std::make_unique<SurfaceRISCOS>();
}

/* --- Window: what the view's owner does ------------------------------------------ */

namespace {

RiscOSView *ViewOf(WindowID wid) noexcept {
	return static_cast<RiscOSView *>(wid);
}

}

Window::~Window() noexcept = default;

void Window::Destroy() noexcept {
	/* A pop-up (the completion list, the call tip) leaves the screen; its
	 * owner keeps the Wimp window for the next time. */
	if (wid) {
		try {
			ViewOf(wid)->ViewShow(false);
		} catch (...) {
		}
	}
	wid = nullptr;
}

PRectangle Window::GetPosition() const {
	return wid ? ViewOf(wid)->ViewScreen() : PRectangle();
}

void Window::SetPosition(PRectangle rc) {
	if (wid)
		ViewOf(wid)->ViewSetPosition(rc);
}

void Window::SetPositionRelative(PRectangle rc, const Window *relativeTo) {
	if (relativeTo != nullptr) {
		const PRectangle r = relativeTo->GetPosition();
		rc.Move(r.left, r.top);
	}
	SetPosition(rc);
}

PRectangle Window::GetClientPosition() const {
	return wid ? ViewOf(wid)->ViewClient() : PRectangle();
}

void Window::Show(bool show) {
	if (wid)
		ViewOf(wid)->ViewShow(show);
}

void Window::InvalidateAll() {
	if (wid)
		ViewOf(wid)->ViewInvalidateAll();
}

void Window::InvalidateRectangle(PRectangle rc) {
	if (wid)
		ViewOf(wid)->ViewInvalidate(rc);
}

void Window::SetCursor(Cursor curs) {
	cursorLast = curs;
}

PRectangle Window::GetMonitorRect(Point) {
	return PRectangle(0, 0, RiscOS::ScreenWidthPx(), RiscOS::ScreenHeightPx());
}

/* --- pop-up windows -------------------------------------------------------------- */

namespace {

std::vector<RiscOSPopup *> &Popups() {
	static std::vector<RiscOSPopup *> all;
	return all;
}

}

RiscOSPopup::RiscOSPopup() {
	/* Wimp_CreateWindow's block: no furniture, painted here; the work
	 * area is never scrolled, so its extent only has to be big enough. */
	int32_t def[23] = {};
	def[2] = 200;
	def[3] = 200;
	def[6] = -1;
	def[7] = static_cast<int32_t>(0x80000000u | (1u << 6));
	unsigned char *colours = reinterpret_cast<unsigned char *>(def) + 32;
	colours[0] = 7; colours[1] = 2; colours[2] = 7; colours[3] = 255;
	colours[4] = 3; colours[5] = 1; colours[6] = 12;
	def[10] = 0;
	def[11] = -8192;
	def[12] = 8192;
	def[13] = 0;
	def[15] = 3 << 12;                                 /* clicks */
	def[16] = 1;
	long h = 0;
	if (_swix(Wimp_CreateWindow, _IN(1) | _OUT(0), def, &h) == nullptr)
		window = static_cast<int32_t>(h);
	Popups().push_back(this);
}

RiscOSPopup::~RiscOSPopup() {
	auto &all = Popups();
	all.erase(std::remove(all.begin(), all.end(), this), all.end());
	if (window != 0) {
		int32_t b[1] = { window };
		(void)_swix(Wimp_DeleteWindow, _IN(1), b);
	}
}

PRectangle RiscOSPopup::ViewClient() const {
	return PRectangle(0, 0, place.Width(), place.Height());
}

PRectangle RiscOSPopup::ViewScreen() const {
	return place;
}

void RiscOSPopup::ViewInvalidate(PRectangle rc) {
	if (!shown || window == 0)
		return;
	(void)_swix(Wimp_ForceRedraw, _INR(0, 4), static_cast<long>(window),
		    static_cast<long>(std::floor(rc.left)) << xeig, -(static_cast<long>(std::ceil(rc.bottom)) << yeig),
		    static_cast<long>(std::ceil(rc.right)) << xeig, -(static_cast<long>(std::floor(rc.top)) << yeig));
}

void RiscOSPopup::ViewInvalidateAll() {
	ViewInvalidate(ViewClient());
}

void RiscOSPopup::ViewSetPosition(PRectangle rc) {
	place = PRectangle(std::floor(rc.left), std::floor(rc.top), std::ceil(rc.right), std::ceil(rc.bottom));
	if (shown)
		ViewShow(true);
}

void RiscOSPopup::ViewShow(bool show) {
	if (window == 0)
		return;
	if (!show) {
		if (shown) {
			int32_t b[1] = { window };
			(void)_swix(Wimp_CloseWindow, _IN(1), b);
		}
		shown = false;
		return;
	}
	const int32_t h = static_cast<int32_t>(screenH);
	int32_t b[8] = { window,
		static_cast<int32_t>(place.left) << xeig, (h - static_cast<int32_t>(place.bottom)) << yeig,
		static_cast<int32_t>(place.right) << xeig, (h - static_cast<int32_t>(place.top)) << yeig,
		0, 0, -1 };
	(void)_swix(Wimp_OpenWindow, _IN(1), b);
	shown = true;
}

void RiscOSPopup::Redraw(int32_t *block, bool update) {
	long more = 0;
	block[0] = window;
	if (_swix(update ? Wimp_UpdateWindow : Wimp_RedrawWindow, _IN(1) | _OUT(0), block, &more) != nullptr)
		return;
	while (more != 0) {
		RiscOSDrawTarget target;
		target.ox = block[1] - block[5];
		target.oy = block[4] - block[6];
		for (int i = 0; i < 4; i++)
			target.clip[i] = block[7 + i];
		if (paint) {
			std::unique_ptr<Surface> surface = Surface::Allocate(Technology::Default);
			surface->Init(&target, this);
			surface->SetMode(SurfaceMode(CpUtf8, false));
			paint(surface.get(), ViewClient());
			surface->Release();
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), block, &more) != nullptr)
			break;
	}
}

bool RiscOS::PopupEvent(int reason, int32_t *block) {
	const int32_t handle = reason == 6 ? block[3] : block[0];
	if (reason != 1 && reason != 2 && reason != 3 && reason != 6)
		return false;
	for (RiscOSPopup *p : Popups()) {
		if (p->Handle() != handle || handle == 0)
			continue;
		if (reason == 1)
			p->Redraw(block, false);
		else if (reason == 2)
			(void)_swix(Wimp_OpenWindow, _IN(1), block);
		else if (reason == 3)
			p->ViewShow(false);
		else if (p->click) {
			const PRectangle at = p->ViewScreen();
			const Point pt(static_cast<XYPOSITION>(block[0] >> xeig) - at.left,
				       static_cast<XYPOSITION>(screenH - 1 - (block[1] >> yeig)) - at.top);
			p->click(pt, block[2]);
		}
		return true;
	}
	return false;
}

/* --- the list box: the completion list ------------------------------------------- */

namespace {

class ListBoxRISCOS : public ListBox {
	std::vector<std::string> items;
	int selected = -1;
	int top = 0;
	int visibleRows = 8;
	int lineHeight = 16;
	int aveCharWidth = 8;
	const Font *font = nullptr;
	IListBoxDelegate *delegate = nullptr;
	std::unique_ptr<RiscOSPopup> popup;
	ListOptions options;

	int Rows() const noexcept {
		return std::max(1, std::min(visibleRows, static_cast<int>(items.size())));
	}
	void Show() {
		if (selected >= 0) {
			if (selected < top)
				top = selected;
			if (selected >= top + Rows())
				top = selected - Rows() + 1;
		}
		top = std::max(0, std::min(top, static_cast<int>(items.size()) - Rows()));
		if (popup)
			popup->ViewInvalidateAll();
	}
	void PaintList(Surface *surface, PRectangle rc) {
		const ColourRGBA back = options.back.value_or(ColourRGBA(0xFF, 0xFF, 0xFF));
		const ColourRGBA fore = options.fore.value_or(ColourRGBA(0, 0, 0));
		const ColourRGBA backSel = options.backSelected.value_or(ColourRGBA(0x26, 0x4F, 0x9B));
		const ColourRGBA foreSel = options.foreSelected.value_or(ColourRGBA(0xFF, 0xFF, 0xFF));
		surface->FillRectangle(rc, Fill(back));
		if (font == nullptr)
			return;
		const XYPOSITION ascent = surface->Ascent(font);
		for (int row = 0; row < Rows(); row++) {
			const int n = top + row;
			if (n >= static_cast<int>(items.size()))
				break;
			const PRectangle line(rc.left + 1, rc.top + static_cast<XYPOSITION>(row * lineHeight), rc.right - 1,
					      rc.top + static_cast<XYPOSITION>((row + 1) * lineHeight));
			const bool sel = n == selected;
			PRectangle text = line;
			text.left += 4;
			if (sel)
				surface->FillRectangle(line, Fill(backSel));
			surface->DrawTextNoClipUTF8(text, font, line.top + ascent, items[static_cast<size_t>(n)],
						    sel ? foreSel : fore, sel ? backSel : back);
		}
		surface->RectangleFrame(rc, Stroke(ColourRGBA(0x80, 0x80, 0x80)));
	}
public:
	void SetFont(const Font *font_) override { font = font_; }
	void Create(Window &, int, Point, int lineHeight_, bool, Technology) override {
		lineHeight = std::max(lineHeight_, 4);
		if (!popup) {
			popup = std::make_unique<RiscOSPopup>();
			popup->paint = [this](Surface *s, PRectangle rc) { PaintList(s, rc); };
			popup->click = [this](Point pt, int buttons) {
				const int n = top + static_cast<int>(pt.y) / lineHeight;
				if ((buttons & (4 | 1)) == 0 || n < 0 || n >= static_cast<int>(items.size()))
					return;
				Select(n);
				if (delegate != nullptr) {
					ListBoxEvent event(ListBoxEvent::EventType::doubleClick);
					delegate->ListNotify(&event);
				}
			};
		}
		wid = static_cast<RiscOSView *>(popup.get());
	}
	void SetAverageCharWidth(int width) override { aveCharWidth = std::max(width, 1); }
	void SetVisibleRows(int rows) override { visibleRows = std::max(rows, 1); }
	int GetVisibleRows() const override { return visibleRows; }
	PRectangle GetDesiredRect() override {
		double widest = 0;
		FontRISCOS *f = FontOf(const_cast<Font *>(font));
		for (const std::string &item : items) {
			double w = 0;
			const unsigned char *s = reinterpret_cast<const unsigned char *>(item.data());
			for (size_t i = 0; i < item.size();) {
				size_t len = 1;
				const unsigned int cp = DecodeUTF8(s + i, item.size() - i, len);
				w += f != nullptr ? f->Advance(cp) : aveCharWidth;
				i += len;
			}
			widest = std::max(widest, w);
		}
		const double width = std::max(widest + 12, static_cast<double>(aveCharWidth * 12));
		return PRectangle(0, 0, static_cast<XYPOSITION>(std::ceil(width)),
				  static_cast<XYPOSITION>(Rows() * lineHeight + 1));
	}
	int CaretFromEdge() override { return 5; }
	void Clear() noexcept override { items.clear(); selected = -1; top = 0; }
	void Append(char *s, int = -1) override { items.emplace_back(s); }
	int Length() override { return static_cast<int>(items.size()); }
	void Select(int n) override {
		selected = n;
		Show();
		if (delegate != nullptr) {
			ListBoxEvent event(ListBoxEvent::EventType::selectionChange);
			delegate->ListNotify(&event);
		}
	}
	int GetSelection() override { return selected; }
	int Find(const char *prefix) override {
		const size_t n = strlen(prefix);
		for (size_t i = 0; i < items.size(); i++)
			if (items[i].compare(0, n, prefix) == 0)
				return static_cast<int>(i);
		return -1;
	}
	std::string GetValue(int n) override {
		return n >= 0 && n < Length() ? items[static_cast<size_t>(n)] : std::string();
	}
	void RegisterImage(int, const char *) override {}
	void RegisterRGBAImage(int, int, int, const unsigned char *) override {}
	void ClearRegisteredImages() override {}
	void SetDelegate(IListBoxDelegate *lbDelegate) override { delegate = lbDelegate; }
	void SetList(const char *list, char separator, char typesep) override {
		Clear();
		std::string cur;
		for (const char *p = list;; p++) {
			if (*p == separator || *p == 0) {
				const size_t t = cur.find(typesep);
				if (t != std::string::npos)
					cur.resize(t);
				if (!cur.empty())
					items.push_back(cur);
				cur.clear();
				if (*p == 0)
					break;
			} else
				cur += *p;
		}
	}
	void SetOptions(ListOptions options_) override { options = options_; }
};

}

ListBox::ListBox() noexcept = default;
ListBox::~ListBox() noexcept = default;

std::unique_ptr<ListBox> ListBox::Allocate() {
	return std::make_unique<ListBoxRISCOS>();
}

/* --- menus: the program owns the Menu button (Doc.Plans.DevTools 1.2) ------------ */

Menu::Menu() noexcept : mid(nullptr) {}
void Menu::CreatePopUp() {}
void Menu::Destroy() noexcept { mid = nullptr; }
void Menu::Show(Point, const Window &) {}

/* --- Platform -------------------------------------------------------------------- */

ColourRGBA Platform::Chrome() {
	return ColourRGBA(0xDD, 0xDD, 0xDD);
}

ColourRGBA Platform::ChromeHighlight() {
	return ColourRGBA(0xFF, 0xFF, 0xFF);
}

const char *Platform::DefaultFont() {
	return "JetBrainsMono";
}

int Platform::DefaultFontSize() {
	return 11;
}

unsigned int Platform::DoubleClickTime() {
	return 500;
}

void Platform::DebugDisplay(const char *s) noexcept {
	fputs(s, stderr);
}

void Platform::DebugPrintf(const char *format, ...) noexcept {
	char buffer[2000];
	va_list pArguments;
	va_start(pArguments, format);
	vsnprintf(buffer, sizeof buffer, format, pArguments);
	va_end(pArguments);
	Platform::DebugDisplay(buffer);
}

bool Platform::ShowAssertionPopUps(bool) noexcept {
	return false;
}

void Platform::Assert(const char *c, const char *file, int line) noexcept {
	char buffer[2000];
	snprintf(buffer, sizeof buffer, "Assertion [%s] failed at %s %d\n", c, file, line);
	Platform::DebugDisplay(buffer);
	abort();
}
