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

/* commands.cxx: every command by name (the palette lists them) and the
 * keys.  The default keys are RISC OS Edit's (Doc.Plans.DevTools 9.1 Q5),
 * from RISC_OSLib rlib c.txtedit: F2 load, F3 save, F4 find, Ctrl-F4
 * indent the selection, F5 go to line, F8 undo, F9 redo, Ctrl-F2 close,
 * Ctrl-S swap case, Ctrl-X C V and Ctrl-Z clear the selection; what Edit
 * has no key for has one of ours on a key Edit leaves alone (Q7).  The
 * other set, "Modern", is what editors on other systems use.  The cursor
 * keys' own differences are frame.cxx's ApplyKeymap.
 *
 * Key codes are the Wimp's: F1 to F9 &181 to &189, F10 and F11 &1CA and
 * &1CB, Tab &18A, with &10 added for Shift and &20 for Ctrl; Ctrl and a
 * letter is 1 to 26. */

#include "studio.h"

namespace {

constexpr int SH = 0x10, CT = 0x20;
constexpr int F1 = 0x181, F2 = 0x182, F3 = 0x183, F4 = 0x184, F5 = 0x185, F6 = 0x186, F7 = 0x187, F8 = 0x188,
	      F9 = 0x189, F10 = 0x1CA, F11 = 0x1CB, TAB = 0x18A;
constexpr int Ctrl(char c) { return c - 'A' + 1; }

#define DO(id) [] { frame::Do(id); }

std::vector<Command> table = {
	{ "file.new", "New file", DO("file.new"), 0, Ctrl('N') },
	/* F2 is "Load named document" (SG p70; Edit's "Name of new file:"):
	 * a key only, on no menu and no toolbar, as in Edit */
	{ "file.open", "Name of new file: type a file's or a folder's name", DO("file.open"), F2, Ctrl('O') },
	/* F3 is the save box, RISC OS's one way to save; there is no "Save
	 * as" (Doc.Plans.DevTools 12.4) */
	{ "file.save", "Save: the save box", DO("file.save"), F3, 0 },
	{ "file.savenow", "Save with the name it has", DO("file.savenow"), 0, Ctrl('S') },
	{ "file.saveall", "Save all", DO("file.saveall"), CT + F3, CT + F3 },
	{ "file.close", "Close tab", DO("file.close"), CT + F2, Ctrl('W') },
	{ "file.revert", "Revert to the saved file", DO("file.revert"), 0, 0 },
	{ "find.open", "Find and replace", DO("find.open"), F4, Ctrl('F') },
	{ "find.next", "Find next", DO("find.next"), F7, F3 },
	{ "find.previous", "Find previous", DO("find.previous"), SH + F7, SH + F3 },
	{ "find.replaceall", "Replace all", DO("find.replaceall"), 0, 0 },
	{ "go.line", "Go to line...", DO("go.line"), F5, Ctrl('G') },
	{ "palette.commands", "Command palette", DO("palette.commands"), F10, F10 },
	{ "palette.files", "Quick open: go to a file in the folder...", DO("palette.files"), SH + F2, Ctrl('P') },
	{ "edit.undo", "Undo", DO("edit.undo"), F8, Ctrl('Z') },
	{ "edit.redo", "Redo", DO("edit.redo"), F9, Ctrl('Y') },
	{ "edit.cut", "Cut", DO("edit.cut"), Ctrl('X'), Ctrl('X') },
	{ "edit.copy", "Copy", DO("edit.copy"), Ctrl('C'), Ctrl('C') },
	{ "edit.paste", "Paste", DO("edit.paste"), Ctrl('V'), Ctrl('V') },
	{ "edit.selectall", "Select all", DO("edit.selectall"), Ctrl('A'), Ctrl('A') },
	{ "edit.clearselection", "Clear the selection", DO("edit.clearselection"), Ctrl('Z'), 0 },
	{ "edit.swapcase", "Swap case", DO("edit.swapcase"), Ctrl('S'), 0 },
	{ "edit.upper", "Upper case", DO("edit.upper"), 0, 0 },
	{ "edit.lower", "Lower case", DO("edit.lower"), 0, 0 },
	{ "edit.indent", "Indent the selection", DO("edit.indent"), CT + F4, 0 },
	{ "edit.outdent", "Outdent the selection", DO("edit.outdent"), SH + CT + F4, 0 },
	{ "edit.comment", "Comment or uncomment lines", DO("edit.comment"), CT + F7, CT + F7 },
	{ "edit.duplicate", "Duplicate the line or selection", DO("edit.duplicate"), Ctrl('D'), 0 },
	{ "edit.deleteline", "Delete line", DO("edit.deleteline"), 0, 0 },
	{ "edit.lineup", "Move lines up", DO("edit.lineup"), 0, 0 },
	{ "edit.linedown", "Move lines down", DO("edit.linedown"), 0, 0 },
	{ "edit.complete", "Complete the word", DO("edit.complete"), CT + F1, CT + F1 },
	{ "select.next", "Add a cursor at the next occurrence", DO("select.next"), F6, Ctrl('D') },
	{ "select.all", "Cursors at every occurrence", DO("select.all"), CT + F6, CT + F6 },
	{ "cursor.above", "Add a cursor above", DO("cursor.above"), 0, 0 },
	{ "cursor.below", "Add a cursor below", DO("cursor.below"), 0, 0 },
	{ "bookmark.toggle", "Bookmark: set or clear on this line", DO("bookmark.toggle"), SH + F9, SH + F9 },
	{ "bookmark.next", "Bookmark: next", DO("bookmark.next"), SH + F8, SH + F8 },
	{ "bookmark.previous", "Bookmark: previous", DO("bookmark.previous"), SH + CT + F8, SH + CT + F8 },
	{ "bookmark.clear", "Bookmark: clear all", DO("bookmark.clear"), 0, 0 },
	{ "fold.toggle", "Fold or unfold here", DO("fold.toggle"), 0, 0 },
	{ "fold.all", "Fold everything", DO("fold.all"), 0, 0 },
	{ "fold.none", "Unfold everything", DO("fold.none"), 0, 0 },
	{ "view.sidebar", "Show or hide the folder list", DO("view.sidebar"), F11, Ctrl('B') },
	{ "view.toolbar", "Show or hide the toolbar", DO("view.toolbar"), 0, 0 },
	{ "view.minimap", "Show or hide the minimap", DO("view.minimap"), 0, 0 },
	{ "view.wrap", "Word wrap on or off", DO("view.wrap"), 0, 0 },
	{ "view.whitespace", "Show or hide spaces and tabs", DO("view.whitespace"), 0, 0 },
	{ "view.brackets", "Brackets in colours by depth, or not", DO("view.brackets"), 0, 0 },
	{ "view.context", "Show or hide the enclosing block in the path above the text", DO("view.context"), 0, 0 },
	{ "view.linenumbers", "Show or hide line numbers", DO("view.linenumbers"), 0, 0 },
	{ "view.splitright", "Split: two views side by side", DO("view.splitright"), 0, 0 },
	{ "view.splitdown", "Split: two views, one above the other", DO("view.splitdown"), 0, 0 },
	{ "view.unsplit", "Split: back to one view", DO("view.unsplit"), 0, 0 },
	{ "view.otherpane", "Split: go to the other view", DO("view.otherpane"), SH + F10, SH + F10 },
	{ "view.nexttab", "Next tab", DO("view.nexttab"), CT + TAB, CT + TAB },
	{ "view.prevtab", "Previous tab", DO("view.prevtab"), SH + CT + TAB, SH + CT + TAB },
	{ "view.zoomin", "Zoom in", DO("view.zoomin"), 0, 0 },
	{ "view.zoomout", "Zoom out", DO("view.zoomout"), 0, 0 },
	{ "eol.lf", "Line endings: LF", DO("eol.lf"), 0, 0 },
	{ "eol.crlf", "Line endings: CRLF", DO("eol.crlf"), 0, 0 },
	{ "eol.cr", "Line endings: CR", DO("eol.cr"), 0, 0 },
	{ "indent.tabs", "Indent with tabs", DO("indent.tabs"), 0, 0 },
	{ "indent.spaces", "Indent with spaces", DO("indent.spaces"), 0, 0 },
	{ "theme.", "Theme: follow the desktop", DO("theme."), 0, 0 },
	{ "theme.Light", "Theme: Light", DO("theme.Light"), 0, 0 },
	{ "theme.Dark", "Theme: Dark", DO("theme.Dark"), 0, 0 },
	{ "theme.Contrast", "Theme: High contrast", DO("theme.Contrast"), 0, 0 },
	{ "app.choices", "Choices...", DO("app.choices"), 0, 0 },
	{ "app.speed", "Speed test (report in <Wimp$ScrapDir>.StudioSpeed)", DO("app.speed"), 0, 0 },
	{ "app.quit", "Quit", DO("app.quit"), 0, 0 },
};

}

std::vector<Command> &Commands() {
	return table;
}

const Command *CommandForKey(int code) {
	if (code <= 0 || code == 8 || code == 9 || code == 13 || code == 27)
		return nullptr;
	const bool modern = settings.keymap == "Modern";
	for (const Command &c : table)
		if ((modern ? c.modernKey : c.editKey) == code)
			return &c;
	return nullptr;
}

bool RunCommand(const char *id) {
	for (const Command &c : table)
		if (strcmp(c.id, id) == 0) {
			c.run();
			return true;
		}
	return false;
}

std::string KeyName(int code) {
	char out[32];
	if (code >= 1 && code <= 26) {
		snprintf(out, sizeof out, "Ctrl-%c", 'A' + code - 1);
		return out;
	}
	if (code < 0x180)
		return std::string();
	const int base = code & ~0x30;
	const char *mods = (code & 0x30) == 0x30 ? "Shift-Ctrl-" : (code & 0x20) ? "Ctrl-" : (code & 0x10) ? "Shift-" : "";
	if (base >= 0x181 && base <= 0x189)
		snprintf(out, sizeof out, "%sF%d", mods, base - 0x180);
	else if (base >= 0x1CA && base <= 0x1CC)
		snprintf(out, sizeof out, "%sF%d", mods, base - 0x1CA + 10);
	else if (base == 0x18A)
		snprintf(out, sizeof out, "%sTab", mods);
	else
		snprintf(out, sizeof out, "&%X", static_cast<unsigned>(code));
	return out;
}
