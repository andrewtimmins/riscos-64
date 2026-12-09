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

/* toolbar.cxx: a row of buttons with pictures, as the frame's toolbar and
 * the Design tab's are (Doc.Plans.DevTools 11).
 *
 * A button is a sprite from <Studio$Dir>.Tools (mkapp draws them: one set
 * of dark ink for the light themes, "tb_<name>", and one of light ink for
 * the dark ones, "td_<name>"), 44 OS units square in a 60 by 60 place; a
 * button that is on (the sidebar showing, the grid) has the theme's
 * selection behind it, one that cannot be used now is not drawn in ink
 * but as a ghost (the sprite plotted shaded by the Wimp).
 *
 * What a button is for is said twice: to interactive help
 * (Message_HelpRequest, answered by whoever owns the bar through Help),
 * and in a tip, a small window of our own under the pointer once it has
 * rested on the button for half a second. */

#include "studio.h"
#include "wimp.h"
#include "../parts/studio_parts.h"

namespace toolbar {

namespace {

int32_t tipWin = 0;
std::string tipText, restText;
int restX = 0, restY = 0;
long restSince = 0;
bool tipOpen = false;

long Now() {
	long t = 0;
	(void)_swix(OS_ReadMonotonicTime, _OUT(0), &t);
	return t;
}

uint32_t Col(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

bool Dark() {
	const uint32_t bg = Col("background", 0xFFFFFF);
	return ((bg >> 16) & 0xFF) + ((bg >> 8) & 0xFF) + (bg & 0xFF) < 384;
}

/* a to b by t (0 to 1), each of red, green and blue. */
uint32_t Mix(uint32_t a, uint32_t b, double t) {
	uint32_t out = 0;
	for (int shift = 0; shift < 24; shift += 8) {
		const double x = ((a >> shift) & 255) * (1 - t) + ((b >> shift) & 255) * t;
		out |= static_cast<uint32_t>(x + 0.5) << shift;
	}
	return out;
}

void PlotSprite(int x0, int y0, int x1, int y1, const char *name, bool shaded) {
	static char n[16];
	struct { int32_t x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic;
	snprintf(n, sizeof n, "%s", name);
	ic.x0 = x0; ic.y0 = y0; ic.x1 = x1; ic.y1 = y1;
	ic.flags = 0x2u | 0x100u | 0x8u | 0x10u | (shaded ? 1u << 22 : 0u) | (7u << 24);
	ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(n));
	ic.data[1] = 1u;
	ic.data[2] = static_cast<uint32_t>(strlen(n)) + 1;
	(void)_swix(Wimp_PlotIcon, _IN(1), &ic);
}

}

int Width(const Button *b, int n) {
	int x = PAD;
	for (int i = 0; i < n; i++)
		x += (b[i].gap ? GAP : 0) + BTN;
	return x + PAD;
}

bool Place(const Button *b, int n, int index, int *x0, int *x1) {
	int x = PAD;
	for (int i = 0; i < n; i++) {
		if (b[i].gap)
			x += GAP;
		if (i == index) {
			*x0 = x;
			*x1 = x + BTN;
			return true;
		}
		x += BTN;
	}
	return false;
}

int Hit(const Button *b, int n, int x, int y) {
	if (y < (H - BTN) / 2 || y >= (H + BTN) / 2)
		return -1;
	for (int i = 0; i < n; i++) {
		int x0 = 0, x1 = 0;
		if (Place(b, n, i, &x0, &x1) && x >= x0 && x < x1)
			return i;
	}
	return -1;
}

void Draw(const Button *b, int n, int ox, int oy, int width, const std::function<int(int)> &state, int wx, int wy) {
	const uint32_t back = Col("toolbar", Col("panel", 0xF6F8FA)), line = Col("border", 0xC8CDD3),
		       on = Col("sidebarselection", 0xD0E4FF);
	const bool dark = Dark();
	/* on a dark bar the slab's lit and shaded edges are a little of
	 * white and of black, or they shout; its face is a touch lighter
	 * than the bar */
	const uint32_t light = Mix(back, 0xFFFFFF, dark ? 0.16 : 1.0), shadow = Mix(back, 0x000000, dark ? 0.60 : 0.30);
	const uint32_t face = dark ? Mix(back, 0xFFFFFF, 0.05) : back;
	wimp::Fill(ox, oy - H, ox + width, oy, back);
	wimp::Fill(ox, oy - H, ox + width, oy - H + 2, line);
	for (int i = 0; i < n; i++) {
		int x0 = 0, x1 = 0;
		(void)Place(b, n, i, &x0, &x1);
		const int st = state ? state(i) : 0;
		const int top = oy - (H - BTN) / 2, bottom = top - BTN;
		if (b[i].gap)
			wimp::Fill(ox + x0 - GAP / 2 - 1, bottom + 10, ox + x0 - GAP / 2 + 1, top - 10, line);
		/* A button looks like one (SG: tools are 3D, "raised" until they
		 * are on, then "pressed in"): a slab two units proud of the bar,
		 * lit from the top left; one that is on is sunk, and tinted.
		 * One that cannot be used now is flat, with its picture faded. */
		if (st != OFF) {
			const uint32_t lit = st == ON ? shadow : light, shade = st == ON ? light : shadow;
			const int bx0 = ox + x0 + 2, bx1 = ox + x1 - 2, by0 = bottom + 2, by1 = top - 2;
			if (st == ON)
				wimp::Fill(bx0, by0, bx1, by1, on);
			else if (face != back)
				wimp::Fill(bx0, by0, bx1, by1, face);
			wimp::Fill(bx0, by1 - 2, bx1, by1, lit);            /* top */
			wimp::Fill(bx0, by0, bx0 + 2, by1, lit);            /* left */
			wimp::Fill(bx0 + 2, by0, bx1, by0 + 2, shade);      /* bottom */
			wimp::Fill(bx1 - 2, by0, bx1, by1 - 2, shade);      /* right */
		}
		char name[16];
		snprintf(name, sizeof name, "%s_%s", dark ? "td" : "tb", b[i].sprite);
		/* Wimp_PlotIcon's place is in the work area */
		const int wb = wy - (H - BTN) / 2 - BTN;
		PlotSprite(wx + x0 + (BTN - 44) / 2, wb + (BTN - 44) / 2, wx + x0 + (BTN + 44) / 2, wb + (BTN + 44) / 2, name, st == OFF);
	}
}

/* --- the tip --------------------------------------------------------------------- */

void TipClose() {
	if (tipOpen)
		wimp::Close(tipWin);
	tipOpen = false;
	restText.clear();
}

/* The pointer is over a button whose help is this (or over none: ""),
 * at a place on the screen; called on each null event while it is in a
 * window with a toolbar. */
void Rest(const std::string &help, int x, int y) {
	const long now = Now();
	if (help != restText) {
		if (tipOpen)
			wimp::Close(tipWin);
		tipOpen = false;
		restText = help;
		restSince = now;
		restX = x;
		restY = y;
		return;
	}
	if (help.empty() || tipOpen || now - restSince < 50)
		return;
	if (tipWin == 0)
		tipWin = wimp::Create(wimp::WF_NEW, 0, 2048, 64, 255);
	if (tipWin == 0)
		return;
	/* the first sentence is the tip; the rest is for interactive help */
	tipText = help;
	const size_t stop = tipText.find(". ");
	if (stop != std::string::npos)
		tipText.resize(stop);
	const int w = wimp::TextWidth(tipText.c_str()) + 32, h = 48;
	const int x0 = std::max(8, x - 16), y1 = y - 40;
	int32_t open[8] = { tipWin, x0, y1 - h, x0 + w, y1, 0, 0, -1 };
	(void)_swix(Wimp_OpenWindow, _IN(1), open);
	wimp::ForceRedraw(tipWin, 0, -64, 2048, 0);
	tipOpen = true;
}

bool Resting() { return !restText.empty() && !tipOpen; }
bool TipShowing() { return tipOpen; }
std::string TipText() { return tipOpen ? tipText : std::string(); }

bool Event(int reason, int32_t *b) {
	if (tipWin == 0 || b[0] != tipWin)
		return false;
	if (reason == 1) {
		long more = 0;
		if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
			return true;
		const bool dark = Dark();
		/* on a light page a dark slip; on a dark one a slip a shade
		 * lighter than the page with a hairline round it (a white one
		 * glares) */
		const uint32_t bg = dark ? Col("input", 0x2A2A2A) : 0x2B3036, fg = dark ? Col("text", 0xD4D4D4) : 0xFFFFFF;
		const uint32_t edge = dark ? Col("scrollbar", 0x4F4F4F) : bg;
		while (more != 0) {
			const int ox = b[1] - b[5], oy = b[4] - b[6];
			wimp::Fill(b[7], b[8], b[9], b[10], edge);
			wimp::Fill(b[1] + 2, b[2] + 2, b[3] - 2, b[4] - 2, bg);
			wimp::Text(ox + 16, oy - 24, tipText.c_str(), fg, bg);
			if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
				break;
		}
		return true;
	}
	if (reason == 2) {
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	}
	return reason == 3;
}

/* Answer Message_HelpRequest (&502: the block as it came) with a text. */
void Help(int32_t *b, const std::string &text) {
	if (text.empty())
		return;
	const size_t n = std::min<size_t>(text.size(), 230);
	memcpy(b + 5, text.data(), n);
	reinterpret_cast<char *>(b + 5)[n] = 0;
	b[0] = static_cast<int32_t>((20 + n + 1 + 3) & ~3u);
	b[3] = b[2];
	b[4] = 0x503;
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(b[1]));
}

}
