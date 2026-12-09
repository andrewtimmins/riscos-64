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

/* wimp.cxx: wimp.h's windows, menus and sprites. */

#include "wimp.h"

#include <map>

extern "C" {
#include "appspace.h"
}

namespace wimp {

namespace {

std::map<int32_t, char *> titles;              /* each titled window's indirected title */
std::map<std::string, bool> sprites;

/* A pane's own scroll bar (wimp.h). */
struct Bar {
	int32_t window = 0, bar = 0;
	bool detached = false;
	int sy = 1, shown = -1, extent = -1;   /* as last drawn */
};
std::map<int32_t, Bar> bars;                   /* by the window scrolled */
std::map<int32_t, int32_t> barTargets;         /* a bar's window to the window it scrolls */
void (*barColours)(int32_t, uint32_t *, uint32_t *) = nullptr;
int32_t dragBar = 0;                           /* the window whose slider is held */
int dragGrab = 0;                              /* from the pointer up to the slider's top */

constexpr int THUMB_MIN = 48, THUMB_INSET = 6;

/* What there is to scroll: the height shown, the height of the work
 * area, and how far down it is now. */
bool Scrolled(int32_t window, State &s, int *shown, int *extent) noexcept {
	if (!GetState(window, s))
		return false;
	*shown = s.y1 - s.y0;
	*extent = *shown;
	int32_t info[24] = { window };
	/* bit 0 of the pointer: the window without its icons */
	if (_swix(Wimp_GetWindowInfo, _IN(1), reinterpret_cast<uintptr_t>(info) | 1u) == nullptr)
		*extent = std::max(info[14] - info[12], *shown);
	return true;
}

/* The slider's place in a bar `length` high: from its top down to `top`,
 * `size` long; false if everything is showing. */
bool Slider(int length, int shown, int extent, int sy, int *top, int *size) noexcept {
	if (extent <= shown || shown <= 0 || length <= 0)
		return false;
	*size = std::clamp(static_cast<int>(static_cast<int64_t>(length) * shown / extent), std::min(THUMB_MIN, length), length);
	const int room = length - *size, range = extent - shown;
	*top = static_cast<int>(static_cast<int64_t>(room) * std::clamp(-sy, 0, range) / range);
	return true;
}

void ScrollTo(int32_t window, int sy) {
	State s {};
	int shown = 0, extent = 0;
	if (!Scrolled(window, s, &shown, &extent))
		return;
	sy = std::clamp(sy, -(extent - shown), 0);
	if (sy == s.sy)
		return;
	int32_t b[8] = { window, s.x0, s.y0, s.x1, s.y1, s.sx, sy, s.behind };
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 2L, b, static_cast<long>(window));
}

}

static bool barMaking = false;                 /* Create is making a bar's own window */

int32_t Create(uint32_t flags, int buttonType, int extentW, int extentH, int workBg, bool box) {
	int32_t def[22] = {};
	def[2] = box ? extentW : 800;
	def[3] = box ? extentH : 600;
	def[6] = -1;
	def[7] = static_cast<int32_t>(flags);
	unsigned char *colours = reinterpret_cast<unsigned char *>(def) + 32;
	colours[0] = 7; colours[1] = 2; colours[2] = 7; colours[3] = static_cast<unsigned char>(workBg);
	colours[4] = 3; colours[5] = 1; colours[6] = 12;
	if (box) {
		/* a dialogue box's, as 5.30's templates have them (Edit's
		 * xfer_send: 7, 2, 7, 1, 12, 14, 2, 0) */
		colours[4] = 12; colours[5] = 14; colours[6] = 2;
	}
	/* a pane: nothing of the Wimp's round it, and its scroll bar ours
	 * (wimp.h); one with both bars (the Designer's canvas) keeps the
	 * Wimp's */
	const bool pane = !box && (flags & (WF_TITLE | WF_BACK | WF_CLOSE | WF_TOGGLE | WF_SIZE | WF_HSCROLL)) == 0;
	const bool ownBar = pane && (flags & WF_VSCROLL) != 0;
	if (ownBar)
		def[7] = static_cast<int32_t>(flags &= ~WF_VSCROLL);
	if (pane)
		colours[7] = static_cast<unsigned char>(0x40 | (ownBar || barMaking ? 0x02 : 0));
	def[11] = -extentH;
	def[12] = extentW;
	def[15] = buttonType << 12;
	def[16] = 1;
	char *title = nullptr;
	if (flags & WF_TITLE) {
		/* an indirected title, as a template's (text, centred, filled) */
		title = static_cast<char *>(appspace_malloc(256));
		if (title == nullptr)
			return 0;
		strcpy(title, "Studio");
		def[14] = 0x13D;
		/* no smaller than this; a dialogue box is its work area's size */
		def[17] = box ? (extentH << 16) | extentW : (400 << 16) | 640;
		def[18] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(title));
		def[19] = -1;
		def[20] = 256;
	}
	long h = 0;
	if (_swix(Wimp_CreateWindow, _IN(1) | _OUT(0), def, &h) != nullptr)
		return 0;
	if (title != nullptr)
		titles[static_cast<int32_t>(h)] = title;
	if (ownBar) {
		Bar bar;
		bar.window = static_cast<int32_t>(h);
		barMaking = true;
		bar.bar = Create(WF_NEW, 3, BAR_W, 1 << 16, 255);
		barMaking = false;
		if (bar.bar != 0) {
			bars[bar.window] = bar;
			barTargets[bar.bar] = bar.window;
		}
	}
	return static_cast<int32_t>(h);
}

/* --- a pane's scroll bar --------------------------------------------------------- */

bool OwnScroll(int32_t window) noexcept { return bars.find(window) != bars.end(); }

int32_t BarOf(int32_t window) noexcept {
	const auto it = bars.find(window);
	return it == bars.end() ? 0 : it->second.bar;
}

int32_t BarTarget(int32_t bar) noexcept {
	const auto it = barTargets.find(bar);
	return it == barTargets.end() ? 0 : it->second;
}

void BarDetach(int32_t window) noexcept {
	const auto it = bars.find(window);
	if (it != bars.end())
		it->second.detached = true;
}

void BarColours(void (*fn)(int32_t, uint32_t *, uint32_t *)) noexcept { barColours = fn; }

void BarOpen(int32_t window, int32_t parent, int x0, int y0, int x1, int y1) noexcept {
	const auto it = bars.find(window);
	if (it == bars.end())
		return;
	int32_t b[8] = { it->second.bar, x0, y0, std::max(x1, x0 + 4), std::max(y1, y0 + 4), 0, 0, -1 };
	(void)_swix(Wimp_OpenWindow, _INR(1, 4), b, static_cast<long>(TASK), static_cast<long>(parent), 0L);
	it->second.shown = -1;
	ForceRedraw(it->second.bar, 0, -(1 << 16), BAR_W, 0);
}

void BarDraw(int32_t *b) {
	const int32_t window = BarTarget(b[0]);
	long more = 0;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	uint32_t track = 0xFFFFFF, thumb = 0xBDBDBD;
	if (barColours != nullptr)
		barColours(window, &track, &thumb);
	State s {};
	int shown = 0, extent = 0, top = 0, size = 0;
	const bool any = Scrolled(window, s, &shown, &extent);
	const auto it = bars.find(window);
	if (it != bars.end() && any) {
		it->second.sy = s.sy;
		it->second.shown = shown;
		it->second.extent = extent;
	}
	long xeig = 1, yeig = 1;
	(void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 4L, &xeig);
	(void)_swix(OS_ReadModeVariable, _INR(0, 1) | _OUT(2), -1L, 5L, &yeig);
	const int px = 1 << xeig, py = 1 << yeig;
	while (more != 0) {
		const int x0 = b[1], y1 = b[4], length = b[4] - b[2];
		Fill(b[7], b[8], b[9], b[10], track);
		if (any && Slider(length, shown, extent, s.sy, &top, &size)) {
			/* a pill: the corners of a slab cut back, a pixel row at a time */
			static const int cut[4] = { 3, 2, 1, 1 };
			const int tx0 = x0 + THUMB_INSET, tx1 = x0 + BAR_W - THUMB_INSET, ty1 = y1 - top, ty0 = ty1 - size;
			const int rows = std::min(4, size / (2 * py));
			for (int r = 0; r < rows; r++) {
				const int in = cut[4 - rows + r] * px;
				Fill(tx0 + in, ty1 - (r + 1) * py, tx1 - in, ty1 - r * py, thumb);
				Fill(tx0 + in, ty0 + r * py, tx1 - in, ty0 + (r + 1) * py, thumb);
			}
			Fill(tx0, ty0 + rows * py, tx1, ty1 - rows * py, thumb);
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

void BarClick(const int32_t *b) {
	const int32_t window = BarTarget(b[3]);
	State bar {}, s {};
	int shown = 0, extent = 0, top = 0, size = 0;
	if (window == 0 || (b[2] & 5) == 0 || !GetState(b[3], bar) || !Scrolled(window, s, &shown, &extent) ||
	    !Slider(bar.y1 - bar.y0, shown, extent, s.sy, &top, &size))
		return;
	const int y = bar.y1 - b[1];                   /* down from the bar's top */
	if (y < top)
		ScrollTo(window, s.sy + shown);        /* above the slider: a page up */
	else if (y >= top + size)
		ScrollTo(window, s.sy - shown);
	else {
		dragBar = window;
		dragGrab = y - top;
	}
}

bool BarDragging() noexcept { return dragBar != 0; }

void BarDrag() {
	int32_t ptr[5] = {};
	State bar {}, s {};
	int shown = 0, extent = 0, top = 0, size = 0;
	const int32_t barWin = BarOf(dragBar);
	if (dragBar == 0)
		return;
	if (_swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr || (ptr[2] & 5) == 0 || !GetState(barWin, bar) ||
	    !Scrolled(dragBar, s, &shown, &extent) || !Slider(bar.y1 - bar.y0, shown, extent, s.sy, &top, &size)) {
		dragBar = 0;
		return;
	}
	const int room = (bar.y1 - bar.y0) - size;
	if (room <= 0)
		return;
	const int want = std::clamp((bar.y1 - ptr[1]) - dragGrab, 0, room);
	ScrollTo(dragBar, -static_cast<int>(static_cast<int64_t>(want) * (extent - shown) / room));
}

void BarsSync() {
	for (auto &[window, bar] : bars) {
		State s {};
		int shown = 0, extent = 0;
		const bool open = IsOpen(bar.bar);
		if (!IsOpen(window)) {
			if (open)
				Close(bar.bar);
			continue;
		}
		if (!open || !Scrolled(window, s, &shown, &extent))
			continue;
		if (s.sy != bar.sy || shown != bar.shown || extent != bar.extent) {
			bar.sy = s.sy;
			bar.shown = shown;
			bar.extent = extent;
			ForceRedraw(bar.bar, 0, -(1 << 16), BAR_W, 0);
		}
	}
}

void BarsRedraw() {
	for (auto &[window, bar] : bars)
		if (IsOpen(bar.bar))
			ForceRedraw(bar.bar, 0, -(1 << 16), BAR_W, 0);
}

void ScrollBy(int32_t window, int up) {
	State s {};
	if (GetState(window, s))
		ScrollTo(window, s.sy + up);
}

int NearestColour(uint32_t rgb) noexcept {
	uint32_t pal[20] = {};
	if (_swix(Wimp_ReadPalette, _INR(1, 2), pal, 0x45555254L) != nullptr)
		return 7;
	int best = 7;
	long least = 1L << 40;
	for (int i = 0; i < 16; i++) {
		const long dr = static_cast<long>((pal[i] >> 8) & 0xFF) - static_cast<long>((rgb >> 16) & 0xFF);
		const long dg = static_cast<long>((pal[i] >> 16) & 0xFF) - static_cast<long>((rgb >> 8) & 0xFF);
		const long db = static_cast<long>((pal[i] >> 24) & 0xFF) - static_cast<long>(rgb & 0xFF);
		const long d = 3 * dr * dr + 6 * dg * dg + db * db;
		if (d < least) {
			least = d;
			best = i;
		}
	}
	return best;
}

void IconColours(int32_t window, int32_t icon, uint32_t fg, uint32_t bg) noexcept {
	if (window == 0 || icon < 0)
		return;
	int f = NearestColour(fg);
	const int k = NearestColour(bg);
	if (f == k)                                     /* never ink on itself */
		f = NearestColour(fg ^ 0xFFFFFF) == k ? (k == 7 ? 0 : 7) : NearestColour(fg ^ 0xFFFFFF);
	int32_t st[4] = { window, icon, static_cast<int32_t>((static_cast<uint32_t>(f) << 24) | (static_cast<uint32_t>(k) << 28)),
			  static_cast<int32_t>(0xFF000000u) };
	(void)_swix(Wimp_SetIconState, _IN(1), st);
}

void SetTitle(int32_t window, const std::string &title) {
	auto it = titles.find(window);
	if (it == titles.end() || title == it->second)
		return;
	snprintf(it->second, 256, "%s", title.c_str());
	/* the title bar: from the top of the visible area to the top of the
	 * outline, in screen coordinates (the Wimp reads the title again) */
	State s {};
	int32_t o[5] = { window, 0, 0, 0, 0 };
	if (GetState(window, s) && (s.flags & (1u << 16)) && _swix(Wimp_GetWindowOutline, _IN(1), o) == nullptr)
		(void)_swix(Wimp_ForceRedraw, _INR(0, 4), -1L, static_cast<long>(o[1]), static_cast<long>(s.y1),
			    static_cast<long>(o[3]), static_cast<long>(o[4]));
}

void SetExtent(int32_t window, int w, int h) {
	int32_t e[4] = { 0, -h, w, 0 };
	(void)_swix(Wimp_SetExtent, _INR(0, 1), static_cast<long>(window), e);
}

bool GetState(int32_t window, State &s) noexcept {
	int32_t b[9] = { window };
	if (window == 0 || _swix(Wimp_GetWindowState, _IN(1), b) != nullptr)
		return false;
	s.handle = b[0];
	s.x0 = b[1]; s.y0 = b[2]; s.x1 = b[3]; s.y1 = b[4];
	s.sx = b[5]; s.sy = b[6];
	s.behind = b[7];
	s.flags = static_cast<uint32_t>(b[8]);
	return true;
}

bool IsOpen(int32_t window) noexcept {
	State s {};
	return GetState(window, s) && (s.flags & (1u << 16)) != 0;
}

void Close(int32_t window) noexcept {
	if (window == 0 || !IsOpen(window))
		return;
	int32_t b[1] = { window };
	(void)_swix(Wimp_CloseWindow, _IN(1), b);
	const int32_t bar = BarOf(window);
	if (bar != 0 && IsOpen(bar)) {
		b[0] = bar;
		(void)_swix(Wimp_CloseWindow, _IN(1), b);
	}
	if (dragBar == window)
		dragBar = 0;
}

void OpenChild(int32_t window, int32_t parent, int x0, int y0, int x1, int y1, int sx, int sy) noexcept {
	const auto bar = bars.find(window);
	const bool beside = bar != bars.end() && !bar->second.detached && x1 - x0 > 2 * BAR_W;
	if (beside)
		x1 -= BAR_W;
	int32_t b[8] = { window, x0, y0, std::max(x1, x0 + 4), std::max(y1, y0 + 4), sx, sy, -1 };
	(void)_swix(Wimp_OpenWindow, _INR(1, 4), b, static_cast<long>(TASK), static_cast<long>(parent), 0L);
	if (beside)
		BarOpen(window, parent, x1, y0, x1 + BAR_W, y1);
}

void ForceRedraw(int32_t window, int x0, int y0, int x1, int y1) noexcept {
	if (window != 0)
		(void)_swix(Wimp_ForceRedraw, _INR(0, 4), static_cast<long>(window), static_cast<long>(x0),
			    static_cast<long>(y0), static_cast<long>(x1), static_cast<long>(y1));
}

void SetCaret(int32_t window) noexcept {
	/* an invisible caret: the view draws its own (bit 25) */
	(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(window), -1L, 0L, 0L, 1L << 25, 0L);
}

bool Held(int internalKey) noexcept {
	long r = 0;
	(void)_swix(OS_Byte, _INR(0, 1) | _OUT(1), 121L, static_cast<long>(internalKey ^ 0x80), &r);
	return (r & 0xFF) == 0xFF;
}

void Report(const char *text) noexcept {
	_kernel_oserror e;
	e.errnum = 0;
	snprintf(e.errmess, sizeof e.errmess, "%s", text);
	(void)_swix(Wimp_ReportError, _INR(0, 2), &e, 0x11L, "Studio");
}

bool SpriteExists(const char *name) noexcept {
	try {
		auto it = sprites.find(name);
		if (it != sprites.end())
			return it->second;
		const bool there = _swix(Wimp_SpriteOp, _IN(0) | _IN(2), 40L, name) == nullptr;
		sprites[name] = there;
		return there;
	} catch (...) {
		return false;
	}
}

void Sprite(int x0, int y0, int x1, int y1, const char *name, bool half) noexcept {
	static char n[16];
	struct { int32_t x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic;
	snprintf(n, sizeof n, "%s", name);
	ic.x0 = x0; ic.y0 = y0; ic.x1 = x1; ic.y1 = y1;
	/* a sprite, indirected, centred both ways, from the Wimp's pool;
	 * bit 11 plots it at half size */
	ic.flags = 0x2u | 0x100u | 0x8u | 0x10u | (half ? 0x800u : 0u) | (7u << 24);
	ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(n));
	ic.data[1] = 1u;
	ic.data[2] = static_cast<uint32_t>(strlen(n)) + 1;
	(void)_swix(Wimp_PlotIcon, _IN(1), &ic);
}

void Menu(const char *title, const char *const *items, int count, int x, int y, int32_t sub0) {
	/* the menu block: a 28 byte header and 24 bytes an item; a text of
	 * twelve characters or fewer is in the item itself, a longer one is
	 * indirected, in application space as every pointer the Wimp is
	 * given is */
	static int32_t menu[7 + 24 * 6];
	static char *longText = nullptr;
	constexpr int LONG = 64;
	if (longText == nullptr)
		longText = static_cast<char *>(appspace_malloc(24 * LONG));
	if (count > 24)
		count = 24;
	memset(menu, 0, sizeof menu);
	snprintf(reinterpret_cast<char *>(menu), 12, "%s", title);
	unsigned char *c = reinterpret_cast<unsigned char *>(menu) + 12;
	c[0] = 7; c[1] = 2; c[2] = 7; c[3] = 0;
	int width = TextWidth(title);
	menu[5] = 44;
	menu[6] = 0;
	for (int i = 0; i < count; i++) {
		int32_t *item = menu + 7 + 6 * i;
		const char *text = items[i];
		uint32_t flags = 0, icon = 0x07000021u;        /* text, filled, black on white */
		if (*text == '>') { flags |= 1; text++; }
		if (*text == '-') { icon |= 1u << 22; text++; }
		std::string t = text;
		if (!t.empty() && t.back() == '|') {           /* a line under it */
			flags |= 2;
			t.pop_back();
		}
		if (i == count - 1)
			flags |= 0x80;
		item[0] = static_cast<int32_t>(flags);
		item[1] = i == 0 ? sub0 : -1;
		if (t.size() > 12 && longText != nullptr) {
			char *at = longText + i * LONG;
			snprintf(at, LONG, "%s", t.c_str());
			item[2] = static_cast<int32_t>(icon | 0x100u);
			item[3] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(at));
			item[4] = -1;
			item[5] = LONG;
			width = std::max(width, TextWidth(at));
		} else {
			char buf[13] = {};
			snprintf(buf, sizeof buf, "%s", t.c_str());
			item[2] = static_cast<int32_t>(icon);
			memcpy(item + 3, buf, 12);
			width = std::max(width, TextWidth(buf));
		}
	}
	menu[4] = width + 32;
	(void)_swix(Wimp_CreateMenu, _INR(1, 3), menu, static_cast<long>(x - 64), static_cast<long>(y));
}

/* --- menu trees ------------------------------------------------------------------ */

namespace {

/* The blocks of the tree that is open: made again in the same places
 * each time, so the Wimp's pointers into them stay good while the tree
 * is opened again for an Adjust click. */
constexpr size_t ARENA = 96 * 1024;
char *arena = nullptr;
size_t arenaUsed = 0;
int openX = 0, openY = 0;

void *Take(size_t n) {
	n = (n + 7) & ~static_cast<size_t>(7);
	if (arena == nullptr || arenaUsed + n > ARENA)
		return nullptr;
	void *at = arena + arenaUsed;
	arenaUsed += n;
	memset(at, 0, n);
	return at;
}

std::map<std::string, int32_t *> blocks;        /* each submenu's block, by its path ("4.8") */

int32_t *BuildLevel(const std::string &title, const std::vector<MenuItem> &items, const std::string &path = std::string()) {
	const size_t count = std::max<size_t>(items.size(), 1);
	int32_t *menu = static_cast<int32_t *>(Take(28 + 24 * count));
	if (menu == nullptr)
		return nullptr;
	snprintf(reinterpret_cast<char *>(menu), 12, "%s", title.c_str());
	unsigned char *c = reinterpret_cast<unsigned char *>(menu) + 12;
	c[0] = 7; c[1] = 2; c[2] = 7; c[3] = 0;
	int width = TextWidth(title.c_str());
	menu[5] = 44;
	menu[6] = 0;
	for (size_t i = 0; i < count; i++) {
		int32_t *item = menu + 7 + 6 * i;
		static const MenuItem none;
		const MenuItem &m = i < items.size() ? items[i] : none;
		uint32_t flags = 0, icon = 0x07000021u;        /* text, filled, black on white */
		if (m.tick) flags |= 1;
		if (m.line) flags |= 2;
		if (m.box) flags |= 8;                         /* Message_MenuWarning first */
		if (i == count - 1) flags |= 0x80;
		/* an item that leads to a submenu is never shaded (SG p36) */
		/* but one that leads to a box that cannot be had is (SG p36) */
		if (m.shade && m.sub.empty()) icon |= 1u << 22;
		item[0] = static_cast<int32_t>(flags);
		item[1] = -1;
		if (m.box)
			item[1] = 1;                           /* anything but -1: the arrow is shown */
		if (m.text.size() > 11) {
			char *at = static_cast<char *>(Take(m.text.size() + 1));
			if (at == nullptr)
				return menu;
			strcpy(at, m.text.c_str());
			item[2] = static_cast<int32_t>(icon | 0x100u);
			item[3] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(at));
			item[4] = -1;
			item[5] = static_cast<int32_t>(m.text.size() + 1);
		} else {
			char buf[13] = {};
			snprintf(buf, sizeof buf, "%s", m.text.c_str());
			item[2] = static_cast<int32_t>(icon);
			memcpy(item + 3, buf, 12);
		}
		width = std::max(width, TextWidth(m.text.c_str()));
	}
	menu[4] = width + 32;
	for (size_t i = 0; i < items.size(); i++)
		if (!items[i].sub.empty()) {
			const std::string here = path.empty() ? std::to_string(i) : path + "." + std::to_string(i);
			int32_t *sub = BuildLevel(items[i].subTitle.empty() ? items[i].text : items[i].subTitle, items[i].sub, here);
			blocks[here] = sub;
			if (sub != nullptr)
				menu[7 + 6 * i + 1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(sub));
		}
	return menu;
}

int32_t *BuildTree(const MenuTree &tree) {
	if (arena == nullptr)
		arena = static_cast<char *>(appspace_malloc(ARENA));
	arenaUsed = 0;
	blocks.clear();
	return BuildLevel(tree.title, tree.items);
}

}

int MenuItemHeight() noexcept {
	/* an item is 44 high, 52 in the Modern look (Wimp_ReadSysInfo 64
	 * bit 0) */
	long look = 0;
	if (_swix(Wimp_ReadSysInfo, _IN(0) | _OUT(0), 64L, &look) != nullptr)
		look = 0;
	return (look & 1) ? 52 : 44;
}

void MenuOpen(const MenuTree &tree, int x, int y) {
	const int32_t *menu = BuildTree(tree);
	if (menu == nullptr)
		return;
	if (y < 0) {
		/* an icon bar menu: its base 96 above the bottom of the screen
		 * (SG p96; RISC_OSLib c.event), a dotted line being 24 */
		int lines = 0;
		for (const MenuItem &m : tree.items)
			lines += m.line ? 1 : 0;
		y = 96 + static_cast<int>(tree.items.size()) * MenuItemHeight() + lines * 24;
	}
	openX = x - 64;
	openY = y;
	(void)_swix(Wimp_CreateMenu, _INR(1, 3), menu, static_cast<long>(openX), static_cast<long>(openY));
}

void MenuAgain(const MenuTree &tree) {
	const int32_t *menu = BuildTree(tree);
	if (menu != nullptr)
		(void)_swix(Wimp_CreateMenu, _INR(1, 3), menu, static_cast<long>(openX), static_cast<long>(openY));
}

void MenuSub(const std::string &path, int x, int y) {
	const auto it = blocks.find(path);
	if (it != blocks.end() && it->second != nullptr)
		(void)_swix(Wimp_CreateSubMenu, _INR(1, 3), it->second, static_cast<long>(x), static_cast<long>(y));
}

void MenuPlace(int *x, int *y) noexcept {
	*x = openX;
	*y = openY;
}

const MenuItem *MenuFind(const MenuTree &tree, const int32_t *path) {
	const std::vector<MenuItem> *level = &tree.items;
	const MenuItem *found = nullptr;
	for (int i = 0; i < 8 && path[i] >= 0; i++) {
		if (level == nullptr || static_cast<size_t>(path[i]) >= level->size())
			return nullptr;
		found = &(*level)[static_cast<size_t>(path[i])];
		level = found->sub.empty() ? nullptr : &found->sub;
	}
	return found;
}

bool AdjustHeld() noexcept {
	int32_t ptr[5] = {};
	if (_swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr)
		return false;
	return (ptr[2] & 1) != 0;
}

void MenuClose() noexcept {
	(void)_swix(Wimp_CreateMenu, _IN(1), -1L);
}

void Dot(int cx, int cy, int r, uint32_t rgb) noexcept {
	Colour(rgb);
	(void)_swix(OS_Plot, _INR(0, 2), 4L, static_cast<long>(cx), static_cast<long>(cy));
	(void)_swix(OS_Plot, _INR(0, 2), 157L, static_cast<long>(cx + r), static_cast<long>(cy));
}

void Triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t rgb) noexcept {
	Colour(rgb);
	(void)_swix(OS_Plot, _INR(0, 2), 4L, static_cast<long>(x0), static_cast<long>(y0));
	(void)_swix(OS_Plot, _INR(0, 2), 4L, static_cast<long>(x1), static_cast<long>(y1));
	(void)_swix(OS_Plot, _INR(0, 2), 85L, static_cast<long>(x2), static_cast<long>(y2));
}

}
