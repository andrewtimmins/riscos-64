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

/* wimp.h: the Wimp and the VDU as !Studio's own windows use them: SWI
 * wrappers, colours as &RRGGBB, text in the desktop font (Wimp_TextOp),
 * rectangles (ColourTrans_SetGCOL and OS_Plot), sprites from the Wimp's
 * pool (Wimp_PlotIcon). */

#ifndef STUDIO_WIMP_H
#define STUDIO_WIMP_H

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

extern "C" {
#include "kernel.h"
#include "swis.h"
}

#ifndef OS_Plot
#define OS_Plot 0x45
#endif
#ifndef OS_Byte
#define OS_Byte 0x06
#endif

namespace wimp {

constexpr uint32_t TASK = 0x4B534154u;

/* Window flags (Wimp_CreateWindow, +28). */
constexpr uint32_t WF_MOVEABLE = 1u << 1, WF_SCROLL_REQ = 1u << 8, WF_OFFSCREEN = 1u << 6,
		   WF_BACK = 1u << 24, WF_CLOSE = 1u << 25, WF_TITLE = 1u << 26, WF_TOGGLE = 1u << 27,
		   WF_VSCROLL = 1u << 28, WF_SIZE = 1u << 29, WF_HSCROLL = 1u << 30, WF_NEW = 1u << 31;

/* &RRGGBB as the palette entry &BBGGRR00 the SWIs take. */
inline long Palette(uint32_t rgb) noexcept {
	return static_cast<long>(((rgb & 0xFFu) << 24) | ((rgb & 0xFF00u) << 8) | ((rgb & 0xFF0000u) >> 8));
}

inline void Colour(uint32_t rgb) noexcept {
	(void)_swix(ColourTrans_SetGCOL, _IN(0) | _INR(3, 4), Palette(rgb), 0L, 0L);
}

/* A filled rectangle, OS units, x1 and y1 exclusive. */
inline void Fill(int x0, int y0, int x1, int y1, uint32_t rgb) noexcept {
	if (x1 <= x0 || y1 <= y0)
		return;
	Colour(rgb);
	(void)_swix(OS_Plot, _INR(0, 2), 4L, static_cast<long>(x0), static_cast<long>(y0));
	(void)_swix(OS_Plot, _INR(0, 2), 101L, static_cast<long>(x1 - 1), static_cast<long>(y1 - 1));
}

inline int TextWidth(const char *s) noexcept {
	long w = 0;
	if (_swix(Wimp_TextOp, _INR(0, 2) | _OUT(0), 1L, s, 0L, &w) != nullptr)
		return static_cast<int>(strlen(s)) * 16;
	return static_cast<int>(w);
}

/* Text in the desktop font, its left end at x and the middle of its line
 * at y (&10000000: s.NewSWIs, textop_painttext). */
inline void Text(int x, int y, const char *s, uint32_t fg, uint32_t bg) noexcept {
	(void)_swix(Wimp_TextOp, _INR(0, 2), 0L, Palette(fg), Palette(bg));
	(void)_swix(Wimp_TextOp, _INR(0, 1) | _INR(4, 5), 0x10000002L, s, static_cast<long>(x), static_cast<long>(y));
}

/* The text cut short with an ellipsis to fit a width (Wimp_TextOp 4). */
inline std::string Fit(const std::string &s, int width) {
	char out[256];
	if (TextWidth(s.c_str()) <= width)
		return s;
	if (_swix(Wimp_TextOp, _INR(0, 4), 4L, s.c_str(), out, static_cast<long>(sizeof out), static_cast<long>(width)) != nullptr)
		return s;
	return out;
}

/* A sprite from the Wimp's pool, centred in a box, between
 * Wimp_RedrawWindow and the last Wimp_GetRectangle (work area
 * coordinates). */
void Sprite(int x0, int y0, int x1, int y1, const char *name, bool half) noexcept;
bool SpriteExists(const char *name) noexcept;

/* A window made here: no icons; its title, if it has a title bar, set
 * with SetTitle.  0 if the Wimp refuses. */
/* box: a dialogue box, which is and stays the size of its work area. */
int32_t Create(uint32_t flags, int buttonType, int extentW, int extentH, int workBg, bool box = false);
void SetTitle(int32_t window, const std::string &title);
void SetExtent(int32_t window, int w, int h);

struct State {
	int32_t handle, x0, y0, x1, y1, sx, sy, behind;
	uint32_t flags;
};
bool GetState(int32_t window, State &s) noexcept;
bool IsOpen(int32_t window) noexcept;
void Close(int32_t window) noexcept;
/* Open as a child of parent at screen coordinates, on top of its
 * siblings, following the parent's work area. */
void OpenChild(int32_t window, int32_t parent, int x0, int y0, int x1, int y1, int sx, int sy) noexcept;
void ForceRedraw(int32_t window, int x0, int y0, int x1, int y1) noexcept;
void SetCaret(int32_t window) noexcept;
bool Held(int internalKey) noexcept;               /* 0 Shift, 1 Ctrl, 2 Alt */
void Report(const char *text) noexcept;

/* A menu of up to 24 plain items at the pointer (a text of any length up
 * to 63); '>' before an item's
 * text ticks it, '-' shades it, '|' at its end puts a line under it. */
/* sub0, if not -1, is a window that is the first item's submenu. */
void Menu(const char *title, const char *const *items, int count, int x, int y, int32_t sub0 = -1);
void MenuClose() noexcept;

/* A menu tree, as a RISC OS program's window or icon bar icon has one
 * (Doc.Plans.DevTools 12.3).  An item's text ends with its key as RISC OS
 * menus write it ("Save  F3", "Close tab  ^F2"). */
struct MenuItem {
	std::string text;
	std::string command;           /* what choosing it does; "" nothing */
	bool tick = false, shade = false, line = false;
	std::vector<MenuItem> sub;     /* its submenu, */
	std::string subTitle;          /* titled this (the item's text if "") */
	/* or a dialogue box as its submenu: the Wimp sends Message_MenuWarning
	 * when the pointer goes over the arrow, and the box is filled in and
	 * opened then (Wimp_CreateSubMenu), as RISC_OSLib's c.dbox does */
	bool box = false;
};
struct MenuTree {
	std::string title;
	std::vector<MenuItem> items;
};
/* Open it: x, y the pointer's (the menu goes 64 to the left, PRM 3-157)
 * or, for an icon bar menu, the pointer's x and y -1 (its base is put 96
 * above the bottom of the screen). */
void MenuOpen(const MenuTree &tree, int x, int y);
/* The same menu again where it was, after an Adjust click chose from it. */
void MenuAgain(const MenuTree &tree);
/* The item a Menu_Selection's or a MenuWarning's list of numbers names. */
const MenuItem *MenuFind(const MenuTree &tree, const int32_t *path);
/* The same from the tree's top: {2, 0, -1}. */
int MenuItemHeight() noexcept;
/* Open a submenu of the tree that is up as the Wimp does when the
 * pointer goes to its item's arrow (the script's: path is "4" or
 * "3.10"). */
void MenuSub(const std::string &path, int x, int y);
/* Where the tree was last opened: its top left. */
void MenuPlace(int *x, int *y) noexcept;
/* Whether Adjust is down (the click that chose from a menu). */
bool AdjustHeld() noexcept;
/* A filled circle, OS units. */
void Dot(int cx, int cy, int r, uint32_t rgb) noexcept;
/* A filled triangle, OS units. */
void Triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint32_t rgb) noexcept;

}

#endif
