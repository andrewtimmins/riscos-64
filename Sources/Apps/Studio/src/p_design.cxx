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

/* p_design.cxx: the Design tab (Doc.Plans.DevTools 4, 9.1 Q8 and Q9): a
 * Templates file (&FEC) opens in parts/designer instead of as text.
 *
 * The tab's pane has a row of tools along the top (which window, Design
 * or Test, the grid, Add, Delete, Undo, Redo, Export), the properties
 * down the left and the Designer's surface, the window itself made by
 * the Wimp, in the rest.
 *
 * The properties are built on the model (h.model): writable icons of the
 * Wimp's own for what is typed (Return sets it) and boxes for the flags
 * (a click sets it).  With an icon selected they are the icon's; with
 * none, the window's.  Every change is one dm_ call, so it can be
 * undone, then designer_refresh.
 *
 * Naming a sprite-only icon: it has no validation string to hold an N
 * command, so the offer is made to turn it into an indirected
 * text-and-sprite icon with no text and an S command (Andy, 08/12/2026).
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

constexpr int TOOL_H = 64, PROP_W = 560, FIELD_H = 60, FIELDS = 7, FLAG_H = 44, LABEL_W = 180;

struct Flag {
	const char *name;
	uint32_t bit;
};
const Flag iconFlags[] = { { "Text", TF_IF_TEXT }, { "Sprite", TF_IF_SPRITE }, { "Border", TF_IF_BORDER },
			   { "Centred across", TF_IF_HCENTRED }, { "Centred down", TF_IF_VCENTRED }, { "Filled", TF_IF_FILLED },
			   { "Right justified", TF_IF_RJUSTIFY }, { "Needs help", TF_IF_NEEDS_HELP }, { "Shaded", TF_IF_SHADED } };
const Flag windowFlags[] = { { "Moveable", TF_WF_MOVEABLE }, { "Back icon", TF_WF_BACK_ICON }, { "Close icon", TF_WF_CLOSE_ICON },
			     { "Title bar", TF_WF_TITLE_ICON }, { "Toggle size", TF_WF_TOGGLE_ICON },
			     { "Vertical scroll", TF_WF_VSCROLL_ICON }, { "Adjust size", TF_WF_ADJUST_ICON },
			     { "Horizontal scroll", TF_WF_HSCROLL_ICON }, { "Auto-redraw", TF_WF_AUTOREDRAW } };
constexpr int NFLAGS = 9;
const char *const iconLabels[FIELDS] = { "Name", "Text", "Validation", "Box", "Button type", "ESG", "Colours" };
const char *const windowLabels[FIELDS] = { "Window", "Title", "", "Extent", "Work button", "Minimum size", "" };
const char *const tools[] = { "Window", "Test", "Grid", "Add", "Delete", "Undo", "Redo", "Export" };
constexpr int NTOOLS = 8, TOOL_W = 150;

struct Tab {
	designer_t *d = nullptr;
	dm_t *m = nullptr;
	int32_t pane = 0;
	std::string path, title;
	int w = 0, h = 0;
	bool visible = false, grid = true;
	int32_t field[FIELDS];
	/* the fields' texts: indirected icons point at them through 32-bit
	 * words, so they are in application space (appspace.h), not the heap */
	char (*text)[256] = nullptr;
};
std::vector<Tab *> tabs;
int menuIcon = -1;
extern const studio_tabkind designKind;

uint32_t Rgb(const char *name, uint32_t otherwise) {
	const long c = studio_theme_colour(name);
	return c < 0 ? otherwise : static_cast<uint32_t>(c);
}

int Selected(const Tab &t) { return dm_selection_count(t.m) > 0 ? dm_selection_first(t.m) : -1; }

/* --- the properties, from the model and to it ------------------------------------ */

void Load(Tab &t) {
	tf_window_t *w = dm_window(t.m);
	const int icon = Selected(t);
	for (int k = 0; k < FIELDS; k++)
		t.text[k][0] = 0;
	if (w != nullptr && icon >= 0 && static_cast<uint32_t>(icon) < w->nicons) {
		const tf_icon_t &i = w->icons[icon];
		char name[DM_NAME_MAX + 1] = "";
		(void)dm_icon_name(t.m, static_cast<uint32_t>(icon), name);
		snprintf(t.text[0], 256, "%s", name);
		tf_icon_text(&i, t.text[1], 256);
		snprintf(t.text[2], 256, "%s", (i.flags & TF_IF_INDIRECTED) && (i.flags & TF_IF_TEXT) && i.valid != nullptr ? i.valid : "");
		snprintf(t.text[3], 256, "%d %d %d %d", i.box[0], i.box[1], i.box[2], i.box[3]);
		snprintf(t.text[4], 256, "%u", (i.flags & TF_IF_BUTTON_MASK) >> TF_IF_BUTTON_SHIFT);
		snprintf(t.text[5], 256, "%u", (i.flags & TF_IF_ESG_MASK) >> TF_IF_ESG_SHIFT);
		if (!(i.flags & TF_IF_FANCYFONT))
			snprintf(t.text[6], 256, "%u %u", (i.flags >> TF_IF_FCOL_SHIFT) & 15, (i.flags >> TF_IF_BCOL_SHIFT) & 15);
	} else if (w != nullptr) {
		char name[TF_NAME + 1] = "";
		tf_entry_name(&dm_file(t.m)->entries[dm_current(t.m)], name);
		snprintf(t.text[0], 256, "%s", name);
		tf_icon_text(&w->title, t.text[1], 256);
		snprintf(t.text[3], 256, "%d %d %d %d", w->extent[0], w->extent[1], w->extent[2], w->extent[3]);
		snprintf(t.text[4], 256, "%u", (w->work_flags & TF_IF_BUTTON_MASK) >> TF_IF_BUTTON_SHIFT);
		snprintf(t.text[5], 256, "%u %u", static_cast<unsigned>(w->min_width), static_cast<unsigned>(w->min_height));
	}
	if (t.pane != 0) {
		for (int k = 0; k < FIELDS; k++)
			if (t.field[k] >= 0) {
				const int32_t state[4] = { t.pane, t.field[k], 0, 0 };
				(void)_swix(Wimp_SetIconState, _IN(1), state);
			}
		wimp::ForceRedraw(t.pane, 0, -100000, PROP_W, -TOOL_H);
	}
}

void Refreshed(Tab &t) {
	const _kernel_oserror *e = designer_refresh(t.d);
	if (e != nullptr)
		studio_status(e->errmess);
	Load(t);
	studio_tab_changed(&t);
	if (t.pane != 0)
		wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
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

void Apply(Tab &t, int k) {
	tf_window_t *w = dm_window(t.m);
	const int sel = Selected(t);
	const char *v = t.text[k];
	int a[4] = {};
	dm_error_t e = DM_OK;
	if (w == nullptr)
		return;
	if (sel >= 0) {
		const uint32_t icon = static_cast<uint32_t>(sel);
		switch (k) {
		case 0: e = SetName(t, icon, v); break;
		case 1: e = dm_icon_set_text(t.m, icon, v); break;
		case 2: e = dm_icon_set_valid(t.m, icon, *v ? v : nullptr); break;
		case 3:
			if (sscanf(v, "%d %d %d %d", &a[0], &a[1], &a[2], &a[3]) == 4) {
				const int32_t box[4] = { a[0], a[1], a[2], a[3] };
				e = dm_icon_set_box(t.m, icon, box);
			} else
				e = DM_E_RANGE;
			break;
		case 4: e = dm_icon_set_button(t.m, icon, static_cast<unsigned>(atoi(v))); break;
		case 5: e = dm_icon_set_esg(t.m, icon, static_cast<unsigned>(atoi(v))); break;
		case 6:
			e = sscanf(v, "%d %d", &a[0], &a[1]) == 2 ? dm_icon_set_colours(t.m, icon, static_cast<unsigned>(a[0]),
											static_cast<unsigned>(a[1])) : DM_E_RANGE;
			break;
		default: break;
		}
	} else {
		switch (k) {
		case 0: e = dm_window_rename(t.m, v); break;
		case 1: e = dm_window_set_title(t.m, v); break;
		case 3:
			if (sscanf(v, "%d %d %d %d", &a[0], &a[1], &a[2], &a[3]) == 4) {
				const int32_t box[4] = { a[0], a[1], a[2], a[3] };
				e = dm_window_set_extent(t.m, box);
			} else
				e = DM_E_RANGE;
			break;
		case 4: e = dm_window_set_work_button(t.m, static_cast<unsigned>(atoi(v))); break;
		case 5:
			e = sscanf(v, "%d %d", &a[0], &a[1]) == 2 ? dm_window_set_min(t.m, static_cast<unsigned>(a[0]),
										      static_cast<unsigned>(a[1])) : DM_E_RANGE;
			break;
		default: break;
		}
	}
	Said(e);
	Refreshed(t);
}

void ToggleFlag(Tab &t, int k) {
	tf_window_t *w = dm_window(t.m);
	const int sel = Selected(t);
	if (w == nullptr || k < 0 || k >= NFLAGS)
		return;
	if (sel >= 0) {
		const uint32_t bit = iconFlags[k].bit, now = w->icons[sel].flags & bit;
		Said(dm_icon_set_flags(t.m, static_cast<uint32_t>(sel), bit, now ? 0 : bit));
	} else {
		const uint32_t bit = windowFlags[k].bit, now = w->flags & bit;
		Said(dm_window_set_flags(t.m, bit, now ? 0 : bit));
	}
	Refreshed(t);
}

/* --- the tools ------------------------------------------------------------------- */

void WindowChosen(void *p, int item) {
	Tab &t = *static_cast<Tab *>(p);
	tf_file_t *f = dm_file(t.m);
	if (item == 0) {
		char name[TF_NAME + 1];
		for (int n = 1; n < 100; n++) {
			snprintf(name, sizeof name, "window%d", n);
			if (tf_find(f, name) < 0)
				break;
		}
		Said(dm_window_new(t.m, name));
		Refreshed(t);
		return;
	}
	const _kernel_oserror *e = designer_show(t.d, item - 1);
	if (e != nullptr)
		studio_status(e->errmess);
	Load(t);
	wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
}

void AddChosen(void *p, int item) {
	Tab &t = *static_cast<Tab *>(p);
	uint32_t icon = 0;
	if (item < 0 || item >= DM_KIND_COUNT)
		return;
	Said(dm_add_icon(t.m, static_cast<dm_kind_t>(item), 32, -32, &icon));
	Refreshed(t);
}

void Export(Tab &t, bool basic) {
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

void Tool(Tab &t, int tool, int x, int y) {
	static std::vector<std::string> names;
	static const char *items[24];
	switch (tool) {
	case 0: {
		tf_file_t *f = dm_file(t.m);
		names.assign(1, f->nentries > 0 ? "New window|" : "New window");
		for (uint32_t i = 0; i < f->nentries && names.size() < 24; i++) {
			char name[TF_NAME + 1];
			tf_entry_name(&f->entries[i], name);
			names.push_back(std::string(static_cast<int>(i) == dm_current(t.m) ? ">" : "") + name);
		}
		for (size_t i = 0; i < names.size(); i++)
			items[i] = names[i].c_str();
		studio_menu("Window", items, static_cast<int>(names.size()), x, y, WindowChosen, &t);
		break;
	}
	case 1: {
		const _kernel_oserror *e = designer_set_test(t.d, !designer_testing(t.d));
		if (e != nullptr)
			studio_status(e->errmess);
		wimp::ForceRedraw(t.pane, 0, -TOOL_H, 8192, 0);
		break;
	}
	case 2:
		t.grid = !t.grid;
		designer_show_grid(t.d, t.grid);
		break;
	case 3:
		names.clear();
		for (int k = 0; k < DM_KIND_COUNT; k++)
			names.push_back(std::string(dm_kind_name(static_cast<dm_kind_t>(k))).substr(0, 12));
		for (size_t i = 0; i < names.size(); i++)
			items[i] = names[i].c_str();
		studio_menu("Add", items, static_cast<int>(names.size()), x, y, AddChosen, &t);
		break;
	case 4: Said(dm_delete(t.m)); Refreshed(t); break;
	case 5: Said(dm_undo(t.m)); Refreshed(t); break;
	case 6: Said(dm_redo(t.m)); Refreshed(t); break;
	case 7: {
		static const char *const kinds[] = { "C header", "BASIC" };
		studio_menu("Export", kinds, 2, x, y, ExportChosen, &t);
		break;
	}
	default: break;
	}
}

void IconMenuChosen(void *p, int item) {
	Tab &t = *static_cast<Tab *>(p);
	switch (item) {
	case 0: Said(dm_delete(t.m)); break;
	case 1: Said(dm_duplicate(t.m)); break;
	case 2: dm_select_all(t.m); break;
	case 3:
		if (menuIcon >= 0 && dm_icon_sprite_only(t.m, static_cast<uint32_t>(menuIcon)))
			Said(dm_icon_sprite_to_text(t.m, static_cast<uint32_t>(menuIcon)));
		break;
	case 4: Said(dm_align(t.m, DM_ALIGN_LEFT)); break;
	case 5: Said(dm_align(t.m, DM_ALIGN_TOP)); break;
	case 6: Said(dm_same_size(t.m, true, true)); break;
	default: break;
	}
	Refreshed(t);
}

/* --- what the Designer tells us -------------------------------------------------- */

void OnSelection(void *p) { Load(*static_cast<Tab *>(p)); }
void OnChanged(void *p) {
	Load(*static_cast<Tab *>(p));
	studio_tab_changed(p);
}
void OnProperties(void *p, int) {
	Tab &t = *static_cast<Tab *>(p);
	Load(t);
	if (t.field[0] >= 0)
		(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(t.pane), static_cast<long>(t.field[0]), 0L, 0L, -1L,
			    static_cast<long>(strlen(t.text[0])));
}
void OnMenu(void *p, int x, int y, int icon) {
	Tab &t = *static_cast<Tab *>(p);
	static std::string nameable;
	static const char *items[7] = { "Delete", "Duplicate", "Select all|", "", "Align left", "Align top", "Same size" };
	menuIcon = icon;
	nameable = icon >= 0 && dm_icon_sprite_only(t.m, static_cast<uint32_t>(icon)) ? "Nameable|" : "-Nameable|";
	items[3] = nameable.c_str();
	studio_menu("Icon", items, 7, x, y, IconMenuChosen, &t);
}
const designer_callbacks_t callbacks = { OnSelection, OnChanged, OnProperties, OnMenu };

/* --- the tab --------------------------------------------------------------------- */

bool Claims(const char *path, int filetype) {
	return filetype == 0xFEC;
}

void *Open(const char *path, int32_t *window) {
	static char valid[] = "Pptr_write";
	const _kernel_oserror *e = nullptr;
	auto t = std::make_unique<Tab>();
	t->path = path;
	t->d = designer_open(path, &callbacks, t.get(), &e);
	if (t->d == nullptr) {
		studio_status(e != nullptr ? e->errmess : "The Templates file could not be read");
		return nullptr;
	}
	t->m = designer_model(t->d);
	t->text = static_cast<char (*)[256]>(appspace_calloc(FIELDS, 256));
	t->pane = t->text != nullptr ? wimp::Create(wimp::WF_NEW, 3, 8192, 8192, 255) : 0;
	if (t->pane == 0) {
		designer_close(t->d);
		appspace_free(t->text);
		return nullptr;
	}
	for (int k = 0; k < FIELDS; k++) {
		struct { int32_t window, x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic = {};
		long handle = -1;
		ic.window = t->pane;
		ic.x0 = LABEL_W;
		ic.x1 = PROP_W - 16;
		ic.y1 = -(TOOL_H + 12 + k * FIELD_H);
		ic.y0 = ic.y1 - (FIELD_H - 8);
		ic.flags = 0x1u | 0x4u | 0x10u | 0x20u | 0x100u | (15u << 12) | (7u << 24);
		ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(t->text[k]));
		ic.data[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(valid));
		ic.data[2] = 256;
		t->text[k][0] = 0;
		t->field[k] = _swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), 0L, &ic, &handle) == nullptr ? static_cast<int32_t>(handle) : -1;
	}
	if (dm_file(t->m)->nentries > 0 && dm_current(t->m) < 0)
		(void)designer_show(t->d, 0);
	*window = t->pane;
	tabs.push_back(t.get());
	Load(*t);
	return t.release();
}

void Close(void *instance) {
	Tab *t = static_cast<Tab *>(instance);
	tabs.erase(std::remove(tabs.begin(), tabs.end(), t), tabs.end());
	designer_close(t->d);
	if (t->pane != 0)
		(void)_swix(Wimp_DeleteWindow, _IN(1), &t->pane);
	appspace_free(t->text);
	delete t;
}

bool Owns(void *instance, int32_t w) {
	const Tab &t = *static_cast<Tab *>(instance);
	return w != 0 && (w == t.pane || w == static_cast<int32_t>(designer_window(t.d)));
}

void Draw(Tab &t, int32_t *b) {
	const uint32_t back = Rgb("panel", 0xFFFFFF), fore = Rgb("paneltext", 0), accent = Rgb("accent", 0),
		       desk = Rgb("background", 0xE0E0E0), border = Rgb("border", 0x808080);
	tf_window_t *w = dm_window(t.m);
	const int sel = Selected(t);
	mono::Redraw(t.pane, b, [&](int ox, int oy, int cx0, int cy0, int cx1, int cy1) {
		wimp::Fill(cx0, cy0, cx1, cy1, desk);
		/* the tools */
		wimp::Fill(cx0, oy - TOOL_H, cx1, oy, back);
		wimp::Fill(cx0, oy - TOOL_H, cx1, oy - TOOL_H + 2, border);
		for (int k = 0; k < NTOOLS; k++) {
			std::string name = tools[k];
			if (k == 0 && w != nullptr) {
				char entry[TF_NAME + 1];
				tf_entry_name(&dm_file(t.m)->entries[dm_current(t.m)], entry);
				name = entry;
			} else if (k == 1)
				name = designer_testing(t.d) ? "Design" : "Test";
			const bool off = (k == 5 && !dm_can_undo(t.m)) || (k == 6 && !dm_can_redo(t.m)) || (k == 4 && sel < 0);
			wimp::Text(ox + 16 + k * TOOL_W, oy - TOOL_H / 2, wimp::Fit(name, TOOL_W - 16).c_str(),
				   off ? border : k == 0 ? accent : fore, back);
		}
		/* the properties */
		wimp::Fill(ox, cy0, ox + PROP_W, oy - TOOL_H, back);
		wimp::Fill(ox + PROP_W - 2, cy0, ox + PROP_W, oy - TOOL_H, border);
		if (w == nullptr) {
			wimp::Text(ox + 16, oy - TOOL_H - 40, "No window: Window makes one", fore, back);
			return;
		}
		const char *const *labels = sel >= 0 ? iconLabels : windowLabels;
		for (int k = 0; k < FIELDS; k++)
			wimp::Text(ox + 16, oy - (TOOL_H + 12 + k * FIELD_H) - (FIELD_H - 8) / 2, labels[k], fore, back);
		const int top = oy - (TOOL_H + 24 + FIELDS * FIELD_H);
		char head[48];
		if (sel >= 0)
			snprintf(head, sizeof head, "Icon %d%s", sel, dm_selection_count(t.m) > 1 ? " and others" : "");
		else
			snprintf(head, sizeof head, "The window (%u icons)", static_cast<unsigned>(w->nicons));
		wimp::Text(ox + 16, top - FLAG_H / 2, head, accent, back);
		for (int k = 0; k < NFLAGS; k++) {
			const int y1 = top - (k + 1) * FLAG_H, mid = y1 - FLAG_H / 2;
			const bool on = sel >= 0 ? (w->icons[sel].flags & iconFlags[k].bit) != 0 : (w->flags & windowFlags[k].bit) != 0;
			wimp::Fill(ox + 16, mid - 14, ox + 44, mid + 14, fore);
			wimp::Fill(ox + 20, mid - 10, ox + 40, mid + 10, back);
			if (on)
				wimp::Fill(ox + 24, mid - 6, ox + 36, mid + 6, accent);
			wimp::Text(ox + 60, mid, sel >= 0 ? iconFlags[k].name : windowFlags[k].name, fore, back);
		}
	});
}

bool Event(void *instance, int reason, int32_t *b) {
	Tab &t = *static_cast<Tab *>(instance);
	const int32_t win = reason == 6 ? b[3] : b[0];
	if (win != t.pane || (reason != 1 && reason != 6 && reason != 8)) {
		if (designer_event(t.d, reason, b))
			return true;
		if (reason == 8) {
			/* a key the Designer has no use for: a command's, or the next task's */
			const Command *c = b[6] >= 0x180 ? CommandForKey(b[6]) : nullptr;
			if (c != nullptr)
				c->run();
			else
				(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
			return true;
		}
		return false;
	}
	switch (reason) {
	case 1:
		Draw(t, b);
		return true;
	case 6: {
		wimp::State s {};
		if (!wimp::GetState(t.pane, s) || b[4] >= 0)
			return true;                    /* a field: the Wimp puts the caret in it */
		const int x = b[0] - (s.x0 - s.sx), y = (s.y1 - s.sy) - b[1];
		if (y < TOOL_H) {
			if (x >= 16 && (x - 16) / TOOL_W < NTOOLS && !(b[2] & 2))
				Tool(t, (x - 16) / TOOL_W, b[0], b[1]);
			return true;
		}
		const int flagsTop = TOOL_H + 24 + FIELDS * FIELD_H + FLAG_H;
		if (x < PROP_W && y >= flagsTop && !(b[2] & 2))
			ToggleFlag(t, (y - flagsTop) / FLAG_H);
		return true;
	}
	case 8: {
		const int code = b[6];
		if (code == 13) {
			for (int k = 0; k < FIELDS; k++)
				if (t.field[k] == b[1])
					Apply(t, k);
			return true;
		}
		if (code == 27) {
			Load(t);
			return true;
		}
		const Command *c = code >= 0x180 ? CommandForKey(code) : nullptr;
		if (c != nullptr)
			c->run();
		else
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return true;
	}
	default:
		return false;
	}
}

void Shown(void *instance, bool visible, int w, int h) {
	Tab &t = *static_cast<Tab *>(instance);
	t.visible = visible;
	t.w = w;
	t.h = h;
	if (visible) {
		/* room above the surface for the window's own title bar */
		const _kernel_oserror *e = designer_attach(t.d, t.pane, PROP_W + 48, TOOL_H + 96);
		if (e != nullptr)
			studio_status(e->errmess);
	} else
		designer_detach(t.d);
}

void ThemeChanged(void *instance) {
	Tab &t = *static_cast<Tab *>(instance);
	wimp::ForceRedraw(t.pane, 0, -100000, 8192, 0);
	(void)designer_refresh(t.d);
}

bool Modified(void *instance) { return dm_modified(static_cast<Tab *>(instance)->m); }

bool Save(void *instance) {
	Tab &t = *static_cast<Tab *>(instance);
	const _kernel_oserror *e = designer_save(t.d, t.path.c_str());
	if (e != nullptr) {
		studio_status((std::string("Not saved: ") + e->errmess).c_str());
		return false;
	}
	studio_status(("Saved " + t.path).c_str());
	studio_tab_changed(&t);
	return true;
}

const studio_tabkind designKind = { "Design", Claims, Open, Close, Owns, Event, nullptr, Shown, ThemeChanged, nullptr, Modified,
				    Save, nullptr, nullptr, nullptr };

bool WantsNull() {
	for (const Tab *t : tabs)
		if (t->visible && designer_wants_null(t->d))
			return true;
	return false;
}

void Null(int32_t *block) {
	for (Tab *t : tabs)
		if (t->visible && designer_wants_null(t->d))
			(void)designer_event(t->d, 0, block);
}

}

extern "C" void studio_part_design_init(void) {
	studio_tabkind_register(&designKind);
	studio_null_register(WantsNull, Null);
}

/* For the tests: the first open tab's model and a property typed and set
 * (as the field's text and Return). */
extern "C" dm_t *studio_design_model(void) { return tabs.empty() ? nullptr : tabs[0]->m; }
extern "C" void studio_design_set(int field, const char *text) {
	if (tabs.empty() || field < 0 || field >= FIELDS)
		return;
	snprintf(tabs[0]->text[field], 256, "%s", text);
	int32_t b[8] = { tabs[0]->pane, tabs[0]->field[field], 0, 0, 0, 0, 13, 0 };
	(void)Event(tabs[0], 8, b);
}
