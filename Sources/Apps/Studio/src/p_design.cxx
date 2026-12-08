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

/* p_design.cxx: the Design tab (Doc.Plans.DevTools 4, 9.1 Q8 and Q9, and
 * 11, "Designer, as !WinEd works"): a Templates file (&FEC) opens in
 * parts/designer instead of as text.
 *
 * What a person does in !WinEd they do here, in one tab:
 *
 *   the browser   down the left, every window in the file (WinEd's
 *                 browser window), and under it the icons of the one
 *                 being edited.  Click a window to edit it, double-click
 *                 for its dialogue box; Menu makes, renames, copies and
 *                 deletes windows.
 *   the window    in the middle, the window itself, made by the Wimp
 *                 (parts/designer): click an icon to select it, drag to
 *                 move it or a handle to size it, double-click for the
 *                 icon's dialogue box, Menu for the rest.
 *   the picker    down the right (WinEd's icon picker): one of each kind
 *                 of icon, drawn by the Wimp as it will be; drag one onto
 *                 the window, or double-click it.
 *   dialogue boxes  Icon and Window (our Templates' IconEdit and WinEdit,
 *                 pages on Configure's grid) for everything about one,
 *                 and the monitor, which says what is under the pointer.
 *
 * Ours on top of that: an icon's name (the N command: h.model), which the
 * Icon box sets and the export writes as a C header or a BASIC library;
 * the grid; align, distribute and same size; undo.
 *
 * The tab's pane has the toolbar; the browser, the canvas and the picker
 * are windows nested in it, each scrolling for itself.
 */

#include "studio.h"
#include "wimp.h"
#include "mono.h"
#include "../parts/tabkind.h"

extern "C" {
#include "appspace.h"
#include "designer.h"
#include "export.h"
}

namespace {

constexpr int TOOL_H = toolbar::H, LIST_W = 470, PAL_W = 430, HEAD = 52, WROW = 72, IROW = 40, TILE_W = 186, TILE_H = 112,
	      MARGIN_X = 56, MARGIN_Y = 156, EDGE = 2;

/* The dialogue boxes' icons: mkapp makes them in this order. */
enum { IE_NAME = 4, IE_TEXT = 6, IE_VALID = 8, IE_SPACE = 10, IE_SPACE_UP, IE_SPACE_DOWN, IE_CLICK = 15, IE_CLICK_MENU,
       IE_ESG = 18, IE_ESG_UP, IE_ESG_DOWN, IE_OPTIONS = 21, IE_FG = 32, IE_FG_MENU, IE_BG = 35, IE_BG_MENU, IE_CANCEL, IE_SET };
enum { WE_NAME = 4, WE_TITLE = 6, WE_OPTIONS = 7, WE_W = 18, WE_H = 23, WE_VW = 28, WE_VH = 33, WE_CLICK = 38, WE_CLICK_MENU,
       WE_BG = 41, WE_BG_MENU, WE_CANCEL, WE_SET };
enum { NM_NAME = 1, NM_CANCEL, NM_OK };
enum { MO_POINTER = 1, MO_ICON = 3, MO_BOX = 5, MO_SIZE = 7 };

const uint32_t ieFlags[10] = { TF_IF_TEXT, TF_IF_SPRITE, TF_IF_BORDER, TF_IF_FILLED, TF_IF_HCENTRED, TF_IF_VCENTRED,
			       TF_IF_RJUSTIFY, TF_IF_SHADED, TF_IF_NEEDS_HELP, TF_IF_SELECTED };
const uint32_t weFlags[10] = { TF_WF_TITLE_ICON, TF_WF_CLOSE_ICON, TF_WF_BACK_ICON, TF_WF_TOGGLE_ICON, TF_WF_VSCROLL_ICON,
			       TF_WF_HSCROLL_ICON, TF_WF_ADJUST_ICON, TF_WF_MOVEABLE, TF_WF_AUTOREDRAW, TF_WF_PANE };
const char *const buttonNames[16] = { "Never", "Always", "Auto-repeat", "Click", "Release", "Double click", "Click, drag",
				      "Release, drag", "Double, drag", "Menu", "Double, click, drag", "Radio", "12", "13",
				      "Writable, drag", "Writable" };
const char *const colourNames[16] = { "0 White", "1 Grey", "2 Grey", "3 Grey", "4 Grey", "5 Grey", "6 Grey", "7 Black",
				      "8 Dark blue", "9 Yellow", "10 Green", "11 Red", "12 Cream", "13 Dark green", "14 Orange",
				      "15 Light blue" };

const toolbar::Button tools[] = {
	{ "newwin", "window.new", "New window. A new, empty window in this file", false },
	{ "dup", "window.copy", "Copy window. A copy of the window being edited, under another name", false },
	{ "addicon", "icon.add", "Add an icon. Choose its kind from the menu; or drag one from the picker on the right", true },
	{ "props", "icon.edit", "Edit. The dialogue box for the selected icon, or for the window if none is", false },
	{ "delete", "icon.delete", "Delete the selected icons", false },
	{ "alignl", "align.left", "Align the left edges of the selected icons", true },
	{ "alignr", "align.right", "Align the right edges of the selected icons", false },
	{ "alignt", "align.top", "Align the tops of the selected icons", false },
	{ "alignb", "align.bottom", "Align the bottoms of the selected icons", false },
	{ "disth", "dist.across", "Space the selected icons evenly across", false },
	{ "distv", "dist.down", "Space the selected icons evenly down", false },
	{ "samesize", "size.same", "Same size. Every selected icon as big as the first", false },
	{ "grid", "grid", "Grid. Shows or hides the grid that icons snap to", true },
	{ "test", "test", "Test. The window as a program will have it: click it, type in it. Click again to design", false },
	{ "monitor", "monitor", "Monitor. A small window that says which icon the pointer is over, and where", false },
	{ "export", "export", "Export the icon names: a C header or a BASIC library", true },
};
constexpr int NTOOLS = static_cast<int>(sizeof tools / sizeof tools[0]);

struct Tab {
	designer_t *d = nullptr;
	dm_t *m = nullptr;
	int32_t pane = 0, list = 0, canvas = 0, pal = 0;
	std::string path;
	int w = 0, h = 0, added = 0;
	bool visible = false, grid = true;
	std::vector<int> states;
};
std::vector<Tab *> tabs;
extern const studio_tabkind designKind;

/* The dialogue boxes are the program's, one of each, lent to whichever
 * tab asked last. */
int32_t iconWin = 0, winWin = 0, nameWin = 0, monWin = 0;
bool loaded = false;
Tab *dlgTab = nullptr;
int dlgIcon = -1;
enum { NAME_NEW, NAME_RENAME, NAME_COPY } nameMode = NAME_NEW;
int menuIcon = -1;
char *protoText = nullptr;                      /* DM_KIND_COUNT * 2 texts of 32, for the picker's icons */
Tab *palDrag = nullptr;
int palDragKind = -1;

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

int Selected(const Tab &t) { return dm_selection_count(t.m) > 0 ? dm_selection_first(t.m) : -1; }

std::string EntryName(const Tab &t, int entry) {
	char name[TF_NAME + 1] = "";
	const tf_file_t *f = dm_file(t.m);
	if (entry >= 0 && static_cast<uint32_t>(entry) < f->nentries)
		tf_entry_name(&f->entries[entry], name);
	return name;
}

std::string IconText(const tf_icon_t &i) {
	char text[256] = "";
	tf_icon_text(&i, text, sizeof text);
	return text;
}

std::string IconName(const Tab &t, int icon) {
	char name[DM_NAME_MAX + 1] = "";
	(void)dm_icon_name(t.m, static_cast<uint32_t>(icon), name);
	return name;
}

void Said(dm_error_t e) {
	if (e != DM_OK)
		studio_status((std::string("Design: ") + dm_error_text(e)).c_str());
}

bool Offer(const char *question) {
	_kernel_oserror e = { 0, "" };
	long click = 0;
	snprintf(e.errmess, sizeof e.errmess, "%s", question);
	(void)_swix(Wimp_ReportError, _INR(0, 2) | _OUT(1), &e, 0x13L, "Studio", &click);
	return click == 1;
}

/* --- icons of the dialogue boxes ------------------------------------------------- */

int32_t LoadTemplate(const char *name) {
	const std::string file = studioDir + ".Templates";
	long windowBytes = 0, indirectBytes = 0, position = 0, handle = 0;
	char wanted[12];
	snprintf(wanted, sizeof wanted, "%s", name);
	if (_swix(Wimp_OpenTemplate, _IN(1), file.c_str()) != nullptr)
		return 0;
	if (_swix(Wimp_LoadTemplate, _INR(1, 6) | _OUT(1) | _OUT(2) | _OUT(6), 0L, 0L, 0L, -1L, wanted, 0L, &windowBytes,
		  &indirectBytes, &position) == nullptr && windowBytes > 0 && position != 0) {
		char *window = static_cast<char *>(appspace_malloc(static_cast<size_t>(windowBytes)));
		char *work = static_cast<char *>(appspace_malloc(static_cast<size_t>(indirectBytes) + 4));
		if (window != nullptr && work != nullptr) {
			snprintf(wanted, sizeof wanted, "%s", name);
			if (_swix(Wimp_LoadTemplate, _INR(1, 6), window, work, work + indirectBytes, -1L, wanted, 0L) == nullptr)
				(void)_swix(Wimp_CreateWindow, _IN(1) | _OUT(0), window, &handle);
		}
	}
	(void)_swix(Wimp_CloseTemplate, 0);
	return static_cast<int32_t>(handle);
}

void LoadDialogues() {
	if (loaded)
		return;
	loaded = true;
	iconWin = LoadTemplate("IconEdit");
	winWin = LoadTemplate("WinEdit");
	nameWin = LoadTemplate("Name");
	monWin = LoadTemplate("Monitor");
}

char *Buffer(int32_t win, int icon, int *size) {
	int32_t b[10] = { win, icon };
	if (win == 0 || _swix(Wimp_GetIconState, _IN(1), b) != nullptr || (b[6] & 0x100) == 0)
		return nullptr;
	*size = b[9];
	return reinterpret_cast<char *>(static_cast<uintptr_t>(static_cast<uint32_t>(b[7])));
}

std::string Get(int32_t win, int icon) {
	int size = 0;
	const char *at = Buffer(win, icon, &size);
	std::string out;
	for (int i = 0; at != nullptr && i < size && static_cast<unsigned char>(at[i]) >= 32; i++)
		out += at[i];
	return out;
}

void Set(int32_t win, int icon, const std::string &text) {
	int size = 0;
	char *at = Buffer(win, icon, &size);
	if (at == nullptr || size < 1)
		return;
	snprintf(at, static_cast<size_t>(size), "%s", text.c_str());
	const int32_t state[4] = { win, icon, 0, 0 };
	(void)_swix(Wimp_SetIconState, _IN(1), state);
	/* the caret, if it is in this field, to the end of what is there now */
	int32_t caret[6] = {};
	if (_swix(Wimp_GetCaretPosition, _IN(1), caret) == nullptr && caret[0] == win && caret[1] == icon)
		(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(win), static_cast<long>(icon), 0L, 0L, -1L,
			    static_cast<long>(strlen(at)));
}

bool On(int32_t win, int icon) {
	int32_t b[10] = { win, icon };
	return win != 0 && _swix(Wimp_GetIconState, _IN(1), b) == nullptr && (b[6] & (1 << 21)) != 0;
}

void SetOn(int32_t win, int icon, bool on) {
	const int32_t state[4] = { win, icon, on ? 1 << 21 : 0, 1 << 21 };
	if (win != 0)
		(void)_swix(Wimp_SetIconState, _IN(1), state);
}

void SetNumber(int32_t win, int icon, long n) { Set(win, icon, std::to_string(n)); }
long Number(int32_t win, int icon) { return atol(Get(win, icon).c_str()); }

void OpenDialogue(int32_t win, int caretIcon) {
	if (win == 0)
		return;
	int32_t b[23] = { win };
	if (_swix(Wimp_GetWindowInfo, _IN(1), reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(b) | 1)) != nullptr)
		return;
	if ((b[8] & (1 << 16)) == 0) {
		/* over the middle of !Studio's window the first time; where it was left after that */
		wimp::State f {};
		const int w = b[3] - b[1], h = b[4] - b[2];
		if (wimp::GetState(studio_frame_window(), f)) {
			b[1] = (f.x0 + f.x1 - w) / 2;
			b[4] = std::min((f.y0 + f.y1 + h) / 2, f.y1 - 40);
			b[3] = b[1] + w;
			b[2] = b[4] - h;
		}
	}
	b[7] = -1;
	(void)_swix(Wimp_OpenWindow, _IN(1), b);
	if (caretIcon >= 0)
		(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(win), static_cast<long>(caretIcon), 0L, 0L, -1L,
			    static_cast<long>(Get(win, caretIcon).size()));
}

/* --- the tab's windows, drawn again ---------------------------------------------- */

void RedrawAll(Tab &t) {
	if (t.pane != 0)
		wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
	if (t.list != 0)
		wimp::ForceRedraw(t.list, 0, -100000, 4096, 0);
	if (t.pal != 0)
		wimp::ForceRedraw(t.pal, 0, -100000, 4096, 0);
	if (t.canvas != 0)
		wimp::ForceRedraw(t.canvas, 0, -100000, 100000, 0);
}

int ListHeight(const Tab &t) {
	const tf_window_t *w = dm_window(t.m);
	return HEAD + static_cast<int>(dm_file(t.m)->nentries) * WROW + HEAD + static_cast<int>(w != nullptr ? w->nicons : 0) * IROW + 24;
}

int PalInfoTop();

void Extents(Tab &t) {
	const tf_window_t *w = dm_window(t.m);
	/* never less work area than the window is to be: the Wimp opens no
	 * window bigger than its work area */
	const int high = std::max(t.h - TOOL_H, 200);
	if (t.list != 0)
		wimp::SetExtent(t.list, LIST_W, std::max(ListHeight(t), high));
	if (t.pal != 0)
		wimp::SetExtent(t.pal, PAL_W, std::max(PalInfoTop() + 230, high));
	if (t.canvas != 0)
		wimp::SetExtent(t.canvas, std::max(w != nullptr ? 2 * MARGIN_X + (w->visible[2] - w->visible[0]) + 80 : 0, std::max(t.w, 400)),
				std::max(w != nullptr ? MARGIN_Y + (w->visible[3] - w->visible[1]) + 160 : 0, high));
}

void FillIconBox(Tab &t);
void FillWindowBox(Tab &t);
int PalInfoTop();

/* After the model changed: the surface made again, and everything that
 * shows the file. */
void Refreshed(Tab &t) {
	const _kernel_oserror *e = designer_refresh(t.d);
	if (e != nullptr)
		studio_status(e->errmess);
	Extents(t);
	RedrawAll(t);
	studio_tab_changed(&t);
	if (dlgTab == &t && wimp::IsOpen(iconWin)) {
		if (dlgIcon >= 0 && dm_window(t.m) != nullptr && static_cast<uint32_t>(dlgIcon) < dm_window(t.m)->nicons)
			FillIconBox(t);
		else
			wimp::Close(iconWin);
	}
	if (dlgTab == &t && wimp::IsOpen(winWin))
		FillWindowBox(t);
}

/* --- the Icon box ---------------------------------------------------------------- */

void FillIconBox(Tab &t) {
	const tf_window_t *w = dm_window(t.m);
	if (iconWin == 0 || w == nullptr || dlgIcon < 0 || static_cast<uint32_t>(dlgIcon) >= w->nicons)
		return;
	const tf_icon_t &i = w->icons[dlgIcon];
	const bool indirected = (i.flags & TF_IF_INDIRECTED) != 0, text = (i.flags & TF_IF_TEXT) != 0;
	Set(iconWin, IE_NAME, IconName(t, dlgIcon));
	Set(iconWin, IE_TEXT, IconText(i));
	Set(iconWin, IE_VALID, indirected && text && i.valid != nullptr ? i.valid : "");
	SetNumber(iconWin, IE_SPACE, indirected ? tf_icon_buffer(&i) : 12);
	Set(iconWin, IE_CLICK, buttonNames[(i.flags & TF_IF_BUTTON_MASK) >> TF_IF_BUTTON_SHIFT]);
	SetNumber(iconWin, IE_ESG, (i.flags & TF_IF_ESG_MASK) >> TF_IF_ESG_SHIFT);
	for (int k = 0; k < 10; k++)
		SetOn(iconWin, IE_OPTIONS + k, (i.flags & ieFlags[k]) != 0);
	const bool font = (i.flags & TF_IF_FANCYFONT) != 0;
	Set(iconWin, IE_FG, font ? "(in the font)" : colourNames[(i.flags >> TF_IF_FCOL_SHIFT) & 15]);
	Set(iconWin, IE_BG, font ? "(in the font)" : colourNames[(i.flags >> TF_IF_BCOL_SHIFT) & 15]);
	char title[80];
	snprintf(title, sizeof title, "Icon %d in %s: %s", dlgIcon, EntryName(t, dm_current(t.m)).c_str(), dm_icon_kind(&i));
	int size = 0;
	int32_t info[23] = { iconWin };
	if (_swix(Wimp_GetWindowInfo, _IN(1), reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(info) | 1)) == nullptr &&
	    (info[15] & 0x100) != 0) {
		/* the title's own buffer (the block's words 19 to 21), and the
		 * title bar drawn again: from the top of the visible area to the
		 * top of the outline, as wimp::SetTitle does */
		char *at = reinterpret_cast<char *>(static_cast<uintptr_t>(static_cast<uint32_t>(info[19])));
		size = info[21];
		int32_t o[5] = { iconWin, 0, 0, 0, 0 };
		if (at != nullptr && size > 1 && strcmp(at, title) != 0) {
			snprintf(at, static_cast<size_t>(size), "%s", title);
			if ((info[8] & (1 << 16)) != 0 && _swix(Wimp_GetWindowOutline, _IN(1), o) == nullptr)
				(void)_swix(Wimp_ForceRedraw, _INR(0, 4), -1L, static_cast<long>(o[1]), static_cast<long>(info[4]),
					    static_cast<long>(o[3]), static_cast<long>(o[4]));
		}
	}
}

int Index(const char *const *names, int n, const std::string &text) {
	for (int i = 0; i < n; i++)
		if (text == names[i])
			return i;
	return -1;
}

/* A sprite-only icon cannot be named as it is: ask, convert, then name. */
dm_error_t SetName(Tab &t, uint32_t icon, const char *name) {
	dm_error_t e = dm_icon_set_name(t.m, icon, name);
	if (e != DM_E_NOT_TEXT || !dm_icon_sprite_only(t.m, icon))
		return e;
	if (!Offer("An icon that is only a sprite cannot hold a name. Make it a text and sprite icon with no text? "
		   "It shows the same sprite, and can then be named."))
		return DM_OK;
	if ((e = dm_icon_sprite_to_text(t.m, icon)) != DM_OK)
		return e;
	return dm_icon_set_name(t.m, icon, name);
}

/* One property of the selected icon (or of the window, with none) set
 * from its text: 0 name, 1 text, 2 validation, 3 box, 4 button type, 5 ESG,
 * 6 colours; for the window 0 name, 1 title, 3 work area, 4 button type,
 * 5 minimum size. */
dm_error_t ApplyField(Tab &t, int sel, int k, const char *v) {
	int a[4] = {};
	if (dm_window(t.m) == nullptr)
		return DM_E_NO_WINDOW;
	if (sel >= 0) {
		const uint32_t icon = static_cast<uint32_t>(sel);
		switch (k) {
		case 0: return SetName(t, icon, v);
		case 1: return dm_icon_set_text(t.m, icon, v);
		case 2: return dm_icon_set_valid(t.m, icon, *v ? v : nullptr);
		case 3:
			if (sscanf(v, "%d %d %d %d", &a[0], &a[1], &a[2], &a[3]) == 4) {
				const int32_t box[4] = { a[0], a[1], a[2], a[3] };
				return dm_icon_set_box(t.m, icon, box);
			}
			return DM_E_RANGE;
		case 4: return dm_icon_set_button(t.m, icon, static_cast<unsigned>(atoi(v)));
		case 5: return dm_icon_set_esg(t.m, icon, static_cast<unsigned>(atoi(v)));
		case 6:
			return sscanf(v, "%d %d", &a[0], &a[1]) == 2 ? dm_icon_set_colours(t.m, icon, static_cast<unsigned>(a[0]),
											static_cast<unsigned>(a[1])) : DM_E_RANGE;
		default: return DM_OK;
		}
	}
	switch (k) {
	case 0: return dm_window_rename(t.m, v);
	case 1: return dm_window_set_title(t.m, v);
	case 3:
		if (sscanf(v, "%d %d %d %d", &a[0], &a[1], &a[2], &a[3]) == 4) {
			const int32_t box[4] = { a[0], a[1], a[2], a[3] };
			return dm_window_set_extent(t.m, box);
		}
		return DM_E_RANGE;
	case 4: return dm_window_set_work_button(t.m, static_cast<unsigned>(atoi(v)));
	case 5:
		return sscanf(v, "%d %d", &a[0], &a[1]) == 2 ? dm_window_set_min(t.m, static_cast<unsigned>(a[0]),
									      static_cast<unsigned>(a[1])) : DM_E_RANGE;
	default: return DM_OK;
	}
}

/* Set: what the box says that the icon does not, each a change that can
 * be undone.  The first thing refused is said and the rest still done. */
void ApplyIconBox(Tab &t) {
	const tf_window_t *w = dm_window(t.m);
	if (w == nullptr || dlgIcon < 0 || static_cast<uint32_t>(dlgIcon) >= w->nicons)
		return;
	const uint32_t icon = static_cast<uint32_t>(dlgIcon);
	dm_error_t first = DM_OK;
	auto did = [&](dm_error_t e) { if (first == DM_OK) first = e; };
	uint32_t flags = 0;
	for (int k = 0; k < 10; k++)
		if (On(iconWin, IE_OPTIONS + k))
			flags |= ieFlags[k];
	uint32_t mask = 0;
	for (uint32_t f : ieFlags)
		mask |= f;
	if ((dm_window(t.m)->icons[icon].flags & mask) != flags)
		did(dm_icon_set_flags(t.m, icon, mask, flags));
	const std::string text = Get(iconWin, IE_TEXT), valid = Get(iconWin, IE_VALID), name = Get(iconWin, IE_NAME);
	if (text != IconText(dm_window(t.m)->icons[icon])) {
		dm_error_t e = dm_icon_set_text(t.m, icon, text.c_str());
		if (e == DM_E_TOO_LONG && (e = dm_icon_indirect(t.m, icon, static_cast<int32_t>(text.size()) + 1)) == DM_OK)
			e = dm_icon_set_text(t.m, icon, text.c_str());
		did(e);
	}
	{
		const tf_icon_t &i = dm_window(t.m)->icons[icon];
		const bool ind = (i.flags & TF_IF_INDIRECTED) != 0 && (i.flags & TF_IF_TEXT) != 0;
		/* the name is an N command of the validation string: taken out of
		 * what is compared, and set after it */
		char *bare = tf_valid_set(valid.empty() ? nullptr : valid.c_str(), 'N', nullptr);
		char *had = tf_valid_set(ind && i.valid != nullptr ? i.valid : nullptr, 'N', nullptr);
		const std::string want = bare != nullptr ? bare : "", have = had != nullptr ? had : "";
		free(bare);
		free(had);
		if (want != have) {
			dm_error_t e = DM_OK;
			if (!ind && !want.empty())
				e = dm_icon_indirect(t.m, icon, std::max<int32_t>(static_cast<int32_t>(text.size()) + 1, 12));
			if (e == DM_OK)
				e = dm_icon_set_valid(t.m, icon, want.empty() ? nullptr : want.c_str());
			did(e);
		}
	}
	if (name != IconName(t, static_cast<int>(icon)))
		did(SetName(t, icon, name.c_str()));
	{
		const tf_icon_t &i = dm_window(t.m)->icons[icon];
		const long space = Number(iconWin, IE_SPACE);
		if ((i.flags & TF_IF_INDIRECTED) != 0 && (i.flags & TF_IF_TEXT) != 0 && space != tf_icon_buffer(&i) && space > 0)
			did(dm_icon_set_buffer(t.m, icon, static_cast<int32_t>(space)));
		else if ((i.flags & TF_IF_INDIRECTED) == 0 && (i.flags & TF_IF_TEXT) != 0 && space > 12)
			did(dm_icon_indirect(t.m, icon, static_cast<int32_t>(space)));
		const int button = Index(buttonNames, 16, Get(iconWin, IE_CLICK));
		if (button >= 0 && static_cast<unsigned>(button) != (i.flags & TF_IF_BUTTON_MASK) >> TF_IF_BUTTON_SHIFT)
			did(dm_icon_set_button(t.m, icon, static_cast<unsigned>(button)));
		const long esg = Number(iconWin, IE_ESG);
		if (static_cast<unsigned long>(esg) != (i.flags & TF_IF_ESG_MASK) >> TF_IF_ESG_SHIFT)
			did(dm_icon_set_esg(t.m, icon, static_cast<unsigned>(esg)));
		const int fg = Index(colourNames, 16, Get(iconWin, IE_FG)), bg = Index(colourNames, 16, Get(iconWin, IE_BG));
		const tf_icon_t &j = dm_window(t.m)->icons[icon];
		if (fg >= 0 && bg >= 0 && (j.flags & TF_IF_FANCYFONT) == 0 &&
		    (static_cast<unsigned>(fg) != ((j.flags >> TF_IF_FCOL_SHIFT) & 15) || static_cast<unsigned>(bg) != ((j.flags >> TF_IF_BCOL_SHIFT) & 15)))
			did(dm_icon_set_colours(t.m, icon, static_cast<unsigned>(fg), static_cast<unsigned>(bg)));
	}
	Said(first);
	Refreshed(t);
}

void EditIcon(Tab &t, int icon) {
	LoadDialogues();
	if (iconWin == 0) {
		studio_status("Design: the Icon box is not in Studio's Templates");
		return;
	}
	dlgTab = &t;
	dlgIcon = icon;
	FillIconBox(t);
	OpenDialogue(iconWin, IE_NAME);
}

/* --- the Window box -------------------------------------------------------------- */

void FillWindowBox(Tab &t) {
	const tf_window_t *w = dm_window(t.m);
	if (winWin == 0 || w == nullptr)
		return;
	Set(winWin, WE_NAME, EntryName(t, dm_current(t.m)));
	Set(winWin, WE_TITLE, IconText(w->title));
	for (int k = 0; k < 10; k++)
		SetOn(winWin, WE_OPTIONS + k, (w->flags & weFlags[k]) != 0);
	SetNumber(winWin, WE_W, w->extent[2] - w->extent[0]);
	SetNumber(winWin, WE_H, w->extent[3] - w->extent[1]);
	SetNumber(winWin, WE_VW, w->visible[2] - w->visible[0]);
	SetNumber(winWin, WE_VH, w->visible[3] - w->visible[1]);
	Set(winWin, WE_CLICK, buttonNames[(w->work_flags & TF_IF_BUTTON_MASK) >> TF_IF_BUTTON_SHIFT]);
	const unsigned bg = w->colours[TF_COL_WORK_BG];
	Set(winWin, WE_BG, bg < 16 ? colourNames[bg] : "None");
}

void ApplyWindowBox(Tab &t) {
	const tf_window_t *w = dm_window(t.m);
	if (w == nullptr)
		return;
	dm_error_t first = DM_OK;
	auto did = [&](dm_error_t e) { if (first == DM_OK) first = e; };
	const std::string name = Get(winWin, WE_NAME), title = Get(winWin, WE_TITLE);
	if (name != EntryName(t, dm_current(t.m)))
		did(dm_window_rename(t.m, name.c_str()));
	if (title != IconText(dm_window(t.m)->title))
		did(dm_window_set_title(t.m, title.c_str()));
	uint32_t flags = 0, mask = 0;
	for (int k = 0; k < 10; k++) {
		mask |= weFlags[k];
		if (On(winWin, WE_OPTIONS + k))
			flags |= weFlags[k];
	}
	if ((dm_window(t.m)->flags & mask) != flags)
		did(dm_window_set_flags(t.m, mask, flags));
	w = dm_window(t.m);
	const int32_t ew = static_cast<int32_t>(Number(winWin, WE_W)), eh = static_cast<int32_t>(Number(winWin, WE_H));
	if (ew > 0 && eh > 0 && (ew != w->extent[2] - w->extent[0] || eh != w->extent[3] - w->extent[1])) {
		const int32_t extent[4] = { w->extent[0], w->extent[3] - eh, w->extent[0] + ew, w->extent[3] };
		did(dm_window_set_extent(t.m, extent));
	}
	w = dm_window(t.m);
	const int32_t vw = static_cast<int32_t>(Number(winWin, WE_VW)), vh = static_cast<int32_t>(Number(winWin, WE_VH));
	if (vw > 0 && vh > 0 && (vw != w->visible[2] - w->visible[0] || vh != w->visible[3] - w->visible[1])) {
		const int32_t visible[4] = { w->visible[0], w->visible[3] - vh, w->visible[0] + vw, w->visible[3] };
		did(dm_window_set_visible(t.m, visible));
	}
	w = dm_window(t.m);
	const int button = Index(buttonNames, 16, Get(winWin, WE_CLICK));
	if (button >= 0 && static_cast<unsigned>(button) != (w->work_flags & TF_IF_BUTTON_MASK) >> TF_IF_BUTTON_SHIFT)
		did(dm_window_set_work_button(t.m, static_cast<unsigned>(button)));
	const std::string bgText = Get(winWin, WE_BG);
	const int bg = bgText == "None" ? 255 : Index(colourNames, 16, bgText);
	if (bg >= 0 && static_cast<unsigned>(bg) != w->colours[TF_COL_WORK_BG])
		did(dm_window_set_colour(t.m, TF_COL_WORK_BG, static_cast<unsigned>(bg)));
	Said(first);
	Refreshed(t);
}

void EditWindow(Tab &t) {
	LoadDialogues();
	if (winWin == 0 || dm_window(t.m) == nullptr) {
		studio_status(winWin == 0 ? "Design: the Window box is not in Studio's Templates" : "Design: there is no window to edit");
		return;
	}
	dlgTab = &t;
	FillWindowBox(t);
	OpenDialogue(winWin, WE_NAME);
}

/* --- windows coming and going ---------------------------------------------------- */

std::string FreeName(const Tab &t, const char *stem) {
	char name[TF_NAME + 1];
	for (int n = 1; n < 1000; n++) {
		snprintf(name, sizeof name, "%.8s%d", stem, n);
		if (tf_find(dm_file(t.m), name) < 0)
			break;
	}
	return name;
}

void AskName(Tab &t, int mode) {
	LoadDialogues();
	nameMode = static_cast<decltype(nameMode)>(mode);
	dlgTab = &t;
	const std::string now = EntryName(t, dm_current(t.m));
	const std::string name = mode == NAME_RENAME ? now : FreeName(t, mode == NAME_COPY && !now.empty() ? now.c_str() : "window");
	if (nameWin == 0) {
		/* no box (the Templates are not ours): the name offered is used */
		Said(mode == NAME_NEW ? dm_window_new(t.m, name.c_str()) : mode == NAME_COPY ? dm_window_duplicate(t.m, name.c_str())
											     : DM_OK);
		Refreshed(t);
		return;
	}
	Set(nameWin, NM_NAME, name);
	OpenDialogue(nameWin, NM_NAME);
}

void NameGiven(Tab &t) {
	const std::string name = Get(nameWin, NM_NAME);
	const dm_error_t e = nameMode == NAME_NEW ? dm_window_new(t.m, name.c_str())
			   : nameMode == NAME_COPY ? dm_window_duplicate(t.m, name.c_str()) : dm_window_rename(t.m, name.c_str());
	Said(e);
	if (e == DM_OK)
		wimp::Close(nameWin);
	Refreshed(t);
}

/* No question is asked: Undo brings the window back, and says so. */
void DeleteWindow(Tab &t) {
	if (dm_window(t.m) == nullptr)
		return;
	const std::string name = EntryName(t, dm_current(t.m));
	const dm_error_t e = dm_window_delete(t.m);
	Said(e);
	if (e == DM_OK)
		studio_status(("Deleted the window '" + name + "'. Undo brings it back").c_str());
	if (dm_current(t.m) < 0 && dm_file(t.m)->nentries > 0)
		(void)dm_choose(t.m, 0);
	Refreshed(t);
}

/* --- the tools ------------------------------------------------------------------- */

void AddIcon(Tab &t, int kind, bool at, int x, int y) {
	uint32_t icon = 0;
	if (kind < 0 || kind >= DM_KIND_COUNT)
		return;
	if (dm_window(t.m) == nullptr) {
		studio_status("Design: make a window first (New window)");
		return;
	}
	if (!at) {
		/* under the lowest icon there is, if the work area has the room;
		 * else each one a step down and right of the last, so that they
		 * do not hide each other */
		const tf_window_t *w = dm_window(t.m);
		uint32_t flags = 0;
		int32_t width = 0, height = 0, lowest = 0;
		const char *text = nullptr, *valid = nullptr;
		(void)dm_kind_proto(static_cast<dm_kind_t>(kind), &flags, &width, &height, &text, &valid);
		for (uint32_t i = 0; i < w->nicons; i++)
			if ((w->icons[i].flags & TF_IF_DELETED) == 0)
				lowest = std::min(lowest, w->icons[i].box[1]);
		x = 32;
		y = lowest - 16;
		if (y - height < w->extent[1] || y - height < w->extent[3] - (w->visible[3] - w->visible[1])) {
			x = 32 + (t.added % 8) * 16;
			y = -32 - (t.added % 8) * 16;
			t.added++;
		}
	}
	Said(dm_add_icon(t.m, static_cast<dm_kind_t>(kind), x, y, &icon));
	Refreshed(t);
}

void AddChosen(void *p, int item) { AddIcon(*static_cast<Tab *>(p), item, false, 0, 0); }

void Export(Tab &t, bool basic) {
	if (t.path.empty()) {
		studio_status("Design: save the Templates file first; the names are written beside it");
		return;
	}
	const std::string dir = Parent(t.path), stem = Leaf(t.path);
	std::string to;
	const _kernel_oserror *e;
	if (basic) {
		to = dir + ".Icons";
		e = designer_export_basic(t.d, to.c_str(), stem.c_str());
	} else {
		int type = 0;
		/* in the h directory if the folder keeps its headers in one */
		to = FileInfo(dir + ".h", &type, nullptr, nullptr) && type == 2 ? dir + ".h.icons" : dir + ".icons/h";
		e = designer_export_c(t.d, to.c_str(), stem.c_str());
	}
	studio_status(e != nullptr ? e->errmess : ("The icon names are written to " + to).c_str());
}

void ExportChosen(void *p, int item) {
	if (item == 0 || item == 1)
		Export(*static_cast<Tab *>(p), item == 1);
}

void Monitor(Tab &t) {
	LoadDialogues();
	if (monWin == 0)
		return;
	if (wimp::IsOpen(monWin)) {
		wimp::Close(monWin);
		return;
	}
	dlgTab = &t;
	OpenDialogue(monWin, -1);
}

void Do(Tab &t, const std::string &id, int x, int y) {
	static std::vector<std::string> names;
	static const char *items[24];
	const int sel = Selected(t);
	if (id == "window.new") AskName(t, NAME_NEW);
	else if (id == "window.copy") { if (dm_window(t.m) != nullptr) AskName(t, NAME_COPY); }
	else if (id == "window.rename") { if (dm_window(t.m) != nullptr) AskName(t, NAME_RENAME); }
	else if (id == "window.delete") DeleteWindow(t);
	else if (id == "window.edit") EditWindow(t);
	else if (id == "icon.add") {
		names.clear();
		for (int k = 0; k < DM_KIND_COUNT; k++)
			names.push_back(dm_kind_name(static_cast<dm_kind_t>(k)));
		for (size_t i = 0; i < names.size(); i++)
			items[i] = names[i].c_str();
		studio_menu("Add icon", items, static_cast<int>(names.size()), x, y, AddChosen, &t);
	} else if (id == "icon.edit") {
		if (sel >= 0) EditIcon(t, sel); else EditWindow(t);
	} else if (id == "icon.delete") { Said(dm_delete(t.m)); Refreshed(t); }
	else if (id == "icon.copy") { Said(dm_duplicate(t.m)); Refreshed(t); }
	else if (id == "align.left") { Said(dm_align(t.m, DM_ALIGN_LEFT)); Refreshed(t); }
	else if (id == "align.right") { Said(dm_align(t.m, DM_ALIGN_RIGHT)); Refreshed(t); }
	else if (id == "align.top") { Said(dm_align(t.m, DM_ALIGN_TOP)); Refreshed(t); }
	else if (id == "align.bottom") { Said(dm_align(t.m, DM_ALIGN_BOTTOM)); Refreshed(t); }
	else if (id == "dist.across") { Said(dm_distribute(t.m, false)); Refreshed(t); }
	else if (id == "dist.down") { Said(dm_distribute(t.m, true)); Refreshed(t); }
	else if (id == "size.same") { Said(dm_same_size(t.m, true, true)); Refreshed(t); }
	else if (id == "grid") {
		t.grid = !t.grid;
		designer_show_grid(t.d, t.grid);
	} else if (id == "test") {
		const _kernel_oserror *e = designer_set_test(t.d, !designer_testing(t.d));
		if (e != nullptr)
			studio_status(e->errmess);
		studio_status(designer_testing(t.d) ? "Test: the window is live. Click Test again to go back to designing"
						    : "Design");
		RedrawAll(t);
	} else if (id == "monitor") Monitor(t);
	else if (id == "export") {
		static const char *const kinds[] = { "C header", "BASIC library" };
		studio_menu("Export", kinds, 2, x, y, ExportChosen, &t);
	}
	if (t.pane != 0)
		wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
}

int ToolState(const Tab &t, int i) {
	const std::string id = tools[i].command;
	const unsigned n = dm_selection_count(t.m);
	const bool window = dm_window(t.m) != nullptr, testing = designer_testing(t.d);
	if (id == "test")
		return !window ? toolbar::OFF : testing ? toolbar::ON : toolbar::NORMAL;
	if (id == "grid")
		return t.grid ? toolbar::ON : toolbar::NORMAL;
	if (id == "monitor")
		return wimp::IsOpen(monWin) ? toolbar::ON : toolbar::NORMAL;
	if (id == "window.new" || id == "export")
		return toolbar::NORMAL;
	if (!window || testing)
		return toolbar::OFF;
	if (id == "icon.delete")
		return n >= 1 ? toolbar::NORMAL : toolbar::OFF;
	if (id.compare(0, 6, "align.") == 0 || id == "size.same")
		return n >= 2 ? toolbar::NORMAL : toolbar::OFF;
	if (id.compare(0, 5, "dist.") == 0)
		return n >= 3 ? toolbar::NORMAL : toolbar::OFF;
	return toolbar::NORMAL;
}

/* --- menus ----------------------------------------------------------------------- */

void IconMenuChosen(void *p, int item) {
	Tab &t = *static_cast<Tab *>(p);
	switch (item) {
	case 0:
		if (menuIcon >= 0) EditIcon(t, menuIcon); else EditWindow(t);
		return;
	case 1: Do(t, "icon.delete", 0, 0); return;
	case 2: Do(t, "icon.copy", 0, 0); return;
	case 3: dm_select_all(t.m); break;
	case 4: dm_select_none(t.m); break;
	case 5:
		if (menuIcon >= 0 && dm_icon_sprite_only(t.m, static_cast<uint32_t>(menuIcon)))
			Said(dm_icon_sprite_to_text(t.m, static_cast<uint32_t>(menuIcon)));
		break;
	case 6: EditWindow(t); return;
	case 7: Do(t, "test", 0, 0); return;
	default: break;
	}
	Refreshed(t);
}

void WindowMenuChosen(void *p, int item) {
	static const char *const ids[] = { "window.new", "window.edit", "window.rename", "window.copy", "window.delete" };
	if (item >= 0 && item < 5)
		Do(*static_cast<Tab *>(p), ids[item], 0, 0);
}

void WindowMenu(Tab &t, int x, int y) {
	static const char *const some[] = { "New window...|", "Edit window...", "Rename...", "Copy...", "Delete" };
	static const char *const none[] = { "New window...|", "-Edit window...", "-Rename...", "-Copy...", "-Delete" };
	studio_menu("Window", dm_window(t.m) != nullptr ? some : none, 5, x, y, WindowMenuChosen, &t);
}

/* --- what the Designer tells us -------------------------------------------------- */

void OnSelection(void *p) {
	Tab &t = *static_cast<Tab *>(p);
	if (t.list != 0)
		wimp::ForceRedraw(t.list, 0, -100000, 4096, 0);
	if (t.pal != 0)
		wimp::ForceRedraw(t.pal, 0, -100000, 4096, 0);
	if (t.pane != 0)
		wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
	/* the Icon box follows the selection, as WinEd's does */
	if (dlgTab == &t && wimp::IsOpen(iconWin) && Selected(t) >= 0) {
		dlgIcon = Selected(t);
		FillIconBox(t);
	}
}
void OnChanged(void *p) {
	Tab &t = *static_cast<Tab *>(p);
	Extents(t);
	RedrawAll(t);
	studio_tab_changed(p);
	if (dlgTab == &t && wimp::IsOpen(iconWin) && dlgIcon >= 0)
		FillIconBox(t);
}
void OnProperties(void *p, int icon) {
	Tab &t = *static_cast<Tab *>(p);
	if (icon >= 0)
		EditIcon(t, icon);
	else
		EditWindow(t);
}
void OnMenu(void *p, int x, int y, int icon) {
	Tab &t = *static_cast<Tab *>(p);
	static std::string first, nameable;
	static const char *items[8] = { "", "Delete", "Copy|", "Select all", "Clear selection|", "", "Edit window...", "Test" };
	const unsigned n = dm_selection_count(t.m);
	menuIcon = icon;
	first = icon >= 0 ? "Edit icon " + std::to_string(icon) + "..." : "-Edit icon...";
	nameable = icon >= 0 && dm_icon_sprite_only(t.m, static_cast<uint32_t>(icon)) ? "Make nameable|" : "-Make nameable|";
	items[0] = first.c_str();
	items[1] = n > 0 ? "Delete" : "-Delete";
	items[2] = n > 0 ? "Copy|" : "-Copy|";
	items[5] = nameable.c_str();
	studio_menu(icon >= 0 ? "Icon" : "Window", items, 8, x, y, IconMenuChosen, &t);
}
const designer_callbacks_t callbacks = { OnSelection, OnChanged, OnProperties, OnMenu };

/* --- painting -------------------------------------------------------------------- */

struct Colours {
	uint32_t back, fore, faint, accent, sel, border, desk;
};

Colours Theme() {
	return { Rgb("sidebar", 0xF0F2F4), Rgb("sidebartext", 0x1F2328), Rgb("linenumbers", 0x5F6B76), Rgb("accent", 0x1F5FC4),
		 Rgb("sidebarselection", 0xD0E4FF), Rgb("border", 0xC8CDD3), Rgb("tabbar", 0xE4E7EB) };
}

void DrawPane(Tab &t, int32_t *b) {
	const Colours c = Theme();
	mono::Redraw(t.pane, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, c.border);
		toolbar::Draw(tools, NTOOLS, ox, oy, std::max(t.w, toolbar::Width(tools, NTOOLS)), [&](int i) { return ToolState(t, i); });
	});
}

/* The browser: the file's windows, then the icons of the one edited. */
void DrawList(Tab &t, int32_t *b) {
	const Colours c = Theme();
	const tf_file_t *f = dm_file(t.m);
	const tf_window_t *w = dm_window(t.m);
	const bool dark = ((c.back >> 16) & 0xFF) + ((c.back >> 8) & 0xFF) + (c.back & 0xFF) < 384;
	mono::Redraw(t.list, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, c.back);
		int y = oy;
		char line[96];
		snprintf(line, sizeof line, "Windows (%u)", static_cast<unsigned>(f->nentries));
		wimp::Text(ox + 20, y - HEAD / 2, line, c.faint, c.back);
		y -= HEAD;
		for (uint32_t i = 0; i < f->nentries; i++, y -= WROW) {
			if (y - WROW > cy1 || y < cy0)
				continue;
			const bool on = static_cast<int>(i) == dm_current(t.m);
			const uint32_t bg = on ? c.sel : c.back;
			if (on)
				wimp::Fill(ox + 8, y - WROW + 2, ox + LIST_W - 8, y - 2, bg);
			wimp::Sprite(20, y - oy - WROW + 14, 64, y - oy - 14, dark ? "td_window" : "tb_window", false);
			const tf_window_t *win = f->entries[i].win;
			wimp::Text(ox + 80, y - 24, EntryName(t, static_cast<int>(i)).c_str(), c.fore, bg);
			if (win != nullptr) {
				snprintf(line, sizeof line, "%s", IconText(win->title).c_str());
				if (line[0] == 0)
					snprintf(line, sizeof line, "%u icons", static_cast<unsigned>(win->nicons));
				wimp::Text(ox + 80, y - 52, wimp::Fit(line, LIST_W - 110).c_str(), c.faint, bg);
			} else
				wimp::Text(ox + 80, y - 52, "not a window", c.faint, bg);
		}
		wimp::Fill(ox + 16, y - 6, ox + LIST_W - 16, y - 4, c.border);
		if (w == nullptr) {
			wimp::Text(ox + 20, y - HEAD / 2 - 6, f->nentries == 0 ? "No windows yet: New window" : "No window chosen", c.faint,
				   c.back);
			return;
		}
		snprintf(line, sizeof line, "Icons in %s (%u)", EntryName(t, dm_current(t.m)).c_str(), static_cast<unsigned>(w->nicons));
		wimp::Text(ox + 20, y - HEAD / 2 - 6, line, c.faint, c.back);
		y -= HEAD;
		for (uint32_t i = 0; i < w->nicons; i++, y -= IROW) {
			if (y - IROW > cy1 || y < cy0)
				continue;
			const bool on = dm_selected(t.m, i);
			const uint32_t bg = on ? c.accent : c.back, fg = on ? 0xFFFFFF : c.fore, dim = on ? 0xFFFFFF : c.faint;
			if (on)
				wimp::Fill(ox + 8, y - IROW + 1, ox + LIST_W - 8, y - 1, bg);
			snprintf(line, sizeof line, "%u", static_cast<unsigned>(i));
			wimp::Text(ox + 56 - wimp::TextWidth(line), y - IROW / 2, line, dim, bg);
			wimp::Text(ox + 76, y - IROW / 2, dm_icon_kind(&w->icons[i]), fg, bg);
			std::string what = IconName(t, static_cast<int>(i));
			const std::string text = IconText(w->icons[i]);
			if (!what.empty() && !text.empty())
				what += ": ";
			what += text;
			wimp::Text(ox + 200, y - IROW / 2, wimp::Fit(what, LIST_W - 230).c_str(), dim, bg);
		}
	});
}

/* What is at a place in the browser (y down from its top): 0 nothing,
 * 1 a window (its entry), 2 an icon, 3 the Windows heading. */
int ListHit(const Tab &t, int y, int *index) {
	const tf_file_t *f = dm_file(t.m);
	const tf_window_t *w = dm_window(t.m);
	if (y < HEAD)
		return 3;
	y -= HEAD;
	if (y < static_cast<int>(f->nentries) * WROW) {
		*index = y / WROW;
		return 1;
	}
	y -= static_cast<int>(f->nentries) * WROW + HEAD;
	if (w != nullptr && y >= 0 && y < static_cast<int>(w->nicons) * IROW) {
		*index = y / IROW;
		return 2;
	}
	return 0;
}

int ListPlace(const Tab &t, int kind, int index) {
	if (kind == 1)
		return HEAD + index * WROW + WROW / 2;
	return HEAD + static_cast<int>(dm_file(t.m)->nentries) * WROW + HEAD + index * IROW + IROW / 2;
}

void DrawCanvas(Tab &t, int32_t *b) {
	const Colours c = Theme();
	const tf_window_t *w = dm_window(t.m);
	mono::Redraw(t.canvas, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, c.desk);
		char line[160];
		if (w == nullptr) {
			wimp::Text(ox + MARGIN_X, oy - 60, dm_file(t.m)->nentries == 0 ? "This file has no windows yet." : "No window is chosen.",
				   c.fore, c.desk);
			wimp::Text(ox + MARGIN_X, oy - 104, "New window, the first button above, makes one.", c.faint, c.desk);
			return;
		}
		snprintf(line, sizeof line, "%s   work area %d x %d OS units   opens %d x %d   %u icons%s",
			 EntryName(t, dm_current(t.m)).c_str(), w->extent[2] - w->extent[0], w->extent[3] - w->extent[1],
			 w->visible[2] - w->visible[0], w->visible[3] - w->visible[1], static_cast<unsigned>(w->nicons),
			 designer_testing(t.d) ? "   TEST" : "");
		wimp::Text(ox + MARGIN_X, oy - 36, line, c.faint, c.desk);
	});
}

constexpr int PAL_TOP = HEAD, PAL_COLS = 2, PAL_X = 16, PAL_GAP = 8;

int PalRows() { return (DM_KIND_COUNT + PAL_COLS - 1) / PAL_COLS; }

bool PalTile(int kind, int *x0, int *y0) {
	if (kind < 0 || kind >= DM_KIND_COUNT)
		return false;
	*x0 = PAL_X + (kind % PAL_COLS) * (TILE_W + PAL_GAP);
	*y0 = PAL_TOP + (kind / PAL_COLS) * (TILE_H + PAL_GAP);
	return true;
}

int PalHit(int x, int y) {
	for (int k = 0; k < DM_KIND_COUNT; k++) {
		int x0 = 0, y0 = 0;
		(void)PalTile(k, &x0, &y0);
		if (x >= x0 && x < x0 + TILE_W && y >= y0 && y < y0 + TILE_H)
			return k;
	}
	return -1;
}

/* The picker's samples are icons of the picker's own window, one of each
 * kind made as dm_add_icon will make it (but never taking a click for
 * itself: button type 10, as the surface's are), so the Wimp draws them
 * as it will draw them in a program's window, in whatever theme is on.
 * (Wimp_PlotIcon in the redraw loop drew the plain ones but not those
 * whose sprite comes from the validation string: seen on the board.) */
void MakeSamples(Tab &t) {
	for (int k = 0; k < DM_KIND_COUNT; k++) {
		int x0 = 0, y0 = 0, width = 0, height = 0;
		uint32_t flags = 0;
		const char *text = "", *valid = nullptr;
		(void)PalTile(k, &x0, &y0);
		(void)dm_kind_proto(static_cast<dm_kind_t>(k), &flags, &width, &height, &text, &valid);
		const int iw = std::min(width, TILE_W - 32), ih = std::min(height, 48);
		struct { int32_t window, x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic = {};
		ic.window = t.pal;
		ic.x0 = x0 + (TILE_W - iw) / 2;
		ic.x1 = ic.x0 + iw;
		ic.y1 = -y0 - 38 + ih / 2;
		ic.y0 = ic.y1 - ih;
		ic.flags = (flags & ~TF_IF_BUTTON_MASK & ~TF_IF_ESG_MASK) | (10u << TF_IF_BUTTON_SHIFT);
		if (valid != nullptr && protoText != nullptr) {
			char *tx = protoText + k * 64, *va = tx + 32;
			snprintf(tx, 32, "%s", text[0] != 0 ? text : k == DM_KIND_WRITABLE ? "Text" : k == DM_KIND_DISPLAY ? "42" : "");
			snprintf(va, 32, "%s", valid);
			ic.flags |= TF_IF_INDIRECTED;
			ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(tx));
			ic.data[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(va));
			ic.data[2] = 32;
		} else {
			ic.flags &= ~TF_IF_INDIRECTED;
			snprintf(reinterpret_cast<char *>(ic.data), 12, "%s", text);
		}
		(void)_swix(Wimp_CreateIcon, _INR(0, 1), 0L, &ic);
	}
}

/* The picker: one of each kind; the samples are over the tiles. */
void DrawPal(Tab &t, int32_t *b) {
	const Colours c = Theme();
	const tf_window_t *w = dm_window(t.m);
	const int sel = Selected(t);
	const uint32_t tile = Rgb("background", 0xFFFFFF);
	mono::Redraw(t.pal, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, c.back);
		wimp::Text(ox + 20, oy - HEAD / 2, "Icons: drag onto the window", c.faint, c.back);
		for (int k = 0; k < DM_KIND_COUNT; k++) {
			int x0 = 0, y0 = 0;
			(void)PalTile(k, &x0, &y0);
			wimp::Fill(ox + x0, oy - y0 - TILE_H, ox + x0 + TILE_W, oy - y0, c.border);
			wimp::Fill(ox + x0 + 2, oy - y0 - TILE_H + 2, ox + x0 + TILE_W - 2, oy - y0 - 2, tile);
			/* the Wimp's grey behind the sample, as a window would have */
			wimp::Fill(ox + x0 + 8, oy - y0 - 68, ox + x0 + TILE_W - 8, oy - y0 - 8, 0xDDDDDD);
			const char *name = dm_kind_name(static_cast<dm_kind_t>(k));
			wimp::Text(ox + x0 + (TILE_W - wimp::TextWidth(name)) / 2, oy - y0 - TILE_H + 22, name, c.fore, tile);
		}
		/* what is selected, in a few words */
		int y = oy - (PAL_TOP + PalRows() * (TILE_H + PAL_GAP) + 12);
		wimp::Fill(ox + 16, y, ox + PAL_W - 16, y + 2, c.border);
		char line[200];
		if (w == nullptr)
			return;
		if (sel >= 0 && static_cast<uint32_t>(sel) < w->nicons) {
			const tf_icon_t &i = w->icons[sel];
			const unsigned n = dm_selection_count(t.m);
			snprintf(line, sizeof line, "Icon %d  %s%s", sel, dm_icon_kind(&i), n > 1 ? "  (and others)" : "");
			wimp::Text(ox + 20, y - 32, line, c.fore, c.back);
			const std::string name = IconName(t, sel);
			snprintf(line, sizeof line, "Name  %s", name.empty() ? "(none)" : name.c_str());
			wimp::Text(ox + 20, y - 72, wimp::Fit(line, PAL_W - 40).c_str(), c.faint, c.back);
			snprintf(line, sizeof line, "Text  %s", IconText(i).c_str());
			wimp::Text(ox + 20, y - 108, wimp::Fit(line, PAL_W - 40).c_str(), c.faint, c.back);
			snprintf(line, sizeof line, "At  %d, %d   %d x %d", i.box[0], i.box[3], i.box[2] - i.box[0], i.box[3] - i.box[1]);
			wimp::Text(ox + 20, y - 144, line, c.faint, c.back);
		} else {
			snprintf(line, sizeof line, "Window  %s", EntryName(t, dm_current(t.m)).c_str());
			wimp::Text(ox + 20, y - 32, line, c.fore, c.back);
			snprintf(line, sizeof line, "Title  %s", IconText(w->title).c_str());
			wimp::Text(ox + 20, y - 72, wimp::Fit(line, PAL_W - 40).c_str(), c.faint, c.back);
			wimp::Text(ox + 20, y - 108, "Nothing is selected", c.faint, c.back);
		}
		wimp::Text(ox + 20, y - 188, "Edit...", c.accent, c.back);
	});
}

int PalInfoTop() { return PAL_TOP + PalRows() * (TILE_H + PAL_GAP) + 12; }

/* --- placing the nested windows -------------------------------------------------- */

std::map<int32_t, std::array<int, 4>> overhang;

/* Open a window nested in the pane so that it and its scroll bars fill a
 * place given from the pane's top left, y down (frame.cxx's OpenAt). */
void OpenIn(Tab &t, int32_t win, int x0, int y0, int x1, int y1) {
	wimp::State p {}, s {};
	if (win == 0 || !wimp::GetState(t.pane, p))
		return;
	int sx = 0, sy = 0;
	if (wimp::GetState(win, s)) {
		sx = s.sx;
		sy = s.sy;
	}
	std::array<int, 4> o = { 0, 0, 0, 0 };
	auto known = overhang.find(win);
	if (known != overhang.end())
		o = known->second;
	const int ax0 = p.x0 + x0, ay0 = p.y1 - y1, ax1 = p.x0 + x1, ay1 = p.y1 - y0;
	wimp::OpenChild(win, t.pane, ax0 + o[0], ay0 + o[1], ax1 - o[2], ay1 - o[3], sx, sy);
	if (known == overhang.end()) {
		int32_t b[5] = { win, 0, 0, 0, 0 };
		if (_swix(Wimp_GetWindowOutline, _IN(1), b) == nullptr) {
			o = { std::max(0, ax0 - b[1]), std::max(0, ay0 - b[2]), std::max(0, b[3] - ax1), std::max(0, b[4] - ay1) };
			overhang[win] = o;
			if (o[0] | o[1] | o[2] | o[3])
				wimp::OpenChild(win, t.pane, ax0 + o[0], ay0 + o[1], ax1 - o[2], ay1 - o[3], sx, sy);
		}
	}
}

void Place(Tab &t) {
	const int pal = t.w > LIST_W + PAL_W + 400 ? PAL_W : 0;
	OpenIn(t, t.list, 0, TOOL_H, LIST_W, t.h);
	OpenIn(t, t.canvas, LIST_W + EDGE, TOOL_H, t.w - pal - (pal ? EDGE : 0), t.h);
	if (pal)
		OpenIn(t, t.pal, t.w - pal, TOOL_H, t.w, t.h);
	else
		wimp::Close(t.pal);
}

/* --- the tab --------------------------------------------------------------------- */

bool Claims(const char *path, int filetype) {
	return filetype == 0xFEC;
}

void *Open(const char *path, int32_t *window) {
	const _kernel_oserror *e = nullptr;
	auto t = std::make_unique<Tab>();
	t->path = path;
	if (path[0] == 0)
		t->d = designer_new(&callbacks, t.get());
	else
		t->d = designer_open(path, &callbacks, t.get(), &e);
	if (t->d == nullptr) {
		studio_status(e != nullptr ? e->errmess : "The Templates file could not be read");
		return nullptr;
	}
	t->m = designer_model(t->d);
	if (protoText == nullptr)
		protoText = static_cast<char *>(appspace_calloc(DM_KIND_COUNT, 64));
	t->pane = wimp::Create(wimp::WF_NEW, 3, 8192, 8192, 255);
	/* button type 10: a click, a drag and a double click each said */
	t->list = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 10, LIST_W, 400, 255);
	t->canvas = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL | wimp::WF_HSCROLL, 3, 2000, 2000, 255);
	t->pal = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 10, PAL_W, PalInfoTop() + 230, 255);
	if (t->pane == 0 || t->list == 0 || t->canvas == 0 || t->pal == 0) {
		for (int32_t w : { t->pal, t->canvas, t->list, t->pane })
			if (w != 0)
				(void)_swix(Wimp_DeleteWindow, _IN(1), &w);
		designer_close(t->d);
		return nullptr;
	}
	if (dm_file(t->m)->nentries > 0 && dm_current(t->m) < 0)
		(void)dm_choose(t->m, 0);
	Extents(*t);
	MakeSamples(*t);
	*window = t->pane;
	tabs.push_back(t.get());
	return t.release();
}

void Close(void *instance) {
	Tab *t = static_cast<Tab *>(instance);
	tabs.erase(std::remove(tabs.begin(), tabs.end(), t), tabs.end());
	if (dlgTab == t) {
		for (int32_t w : { iconWin, winWin, nameWin, monWin })
			wimp::Close(w);
		dlgTab = nullptr;
	}
	if (palDrag == t)
		palDrag = nullptr;
	designer_close(t->d);
	for (int32_t w : { t->pal, t->canvas, t->list, t->pane })
		if (w != 0) {
			overhang.erase(w);
			(void)_swix(Wimp_DeleteWindow, _IN(1), &w);
		}
	delete t;
}

bool IsDialogue(int32_t w) { return w != 0 && (w == iconWin || w == winWin || w == nameWin || w == monWin); }

bool Owns(void *instance, int32_t w) {
	const Tab &t = *static_cast<Tab *>(instance);
	if (w == 0)
		return false;
	return w == t.pane || w == t.list || w == t.canvas || w == t.pal || w == static_cast<int32_t>(designer_window(t.d)) ||
	       (dlgTab == &t && IsDialogue(w));
}

void Adjust(int32_t win, int icon, int by, long low, long high) {
	SetNumber(win, icon, std::clamp(Number(win, icon) + by, low, high));
}

Tab *menuTab = nullptr;
int32_t menuWin = 0;
int menuField = 0;
void FieldChosen(void *, int item) {
	const bool colour = menuField == IE_FG || menuField == IE_BG || (menuWin == winWin && menuField == WE_BG);
	if (item >= 0 && item < 16)
		Set(menuWin, menuField, colour ? colourNames[item] : buttonNames[item]);
}

void FieldMenu(Tab &t, int32_t win, int field, bool colour, int x, int y) {
	menuTab = &t;
	menuWin = win;
	menuField = field;
	studio_menu(colour ? "Colour" : "When clicked", colour ? colourNames : buttonNames, 16, x, y, FieldChosen, nullptr);
}

bool DialogueEvent(Tab &t, int reason, int32_t *b) {
	const int32_t win = reason == 6 ? b[3] : b[0];
	if (reason == 2) {
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	}
	if (reason == 3) {
		wimp::Close(win);
		if (win == monWin && t.pane != 0)
			wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
		return true;
	}
	if (reason == 8) {
		const int code = b[6];
		if (code == 13) {
			if (win == iconWin) { ApplyIconBox(t); wimp::Close(iconWin); }
			else if (win == winWin) { ApplyWindowBox(t); wimp::Close(winWin); }
			else if (win == nameWin) NameGiven(t);
		} else if (code == 27)
			wimp::Close(win);
		else
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return true;
	}
	if (reason != 6)
		return false;
	const int icon = b[4], by = (b[2] & 1) ? -1 : 1;
	const bool adjust = (b[2] & 1) != 0;
	if (b[2] & 2)
		return true;
	if (win == iconWin) {
		switch (icon) {
		case IE_SPACE_UP: Adjust(win, IE_SPACE, by, 1, 4096); break;
		case IE_SPACE_DOWN: Adjust(win, IE_SPACE, -by, 1, 4096); break;
		case IE_ESG_UP: Adjust(win, IE_ESG, by, 0, 31); break;
		case IE_ESG_DOWN: Adjust(win, IE_ESG, -by, 0, 31); break;
		case IE_CLICK_MENU: FieldMenu(t, win, IE_CLICK, false, b[0], b[1]); break;
		case IE_FG_MENU: FieldMenu(t, win, IE_FG, true, b[0], b[1]); break;
		case IE_BG_MENU: FieldMenu(t, win, IE_BG, true, b[0], b[1]); break;
		case IE_CANCEL:
			if (adjust) FillIconBox(t); else wimp::Close(win);
			break;
		case IE_SET:
			ApplyIconBox(t);
			if (!adjust)
				wimp::Close(win);
			break;
		default: break;
		}
	} else if (win == winWin) {
		static const int fields[4] = { WE_W, WE_H, WE_VW, WE_VH };
		for (int f : fields) {
			if (icon == f + 1) Adjust(win, f, by * 4, 4, 32000);
			if (icon == f + 2) Adjust(win, f, -by * 4, 4, 32000);
		}
		switch (icon) {
		case WE_CLICK_MENU: FieldMenu(t, win, WE_CLICK, false, b[0], b[1]); break;
		case WE_BG_MENU: FieldMenu(t, win, WE_BG, true, b[0], b[1]); break;
		case WE_CANCEL:
			if (adjust) FillWindowBox(t); else wimp::Close(win);
			break;
		case WE_SET:
			ApplyWindowBox(t);
			if (!adjust)
				wimp::Close(win);
			break;
		default: break;
		}
	} else if (win == nameWin) {
		if (icon == NM_CANCEL)
			wimp::Close(win);
		else if (icon == NM_OK)
			NameGiven(t);
	}
	return true;
}

void ListClick(Tab &t, const int32_t *b) {
	wimp::State s {};
	if (!wimp::GetState(t.list, s))
		return;
	int index = -1;
	const int what = ListHit(t, (s.y1 - s.sy) - b[1], &index);
	const int buttons = b[2];
	if (what == 1 && (buttons & (0x400 | 0x100 | 0x4 | 0x2)) != 0 && index != dm_current(t.m)) {
		const _kernel_oserror *e = designer_show(t.d, index);
		if (e != nullptr)
			studio_status(e->errmess);
		Extents(t);
		RedrawAll(t);
	}
	if (buttons & 2) {
		if (what == 2 && index >= 0) {
			if (!dm_selected(t.m, static_cast<uint32_t>(index)))
				dm_select(t.m, static_cast<uint32_t>(index), DM_SELECT_ONLY);
			designer_reselect(t.d);
			OnSelection(&t);
			OnMenu(&t, b[0], b[1], index);
		} else
			WindowMenu(t, b[0], b[1]);
		return;
	}
	if (what == 1 && (buttons & 0x4))
		EditWindow(t);
	else if (what == 2 && (buttons & (0x400 | 0x100))) {
		dm_select(t.m, static_cast<uint32_t>(index), (buttons & 0x100) ? DM_SELECT_TOGGLE : DM_SELECT_ONLY);
		designer_reselect(t.d);
		OnSelection(&t);
	} else if (what == 2 && (buttons & 0x4))
		EditIcon(t, index);
}

void PalClick(Tab &t, const int32_t *b) {
	wimp::State s {};
	if (!wimp::GetState(t.pal, s) || (b[2] & 2))
		return;
	const int x = b[0] - (s.x0 - s.sx), y = (s.y1 - s.sy) - b[1];
	const int kind = PalHit(x, y);
	if (kind < 0) {
		if (y >= PalInfoTop() && (b[2] & (0x400 | 0x4)))
			Do(t, "icon.edit", b[0], b[1]);
		return;
	}
	if (b[2] & 0x4)
		AddIcon(t, kind, false, 0, 0);
	else if (b[2] & 0x40) {
		/* a box the size of the icon, dragged about the whole screen; where
		 * it is let go is looked at from null events (PalDragStep) */
		uint32_t flags = 0;
		int32_t width = 0, height = 0;
		const char *text = nullptr, *valid = nullptr;
		(void)dm_kind_proto(static_cast<dm_kind_t>(kind), &flags, &width, &height, &text, &valid);
		int32_t drag[10] = { 0, 5, b[0], b[1] - height, b[0] + width, b[1], -16000, -16000, 32000, 32000 };
		if (_swix(Wimp_DragBox, _IN(1), drag) == nullptr) {
			palDrag = &t;
			palDragKind = kind;
		}
	} else if (b[2] & 0x400)
		studio_status((std::string(dm_kind_name(static_cast<dm_kind_t>(kind))) +
			       ": drag it onto the window, or double-click to add one").c_str());
}

void PalDragStep() {
	int32_t ptr[5] = {};
	if (palDrag == nullptr || _swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr)
		return;
	if ((ptr[2] & 5) != 0)
		return;
	Tab &t = *palDrag;
	palDrag = nullptr;
	(void)_swix(Wimp_DragBox, _IN(1), -1L);
	const int32_t surface = static_cast<int32_t>(designer_window(t.d));
	wimp::State s {};
	if (surface != 0 && wimp::GetState(surface, s) && ptr[0] >= s.x0 && ptr[0] < s.x1 && ptr[1] >= s.y0 && ptr[1] < s.y1)
		AddIcon(t, palDragKind, true, ptr[0] - (s.x0 - s.sx), ptr[1] - (s.y1 - s.sy));
	else
		studio_status("Design: let go over the window to add the icon there");
}

void MonitorStep() {
	static std::string last;
	if (dlgTab == nullptr || !wimp::IsOpen(monWin))
		return;
	Tab &t = *dlgTab;
	int32_t ptr[5] = {};
	const int32_t surface = static_cast<int32_t>(designer_window(t.d));
	const tf_window_t *w = dm_window(t.m);
	wimp::State s {};
	if (_swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr)
		return;
	char at[60] = "", icon[60] = "", box[60] = "", size[60] = "";
	if (w != nullptr && surface != 0 && ptr[3] == surface && wimp::GetState(surface, s)) {
		const int x = ptr[0] - (s.x0 - s.sx), y = ptr[1] - (s.y1 - s.sy);
		const int i = dm_icon_at(t.m, x, y);
		snprintf(at, sizeof at, "%d, %d", x, y);
		if (i >= 0) {
			const tf_icon_t &ic = w->icons[i];
			const std::string name = IconName(t, i);
			snprintf(icon, sizeof icon, "%d  %s  %.24s", i, dm_icon_kind(&ic), name.c_str());
			snprintf(box, sizeof box, "%d, %d, %d, %d", ic.box[0], ic.box[1], ic.box[2], ic.box[3]);
			snprintf(size, sizeof size, "%d x %d", ic.box[2] - ic.box[0], ic.box[3] - ic.box[1]);
		} else
			snprintf(icon, sizeof icon, "the work area");
	}
	const std::string all = std::string(at) + "|" + icon + "|" + box + "|" + size;
	if (all == last)
		return;
	last = all;
	Set(monWin, MO_POINTER, at);
	Set(monWin, MO_ICON, icon);
	Set(monWin, MO_BOX, box);
	Set(monWin, MO_SIZE, size);
}

bool Event(void *instance, int reason, int32_t *b) {
	Tab &t = *static_cast<Tab *>(instance);
	const int32_t win = reason == 6 ? b[3] : b[0];
	if (IsDialogue(win))
		return DialogueEvent(t, reason, b);
	if (win == t.pane || win == t.list || win == t.canvas || win == t.pal) {
		switch (reason) {
		case 1:
			if (win == t.pane) DrawPane(t, b);
			else if (win == t.list) DrawList(t, b);
			else if (win == t.canvas) DrawCanvas(t, b);
			else DrawPal(t, b);
			return true;
		case 2:
			(void)_swix(Wimp_OpenWindow, _IN(1), b);
			return true;
		case 6: {
			if (win == t.list) { ListClick(t, b); break; }
			if (win == t.pal) { PalClick(t, b); break; }
			if (win == t.canvas) {
				if (b[2] & 2)
					OnMenu(&t, b[0], b[1], -1);
				else if (!designer_testing(t.d)) {
					dm_select_none(t.m);
					designer_reselect(t.d);
					OnSelection(&t);
				}
				break;
			}
			wimp::State s {};
			if (!wimp::GetState(t.pane, s))
				return true;
			const int x = b[0] - (s.x0 - s.sx), y = (s.y1 - s.sy) - b[1];
			const int i = toolbar::Hit(tools, NTOOLS, x, y);
			toolbar::TipClose();
			if (i >= 0 && !(b[2] & 2) && ToolState(t, i) != toolbar::OFF)
				Do(t, tools[i].command, b[0], b[1]);
			break;
		}
		case 8: {
			const Command *c = b[6] >= 0x180 ? CommandForKey(b[6]) : nullptr;
			if (c != nullptr)
				c->run();
			else
				(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
			break;
		}
		default:
			return false;
		}
		return true;
	}
	if (designer_event(t.d, reason, b))
		return true;
	if (reason == 8) {
		/* a key the Designer has no use for: a command's, or the next task's */
		const Command *c = b[6] >= 0x180 || b[6] < 32 ? CommandForKey(b[6]) : nullptr;
		if (c != nullptr)
			c->run();
		else
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
		return true;
	}
	return false;
}

void Shown(void *instance, bool visible, int w, int h) {
	Tab &t = *static_cast<Tab *>(instance);
	t.visible = visible;
	t.w = w;
	t.h = h;
	if (visible) {
		Extents(t);
		Place(t);
		/* room above the surface for the window's own title bar */
		const _kernel_oserror *e = designer_attach(t.d, t.canvas, MARGIN_X, MARGIN_Y);
		if (e != nullptr)
			studio_status(e->errmess);
	} else {
		designer_detach(t.d);
		for (int32_t c : { t.list, t.canvas, t.pal })
			wimp::Close(c);
	}
}

void ThemeChanged(void *instance) {
	Tab &t = *static_cast<Tab *>(instance);
	RedrawAll(t);
	(void)designer_refresh(t.d);
}

const char *Title(void *instance) {
	static std::string title;
	const Tab &t = *static_cast<Tab *>(instance);
	title = t.path.empty() ? "Templates" : Leaf(t.path);
	return title.c_str();
}

bool Modified(void *instance) { return dm_modified(static_cast<Tab *>(instance)->m); }

bool SaveAs(void *instance, const char *path) {
	Tab &t = *static_cast<Tab *>(instance);
	const _kernel_oserror *e = designer_save(t.d, path);
	if (e != nullptr) {
		studio_status((std::string("Not saved: ") + e->errmess).c_str());
		return false;
	}
	t.path = path;
	studio_status(("Saved " + t.path).c_str());
	studio_tab_changed(&t);
	return true;
}

bool Save(void *instance) {
	Tab &t = *static_cast<Tab *>(instance);
	if (t.path.empty()) {
		studio_status("This Templates file has no name yet: Save, from the menu, and drag its icon to a directory");
		return false;
	}
	return SaveAs(instance, t.path.c_str());
}

bool TabCommand(void *instance, const char *what) {
	Tab &t = *static_cast<Tab *>(instance);
	const std::string id = what;
	if (id == "can.undo") return dm_can_undo(t.m);
	if (id == "can.redo") return dm_can_redo(t.m);
	if (id == "edit.undo") Said(dm_undo(t.m));
	else if (id == "edit.redo") Said(dm_redo(t.m));
	else if (id == "edit.selectall") dm_select_all(t.m);
	else if (id == "edit.clearselection") dm_select_none(t.m);
	else if (id == "edit.duplicate") Said(dm_duplicate(t.m));
	else if (id == "edit.deleteline") Said(dm_delete(t.m));
	else
		return false;
	if (dm_current(t.m) < 0 && dm_file(t.m)->nentries > 0)
		(void)dm_choose(t.m, 0);
	Refreshed(t);
	return true;
}

const char *Help(void *instance, int32_t window, int x, int y) {
	static std::string help;
	Tab &t = *static_cast<Tab *>(instance);
	wimp::State s {};
	help.clear();
	if (!wimp::GetState(window, s))
		return "";
	const int wx = x - (s.x0 - s.sx), wy = (s.y1 - s.sy) - y;
	if (window == t.pane) {
		const int i = toolbar::Hit(tools, NTOOLS, wx, wy);
		if (i >= 0)
			help = tools[i].help;
	} else if (window == t.pal) {
		const int k = PalHit(wx, wy);
		if (k >= 0)
			help = std::string(dm_kind_name(static_cast<dm_kind_t>(k))) + ". Drag it onto the window, or double-click to add one";
	}
	return help.c_str();
}

const studio_tabkind designKind = { "Design", Claims, Open, Close, Owns, Event, nullptr, Shown, ThemeChanged, Title, Modified,
				    Save, TabCommand, Help, SaveAs };

bool WantsNull() {
	if (palDrag != nullptr)
		return true;
	for (const Tab *t : tabs)
		if (t->visible && designer_wants_null(t->d))
			return true;
	return false;
}

void Null(int32_t *block) {
	PalDragStep();
	for (Tab *t : tabs)
		if (t->visible && designer_wants_null(t->d))
			(void)designer_event(t->d, 0, block);
}

/* On every null event the frame has (ten a second while the pointer is
 * over one of our windows): the monitor, and the toolbar's buttons that
 * depend on the selection. */
void Tick() {
	MonitorStep();
	for (Tab *t : tabs) {
		if (!t->visible)
			continue;
		std::vector<int> now(NTOOLS);
		for (int i = 0; i < NTOOLS; i++)
			now[static_cast<size_t>(i)] = ToolState(*t, i);
		if (now != t->states) {
			t->states = now;
			wimp::ForceRedraw(t->pane, 0, -TOOL_H, 8192, 0);
		}
	}
}

/* --- for the script (script.cxx): "design ..." ----------------------------------- */

void Send(int32_t win, int x, int y, int buttons, int icon) {
	int32_t b[8] = { x, y, buttons, win, icon, 0, 0, 0 };
	(void)_swix(Wimp_SendMessage, _INR(0, 2), 6L, b, static_cast<long>(win));
}

bool WorkPoint(int32_t win, int wx, int wy, int *x, int *y) {
	wimp::State s {};
	if (!wimp::GetState(win, s))
		return false;
	*x = s.x0 - s.sx + wx;
	*y = s.y1 - s.sy - wy;
	return true;
}

std::string Describe(Tab &t) {
	std::string out;
	const tf_file_t *f = dm_file(t.m);
	const tf_window_t *w = dm_window(t.m);
	out += "design: " + (t.path.empty() ? std::string("(untitled)") : t.path) + (dm_modified(t.m) ? " *" : "") +
	       (designer_testing(t.d) ? " TEST" : "") + "\n";
	for (uint32_t i = 0; i < f->nentries; i++)
		out += "  window " + std::to_string(i) + ": " + EntryName(t, static_cast<int>(i)) +
		       (static_cast<int>(i) == dm_current(t.m) ? " (edited)" : "") + "\n";
	for (uint32_t i = 0; w != nullptr && i < w->nicons && i < 60; i++) {
		char line[200];
		const std::string name = IconName(t, static_cast<int>(i));
		snprintf(line, sizeof line, "  icon %u: %s%s '%s' name '%s' box %d %d %d %d flags &%X\n", static_cast<unsigned>(i),
			 dm_selected(t.m, i) ? "[sel] " : "", dm_icon_kind(&w->icons[i]), IconText(w->icons[i]).c_str(), name.c_str(),
			 w->icons[i].box[0], w->icons[i].box[1], w->icons[i].box[2], w->icons[i].box[3], w->icons[i].flags);
		out += line;
	}
	out += std::string("  boxes open:") + (wimp::IsOpen(iconWin) ? " Icon" : "") + (wimp::IsOpen(winWin) ? " Window" : "") +
	       (wimp::IsOpen(nameWin) ? " Name" : "") + (wimp::IsOpen(monWin) ? " Monitor" : "") + "\n";
	out += "  surface: " + std::to_string(designer_window(t.d)) + (wimp::IsOpen(static_cast<int32_t>(designer_window(t.d))) ? " open" : " closed") +
	       ", browser " + (wimp::IsOpen(t.list) ? "open" : "closed") + ", picker " + (wimp::IsOpen(t.pal) ? "open" : "closed") + "\n";
	if (wimp::IsOpen(monWin))
		out += "  monitor: " + Get(monWin, MO_POINTER) + " | " + Get(monWin, MO_ICON) + " | " + Get(monWin, MO_BOX) + "\n";
	return out;
}

bool Verb(const std::vector<std::string> &w, std::string &report) {
	if (w.empty() || w[0] != "design")
		return false;
	Tab *front = nullptr;
	for (Tab *t : tabs)
		if (t->visible)
			front = t;
	if (front == nullptr) {
		report = "design: no Design tab is in front";
		return true;
	}
	Tab &t = *front;
	auto arg = [&](size_t n) { return n < w.size() ? w[n] : std::string(); };
	auto num = [&](size_t n) { return n < w.size() ? static_cast<int>(strtol(w[n].c_str() + (w[n][0] == '&'), nullptr, w[n][0] == '&' ? 16 : 0)) : 0; };
	const std::string &v = arg(1);
	int x = 0, y = 0;
	if (v == "state")
		report = Describe(t);
	else if (v == "tool") {
		for (int i = 0; i < NTOOLS; i++)
			if (arg(2) == tools[i].command) {
				int x0 = 0, x1 = 0;
				(void)toolbar::Place(tools, NTOOLS, i, &x0, &x1);
				if (WorkPoint(t.pane, (x0 + x1) / 2, TOOL_H / 2, &x, &y))
					Send(t.pane, x, y, 4, -1);
				return true;
			}
		report = "design tool " + arg(2) + ": no such button";
	} else if (v == "window" || v == "icon") {
		const int buttons = arg(3) == "double" ? 0x4 : arg(3) == "menu" ? 0x2 : arg(3) == "adjust" ? 0x100 : 0x400;
		if (WorkPoint(t.list, 120, ListPlace(t, v == "window" ? 1 : 2, num(2)), &x, &y))
			Send(t.list, x, y, buttons, -1);
	} else if (v == "surface") {
		const int32_t s = static_cast<int32_t>(designer_window(t.d));
		/* in the window's own work area, y upwards, as an icon's box is */
		if (s != 0 && WorkPoint(s, num(2), -num(3), &x, &y))
			Send(s, x, y, w.size() > 4 ? num(4) : 0x400, -1);
		else
			report = "design surface: the window is not open";
	} else if (v == "pal") {
		int x0 = 0, y0 = 0;
		if (PalTile(num(2), &x0, &y0) && WorkPoint(t.pal, x0 + TILE_W / 2, y0 + TILE_H / 2, &x, &y))
			Send(t.pal, x, y, arg(3) == "double" ? 0x4 : 0x400, -1);
		else
			report = "design pal: the picker is not open";
	} else if (v == "box") {
		const int32_t win = arg(2) == "icon" ? iconWin : arg(2) == "window" ? winWin : arg(2) == "name" ? nameWin : monWin;
		if (!wimp::IsOpen(win)) {
			report = "design box " + arg(2) + ": it is not open";
			return true;
		}
		if (arg(3) == "click") {
			int32_t st[10] = { win, num(4) };
			(void)_swix(Wimp_GetIconState, _IN(1), st);
			if (WorkPoint(win, (st[2] + st[4]) / 2, -(st[3] + st[5]) / 2, &x, &y))
				Send(win, x, y, w.size() > 5 ? num(5) : 4, num(4));
		} else if (arg(3) == "text") {
			std::string text;
			for (size_t i = 5; i < w.size(); i++)
				text += (i > 5 ? " " : "") + w[i];
			Set(win, num(4), text);
		} else if (arg(3) == "on")
			SetOn(win, num(4), num(5) != 0);
		else if (arg(3) == "read")
			report = "box " + arg(2) + " icon " + arg(4) + ": '" + Get(win, num(4)) + "'" + (On(win, num(4)) ? " (on)" : "");
	} else
		report = "design: not understood: " + v;
	return true;
}

}

extern "C" void studio_part_design_init(void) {
	studio_tabkind_register(&designKind);
	studio_null_register(WantsNull, Null);
	frame::OnTick(Tick);
	script::Register(Verb);
}

/* For the tests: the first open tab's model and a property of the
 * selection (or of the window) set as the dialogue boxes set it. */
extern "C" dm_t *studio_design_model(void) { return tabs.empty() ? nullptr : tabs[0]->m; }
extern "C" void studio_design_set(int field, const char *text) {
	if (tabs.empty())
		return;
	Said(ApplyField(*tabs[0], Selected(*tabs[0]), field, text));
	Refreshed(*tabs[0]);
}
