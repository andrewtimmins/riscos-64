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

}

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
	return static_cast<int32_t>(h);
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
}

void OpenChild(int32_t window, int32_t parent, int x0, int y0, int x1, int y1, int sx, int sy) noexcept {
	int32_t b[8] = { window, x0, y0, std::max(x1, x0 + 4), std::max(y1, y0 + 4), sx, sy, -1 };
	(void)_swix(Wimp_OpenWindow, _INR(1, 4), b, static_cast<long>(TASK), static_cast<long>(parent), 0L);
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
