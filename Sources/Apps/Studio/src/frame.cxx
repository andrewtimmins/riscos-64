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

/* frame.cxx: !Studio's window.
 *
 * The frame is one Wimp window which paints its own tab bar, status bar,
 * find bar and panel strip; everything else is a window nested in it
 * (Wimp_OpenWindow with "TASK"), placed by Layout() whenever the frame is
 * opened: the sidebar's tree; one or two panes, each an editor view (a
 * Scintilla view, Sources.Lib.Scintilla riscos64) with its minimap (a
 * second view of the same document in a 2 point font); the find and
 * replace fields and the palette's field, which are one-line Scintilla
 * views, so that they edit, select and paste as the editor does; the
 * palette's list; a part's panel or tab (parts/).
 *
 * Tabs are documents (Scintilla's, shared between the panes: the same
 * file can be in both), or a part's tab kind. */

#include "studio.h"
#include "wimp.h"
#include "project.h"
#include "buildplan.h"
#include "../parts/panel.h"
#include "../parts/tabkind.h"

extern "C" {
#include "osthread.h"
}

using namespace Scintilla;

namespace {

constexpr int TOOL_H = toolbar::H, TAB_H = 56, STATUS_H = 44, FIND_H = 64, MINIMAP_W = 200, ROW_H = 44, GAP = 4, SIDE_EDGE = 2, SIDE_HEAD = 56, SIDE_INDENT = 28, STRIP_H = 44,
	      PAL_ROWS = 12, PAL_W = 1040, INPUT_H = 48, PAL_EDGE = 2, SIDE_SCROLL = wimp::BAR_W;
constexpr long LARGE_FILE = 4L << 20;
constexpr int MARK_KINDS = STUDIO_MARK_CURRENT_LINE;
bool (*marginClick)(const char *path, int line) = nullptr;     /* studio_margin_click */
constexpr int MARK_BOOKMARK = 1, MARK_PART = 10, INDIC_FIND = 8, INDIC_PART = 9, INDIC_BRACKET = 10, BRACKET_COLOURS = 3;

/* Places in the frame: OS units from its top left, y down. */
struct Rect {
	int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	bool Has(int x, int y) const noexcept { return x >= x0 && x < x1 && y >= y0 && y < y1; }
	int W() const noexcept { return x1 - x0; }
	int H() const noexcept { return y1 - y0; }
};

struct Doc {
	std::string path, title;
	void *sdoc = nullptr;
	const Language *lang = nullptr;
	int filetype = 0xFFF;
	bool dirty = false, large = false, lexed = false, latin1 = false;
	sptr_t caret = 0, anchor = 0, first = 0;
	const studio_tabkind *kind = nullptr;
	void *instance = nullptr;
	int32_t kindWindow = 0;
};

struct Pane {
	int32_t win = 0, mapWin = 0;
	std::unique_ptr<View> view, map;
	Doc *doc = nullptr;
	Rect rect, edit, mini;
	bool mapOpen = false;
};

struct Input {
	int32_t win = 0;
	std::unique_ptr<View> view;
	Rect rect;
	bool open = false;
};

struct SideRow {
	DirEntry e;
	std::string path;
	int depth = 0;
};

struct PanelSlot {
	const studio_panel *panel;
	int32_t win;
	int badge;
	bool open;
};

struct Mark {
	std::string owner, path, text;
	int line, kind;
};

enum PalMode { PAL_NONE, PAL_COMMANDS, PAL_FILES, PAL_LINE, PAL_OPEN, PAL_NEWDIR };

struct PalItem {
	std::string text, detail;
	int index;
	int score;
};

int32_t frameWin = 0, sideWin = 0, palListWin = 0, findWin = 0;
int findCount = -1;                             /* the matches marked, or -1 with nothing to find */
wimp::State fs {};
std::vector<std::unique_ptr<Doc>> docs;
Pane panes[2];
int nPanes = 1, active = 0;
bool splitDown = false;
Theme theme;
Input findIn, replIn, palIn;
bool findOpen = false, fCase = false, fWord = false, fRegex = false, fSel = false;
PalMode palMode = PAL_NONE;
std::vector<PalItem> palItems;
int palSel = 0, palTop = 0;
std::vector<std::string> folderFiles;
bool folderScanned = false;
std::string folder;
std::set<std::string> openDirs;
std::vector<SideRow> sideRows;
std::vector<PanelSlot> panels;
int panelFront = -1, panelH = 420;
bool panelOpen = false;
std::vector<const studio_tabkind *> tabKinds;
std::vector<const studio_completion *> completions;
std::vector<Mark> marks;
std::string statusText, statusRight;
bool dirtyStatus = true, dirtyTabs = true, dirtyMap = true, inLayout = false;
bool dirtyContext = true;                       /* the brackets' colours and the enclosing block */
std::string contextText;                        /* the line that opens the block the top line is in */
long contextLine = -1;
Rect rTool, rTabs, rStatus, rFind, rStrip, rPanel, rSide, rEditors, rAct, rBread, rSideHead;
/* The activity strip down the left edge chooses what the side shows: the
 * folder list (-1) or one of the panels that live there (Search, Git),
 * by its place in panels (Doc.Plans.DevTools 13). */
constexpr int ACT_W = 72, BREAD_H = 40;
int sideMode = -1;
int hoverTab = -1;
struct StatusSeg {
	std::string text, command;
	Rect r;
};
std::vector<StatusSeg> statusSegs;
/* What the parts show at the left of the status bar (git's branch). */
struct StatusItem {
	std::string owner, text, command;
};
std::vector<StatusItem> statusItems;
int tabScroll = 0;
bool pointerIn = false;
std::vector<int> toolStates;

/* The frame's toolbar (Doc.Plans.DevTools 11): what each button runs is a
 * command, so the palette and the keys do the same thing. */
const toolbar::Button mainTools[] = {
	{ "new", "file.new", "New file. A new, empty tab", false },
	/* no Open: RISC OS has none (Doc.Plans.DevTools 12.2, 12.8) */
	{ "save", "file.savenow", "Save. A file that has a name is saved; one that has none gets the save box, to drag to a directory display", false },
	{ "undo", "edit.undo", "Undo", true },
	{ "redo", "edit.redo", "Redo", false },
	{ "find", "find.open", "Find and replace", true },
	{ "build", "build.build", "Build. Runs make in the folder; what goes wrong is listed in Problems", true },
	{ "run", "build.run", "Run. Builds the program and runs it (make run)", false },
	{ "debug", "debug.start", "Debug. Builds the program for debugging and starts it under the debugger, stopped at main (Ctrl-F5)", false },
	{ "nexterr", "problem.next", "Next problem. Goes to the next error or warning of the build", false },
	{ "sidebar", "view.sidebar", "Folder list. Shows or hides the list of the folder's files", true },
	{ "terminal", "view.terminal", "Terminal. Shows or hides the panels under the editor", false },
	{ "split", "view.split", "Split. Two views side by side, or back to one", false },
};
constexpr int MAIN_TOOLS = static_cast<int>(sizeof mainTools / sizeof mainTools[0]);

std::string ToolHelp(int i) {
	std::string help = mainTools[i].help;
	/* Build and Run say what they will do here, or why they cannot (buildplan.cxx) */
	if (strcmp(mainTools[i].command, "build.build") == 0) {
		const buildplan::Plan &plan = buildplan::Current();
		help = plan.build ? "Build. " + plan.summary + "; what goes wrong is listed in Problems" : "Build: " + plan.buildWhy;
		if (!plan.build)
			return help;
	} else if (strcmp(mainTools[i].command, "build.run") == 0) {
		const buildplan::Plan &plan = buildplan::Current();
		if (!plan.run)
			return "Run: " + plan.runWhy;
		help = plan.runKind == buildplan::R_BASIC || plan.runKind == buildplan::R_OBEY ? "Run. Runs the file in a Terminal tab"
		     : plan.build ? "Run. Builds, then runs what was made" : "Run. Runs it";
	}
	for (const Command &c : Commands())
		if (strcmp(c.id, mainTools[i].command) == 0) {
			const int key = settings.keymap == "Modern" ? c.modernKey : c.editKey;
			if (key != 0) {
				const size_t stop = help.find(". ");
				const std::string k = " (" + KeyName(key) + ")";
				if (stop == std::string::npos)
					help += k;
				else
					help.insert(stop, k);
			}
		}
	return help;
}

struct Wake {
	void (*fn)(void *);
	void *data;
};
/* A ring, not a vector: studio_wake is called on worker threads, which
 * may not call malloc (osthread.h). */
osmutex_t wakeLock = OSMUTEX_INIT;
constexpr unsigned WAKES = 64;
Wake wakeRing[WAKES];
unsigned wakeHead = 0, wakeCount = 0;

/* What the parts have asked for beyond panels and tabs (studio_parts.h). */
struct FileState {
	std::string owner, path, letter;
	int kind;
};
std::vector<FileState> fileStates;
std::vector<void (*)(int, const char *)> watchers;
struct PollBit {
	uint32_t bit;
	void (*fn)(void);
};
std::vector<PollBit> pollBits;
struct NullHook {
	bool (*wants)(void);
	void (*null)(int32_t *);
};
std::vector<NullHook> nullHooks;
std::vector<void (*)()> tickHooks;
void (*menuChosen)(void *, int) = nullptr;
void *menuData = nullptr;

void Watch(int what, const std::string &path) {
	for (auto fn : watchers)
		fn(what, path.c_str());
}

int Bgr(uint32_t rgb) noexcept {
	return static_cast<int>(((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF));
}

sptr_t Rgba(uint32_t rgb) noexcept {
	return static_cast<sptr_t>(static_cast<uint32_t>(Bgr(rgb)) | 0xFF000000u);
}

Pane &Act() noexcept { return panes[active]; }

/* --- the theme and the settings on a view ---------------------------------------- */

void LoadTheme() {
	std::string name = settings.theme;
	theme = Theme();
	if (name.empty()) {
		/* follow the desktop (Wimp_ReadSysInfo 64, this Wimp's own:
		 * Doc.Interface.Desktop, "The theme"): bit 0 the Modern look,
		 * bit 1 dark, bit 3 high contrast */
		long flags = 1;
		if (_swix(Wimp_ReadSysInfo, _IN(0) | _OUT(0), 64L, &flags) != nullptr)
			flags = 1;
		name = (flags & 8) ? "Contrast" : (flags & 2) ? "Dark" : (flags & 1) ? "Light" : "Classic";
	}
	std::string text;
	if (FileRead("Choices:Studio.Themes." + name, text, nullptr) ||
	    FileRead(studioDir + ".Themes." + name, text, nullptr)) {
		int bad = 0;
		Theme t;
		if (ThemeParse(t, text, &bad))
			theme = t;
		else
			frame::Status("Theme " + name + ": line " + std::to_string(bad) + " is not understood");
	}
}

/* The row that is chosen in a list that floats over the text (the
 * palette's, the completions'): on a light page the accent with the
 * page's colour on it; on a dark one that would glare, so the list's
 * quieter selection, as the folder list has. */
uint32_t ChosenBack() noexcept { return theme.dark ? theme.col[C_SIDEBARSEL] : theme.col[C_ACCENT]; }
uint32_t ChosenInk() noexcept { return theme.dark ? theme.col[C_TABACTIVETEXT] : theme.col[C_BACK]; }

void StyleSet(View &v, int style, const TokStyle &t) {
	v.Send(SCI_STYLESETFORE, static_cast<uptr_t>(style), Bgr(t.fg));
	v.Send(SCI_STYLESETBOLD, static_cast<uptr_t>(style), t.bold);
	v.Send(SCI_STYLESETITALIC, static_cast<uptr_t>(style), t.italic);
}

/* The theme, the font and the language's colours on a view. */
void ApplyStyle(View &v, const Doc *doc, bool minimap) {
	const Language *lang = doc ? doc->lang : nullptr;
	v.Send(SCI_STYLESETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(settings.font.c_str()));
	v.Send(SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, minimap ? 200 : settings.fontSize * 100);
	v.Send(SCI_STYLESETFORE, STYLE_DEFAULT, Bgr(theme.tok[T_DEFAULT].fg));
	v.Send(SCI_STYLESETBACK, STYLE_DEFAULT, Bgr(theme.col[C_BACK]));
	v.Send(SCI_STYLESETBOLD, STYLE_DEFAULT, 0);
	v.Send(SCI_STYLESETITALIC, STYLE_DEFAULT, 0);
	v.Send(SCI_STYLECLEARALL);
	std::array<TokStyle, T_COUNT> tok;
	for (int i = 0; i < T_COUNT; i++)
		tok[static_cast<size_t>(i)] = theme.tok[i];
	if (lang != nullptr) {
		std::string key = lang->name;
		for (char &c : key)
			if (c >= 'A' && c <= 'Z')
				c = static_cast<char>(c + 32);
		auto over = theme.lang.find(key);
		if (over != theme.lang.end())
			for (size_t i = 0; i < T_COUNT; i++)
				if (over->second[i].set)
					tok[i] = over->second[i];
	}
	if (lang != nullptr && doc != nullptr && !doc->large) {
		const int named = static_cast<int>(v.Send(SCI_GETNAMEDSTYLES));
		for (int style = 0; style < 128; style++) {
			if (style >= STYLE_DEFAULT && style <= STYLE_LASTPREDEFINED)
				continue;
			char tags[256] = "";
			if (style < named && v.Send(SCI_TAGSOFSTYLE, static_cast<uptr_t>(style), 0) < static_cast<sptr_t>(sizeof tags))
				v.Send(SCI_TAGSOFSTYLE, static_cast<uptr_t>(style), reinterpret_cast<sptr_t>(tags));
			const Tok t = TokOfStyle(lang, style, tags);
			if (t != T_DEFAULT)
				StyleSet(v, style, tok[t]);
		}
	}
	v.Send(SCI_STYLESETFORE, STYLE_LINENUMBER, Bgr(theme.col[C_LINENUMBERS]));
	v.Send(SCI_STYLESETBACK, STYLE_LINENUMBER, Bgr(theme.col[C_MARGIN]));
	v.Send(SCI_STYLESETFORE, STYLE_BRACELIGHT, Bgr(theme.tok[T_DEFAULT].fg));
	v.Send(SCI_STYLESETBACK, STYLE_BRACELIGHT, Bgr(theme.col[C_BRACE]));
	v.Send(SCI_STYLESETFORE, STYLE_BRACEBAD, Bgr(theme.tok[T_ERROR].fg));
	v.Send(SCI_STYLESETFORE, STYLE_INDENTGUIDE, Bgr(theme.col[C_GUIDE]));
	v.Send(SCI_STYLESETFORE, STYLE_CALLTIP, Bgr(theme.col[C_PANELTEXT]));
	v.Send(SCI_STYLESETBACK, STYLE_CALLTIP, Bgr(theme.col[C_PANEL]));
	v.Send(SCI_SETSELECTIONLAYER, SC_LAYER_BASE);
	/* the minimap's selection is the part of the text on the screen */
	const sptr_t selection = Rgba(theme.col[minimap ? C_MINIMAP : C_SELECTION]);
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, selection);
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, selection);
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, selection);
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, Rgba(theme.col[C_CARET]));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_ADDITIONAL, Rgba(theme.col[C_CARET]));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST, Rgba(theme.col[C_PANELTEXT]));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK, Rgba(theme.col[C_PANEL]));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED, Rgba(ChosenInk()));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED_BACK, Rgba(ChosenBack()));
	v.Send(SCI_SETCARETLINELAYER, SC_LAYER_BASE);
	if (settings.highlightLine && !minimap)
		v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, Rgba(theme.col[C_CURRENTLINE]));
	else
		v.Send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK);
	v.Send(SCI_SETFOLDMARGINCOLOUR, 1, Bgr(theme.col[C_MARGIN]));
	v.Send(SCI_SETFOLDMARGINHICOLOUR, 1, Bgr(theme.col[C_MARGIN]));
	for (int m = SC_MARKNUM_FOLDEREND; m <= SC_MARKNUM_FOLDEROPEN; m++) {
		v.Send(SCI_MARKERSETFORE, static_cast<uptr_t>(m), Bgr(theme.col[C_MARGIN]));
		v.Send(SCI_MARKERSETBACK, static_cast<uptr_t>(m), Bgr(theme.col[C_LINENUMBERS]));
	}
	v.Send(SCI_MARKERSETFORE, MARK_BOOKMARK, Bgr(theme.col[C_BOOKMARK]));
	v.Send(SCI_MARKERSETBACK, MARK_BOOKMARK, Bgr(theme.col[C_BOOKMARK]));
	static const Tok markTok[6] = { T_ERROR, T_PREPROC, T_NUMBER, T_STRING, T_NUMBER, T_ERROR };
	for (int k = 0; k < 6; k++) {
		v.Send(SCI_MARKERSETFORE, static_cast<uptr_t>(MARK_PART + k), Bgr(theme.tok[markTok[k]].fg));
		v.Send(SCI_MARKERSETBACK, static_cast<uptr_t>(MARK_PART + k), Bgr(theme.tok[markTok[k]].fg));
	}
	/* The debugger's: red, the breakpoint off only outlined, the arrow
	 * amber and its line a pale amber (as !Debug's). */
	v.Send(SCI_MARKERSETFORE, MARK_PART + STUDIO_MARK_BREAKPOINT - 1, Bgr(0xB02A22));
	v.Send(SCI_MARKERSETBACK, MARK_PART + STUDIO_MARK_BREAKPOINT - 1, Bgr(0xD9342B));
	v.Send(SCI_MARKERSETFORE, MARK_PART + STUDIO_MARK_BREAKPOINT_OFF - 1, Bgr(0xD9342B));
	v.Send(SCI_MARKERSETBACK, MARK_PART + STUDIO_MARK_BREAKPOINT_OFF - 1, Bgr(theme.col[C_MARGIN]));
	v.Send(SCI_MARKERSETFORE, MARK_PART + STUDIO_MARK_CURRENT - 1, Bgr(0xB07A00));
	v.Send(SCI_MARKERSETBACK, MARK_PART + STUDIO_MARK_CURRENT - 1, Bgr(0xF2B01E));
	v.Send(SCI_MARKERSETBACK, MARK_PART + STUDIO_MARK_CURRENT_LINE - 1, Bgr(0xFCEFCF));
	v.Send(SCI_INDICSETSTYLE, INDIC_FIND, INDIC_BOX);
	v.Send(SCI_INDICSETFORE, INDIC_FIND, Bgr(theme.col[C_ACCENT]));
	v.Send(SCI_INDICSETSTYLE, INDIC_PART, INDIC_SQUIGGLE);
	v.Send(SCI_INDICSETFORE, INDIC_PART, Bgr(theme.tok[T_ERROR].fg));
	{
		/* brackets by depth: three colours that stand apart from each
		 * other and from the text, on a light and on a dark page */
		static const uint32_t light[BRACKET_COLOURS] = { 0x0431FA, 0x2E8B2E, 0x9A4A00 };
		static const uint32_t darkc[BRACKET_COLOURS] = { 0xFFD24A, 0xDA7BD6, 0x35A7FF };
		for (int k = 0; k < BRACKET_COLOURS; k++) {
			v.Send(SCI_INDICSETSTYLE, static_cast<uptr_t>(INDIC_BRACKET + k), INDIC_TEXTFORE);
			v.Send(SCI_INDICSETFORE, static_cast<uptr_t>(INDIC_BRACKET + k), Bgr(theme.dark ? darkc[k] : light[k]));
		}
	}
	v.Send(SCI_SETWHITESPACEFORE, 1, Bgr(theme.col[C_GUIDE]));
	v.Send(SCI_SETEDGECOLOUR, static_cast<uptr_t>(Bgr(theme.col[C_GUIDE])));
	if (!minimap && settings.lineNumbers) {
		const sptr_t w = v.Send(SCI_TEXTWIDTH, STYLE_LINENUMBER, reinterpret_cast<sptr_t>("_999999"));
		v.Send(SCI_SETMARGINWIDTHN, 0, w);
	} else
		v.Send(SCI_SETMARGINWIDTHN, 0, 0);
}

/* What every editor view has, once. */
void SetupEditor(View &v, bool minimap) {
	v.Send(SCI_SETLAYOUTTHREADS, 1);
	v.Send(SCI_SETCODEPAGE, SC_CP_UTF8);
	v.Send(SCI_SETSCROLLWIDTHTRACKING, 1);
	v.Send(SCI_SETSCROLLWIDTH, 1);
	v.Send(SCI_SETMARGINLEFT, 0, 4);
	if (minimap) {
		for (int m = 0; m < 5; m++)
			v.Send(SCI_SETMARGINWIDTHN, static_cast<uptr_t>(m), 0);
		v.Send(SCI_SETCARETSTYLE, CARETSTYLE_INVISIBLE);
		v.Send(SCI_SETSELEOLFILLED, 1);
		v.Send(SCI_SETHSCROLLBAR, 0);
		v.Send(SCI_SETMODEVENTMASK, 0);
		v.Send(SCI_MARKERDEFINE, MARK_BOOKMARK, SC_MARK_EMPTY);
		for (int k = 0; k < MARK_KINDS; k++)
			v.Send(SCI_MARKERDEFINE, static_cast<uptr_t>(MARK_PART + k), SC_MARK_EMPTY);
		for (int m = SC_MARKNUM_FOLDEREND; m <= SC_MARKNUM_FOLDEROPEN; m++)
			v.Send(SCI_MARKERDEFINE, static_cast<uptr_t>(m), SC_MARK_EMPTY);
		return;
	}
	v.Send(SCI_SETMULTIPLESELECTION, 1);
	v.Send(SCI_SETADDITIONALSELECTIONTYPING, 1);
	v.Send(SCI_SETMULTIPASTE, SC_MULTIPASTE_EACH);
	v.Send(SCI_SETVIRTUALSPACEOPTIONS, SCVS_RECTANGULARSELECTION);
	v.Send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
	v.Send(SCI_SETMARGINTYPEN, 1, SC_MARGIN_SYMBOL);
	v.Send(SCI_SETMARGINMASKN, 1, ~SC_MASK_FOLDERS);
	v.Send(SCI_SETMARGINWIDTHN, 1, 14);
	v.Send(SCI_SETMARGINSENSITIVEN, 1, 1);
	v.Send(SCI_SETMARGINTYPEN, 2, SC_MARGIN_SYMBOL);
	v.Send(SCI_SETMARGINMASKN, 2, SC_MASK_FOLDERS);
	v.Send(SCI_SETMARGINSENSITIVEN, 2, 1);
	v.Send(SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPEN, SC_MARK_ARROWDOWN);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDER, SC_MARK_ARROW);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERSUB, SC_MARK_EMPTY);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERTAIL, SC_MARK_EMPTY);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEREND, SC_MARK_ARROW);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDEROPENMID, SC_MARK_ARROWDOWN);
	v.Send(SCI_MARKERDEFINE, SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_EMPTY);
	v.Send(SCI_MARKERDEFINE, MARK_BOOKMARK, SC_MARK_BOOKMARK);
	for (int k = 0; k < 6; k++)
		v.Send(SCI_MARKERDEFINE, static_cast<uptr_t>(MARK_PART + k), k < 3 ? SC_MARK_SHORTARROW : SC_MARK_FULLRECT);
	/* The Debug panel's (parts.debug): a breakpoint is a red circle, the
	 * line the program stopped at an arrow with the line tinted. */
	v.Send(SCI_MARKERDEFINE, MARK_PART + STUDIO_MARK_BREAKPOINT - 1, SC_MARK_CIRCLE);
	v.Send(SCI_MARKERDEFINE, MARK_PART + STUDIO_MARK_BREAKPOINT_OFF - 1, SC_MARK_CIRCLE);
	v.Send(SCI_MARKERDEFINE, MARK_PART + STUDIO_MARK_CURRENT - 1, SC_MARK_SHORTARROW);
	v.Send(SCI_MARKERDEFINE, MARK_PART + STUDIO_MARK_CURRENT_LINE - 1, SC_MARK_BACKGROUND);
	v.Send(SCI_SETMODEVENTMASK, SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT);
	v.Send(SCI_AUTOCSETMAXHEIGHT, 10);
	v.Send(SCI_AUTOCSETSEPARATOR, '\n');
	v.Send(SCI_SETINDENTATIONGUIDES, SC_IV_LOOKBOTH);
	v.Send(SCI_SETENDATLASTLINE, 1);
}

/* A one-line field: the find and replace fields, the palette's. */
void SetupInput(View &v) {
	v.Send(SCI_SETLAYOUTTHREADS, 1);
	v.Send(SCI_SETCODEPAGE, SC_CP_UTF8);
	for (int m = 0; m < 5; m++)
		v.Send(SCI_SETMARGINWIDTHN, static_cast<uptr_t>(m), 0);
	v.Send(SCI_SETMARGINLEFT, 0, 8);
	v.Send(SCI_SETHSCROLLBAR, 0);
	v.Send(SCI_SETSCROLLWIDTH, 1);
	v.Send(SCI_SETSCROLLWIDTHTRACKING, 0);
	v.Send(SCI_SETMODEVENTMASK, SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT);
}

void StyleInput(View &v) {
	v.Send(SCI_STYLESETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(settings.font.c_str()));
	v.Send(SCI_STYLESETSIZEFRACTIONAL, STYLE_DEFAULT, 1100);
	v.Send(SCI_STYLESETFORE, STYLE_DEFAULT, Bgr(theme.col[C_TEXT]));
	v.Send(SCI_STYLESETBACK, STYLE_DEFAULT, Bgr(theme.col[C_INPUT]));
	v.Send(SCI_STYLECLEARALL);
	v.Send(SCI_SETSELECTIONLAYER, SC_LAYER_BASE);
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, Rgba(theme.col[C_SELECTION]));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, Rgba(theme.col[C_SELECTION]));
	v.Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, Rgba(theme.col[C_CARET]));
}

void ApplyKeymap(View &v) {
	const bool edit = settings.keymap != "Modern";
	struct Key { int key, mod, edit, modern; };
	/* RISC OS Edit's (RISC_OSLib rlib c.txtedit, the arrow keys): Shift
	 * moves by a word or a page, Ctrl to the end of the line or the text;
	 * Copy (End) deletes forwards, with Shift a word, with Ctrl the line;
	 * Home is the start of the text. */
	static const Key keys[] = {
		{ SCK_LEFT, SCMOD_SHIFT, SCI_WORDLEFT, SCI_CHARLEFTEXTEND },
		{ SCK_RIGHT, SCMOD_SHIFT, SCI_WORDRIGHT, SCI_CHARRIGHTEXTEND },
		{ SCK_UP, SCMOD_SHIFT, SCI_PAGEUP, SCI_LINEUPEXTEND },
		{ SCK_DOWN, SCMOD_SHIFT, SCI_PAGEDOWN, SCI_LINEDOWNEXTEND },
		{ SCK_LEFT, SCMOD_CTRL, SCI_VCHOME, SCI_WORDLEFT },
		{ SCK_RIGHT, SCMOD_CTRL, SCI_LINEEND, SCI_WORDRIGHT },
		{ SCK_UP, SCMOD_CTRL, SCI_DOCUMENTSTART, SCI_LINESCROLLUP },
		{ SCK_DOWN, SCMOD_CTRL, SCI_DOCUMENTEND, SCI_LINESCROLLDOWN },
		{ SCK_END, 0, SCI_CLEAR, SCI_LINEEND },
		{ SCK_END, SCMOD_SHIFT, SCI_DELWORDRIGHT, SCI_LINEENDEXTEND },
		{ SCK_END, SCMOD_CTRL, SCI_LINEDELETE, SCI_DOCUMENTEND },
		{ SCK_HOME, 0, SCI_DOCUMENTSTART, SCI_VCHOME },
	};
	for (const Key &k : keys)
		v.Send(SCI_ASSIGNCMDKEY, static_cast<uptr_t>(k.key | (k.mod << 16)), edit ? k.edit : k.modern);
}

void ApplyViewSettings(View &v) {
	v.Send(SCI_SETTABWIDTH, static_cast<uptr_t>(settings.tabWidth));
	v.Send(SCI_SETINDENT, 0);
	v.Send(SCI_SETWRAPMODE, settings.wrap ? SC_WRAP_WORD : SC_WRAP_NONE);
	v.Send(SCI_SETVIEWWS, settings.whitespace ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
	v.Send(SCI_SETEDGEMODE, settings.ruler > 0 ? EDGE_LINE : EDGE_NONE);
	v.Send(SCI_SETEDGECOLUMN, static_cast<uptr_t>(settings.ruler));
	v.Send(SCI_SETMARGINWIDTHN, 2, settings.folding ? 16 : 0);
	ApplyKeymap(v);
}

/* --- documents ------------------------------------------------------------------- */

int32_t MakeViewWindow(bool scrollBar) {
	return wimp::Create(wimp::WF_NEW | wimp::WF_SCROLL_REQ | (scrollBar ? wimp::WF_VSCROLL : 0), 10, 8192, 8192, 255);
}

void SaveState(Pane &p) {
	if (p.doc == nullptr || p.doc->kind != nullptr || !p.view)
		return;
	p.doc->caret = p.view->Send(SCI_GETCURRENTPOS);
	p.doc->anchor = p.view->Send(SCI_GETANCHOR);
	p.doc->first = p.view->Send(SCI_GETFIRSTVISIBLELINE);
}

void ApplyMarks(Pane &p);

void SetLexer(View &v, Doc &d) {
	const Language *l = d.lang;
	ILexer5 *lexer = nullptr;
	if (l != nullptr && !d.large) {
		if (l->makeLexer != nullptr)
			lexer = static_cast<ILexer5 *>(l->makeLexer());
		else
			lexer = CreateLexer(l->lexer);
	}
	v.Send(SCI_SETILEXER, 0, reinterpret_cast<sptr_t>(lexer));
	if (lexer != nullptr) {
		v.Send(SCI_SETKEYWORDS, 0, reinterpret_cast<sptr_t>(l->keywords[0]));
		v.Send(SCI_SETKEYWORDS, static_cast<uptr_t>(l->keywordSet2), reinterpret_cast<sptr_t>(l->keywords[1]));
		if (l->keywords[2][0])
			v.Send(SCI_SETKEYWORDS, 3, reinterpret_cast<sptr_t>(l->keywords[2]));
		v.Send(SCI_SETPROPERTY, reinterpret_cast<uptr_t>("fold"), reinterpret_cast<sptr_t>("1"));
		v.Send(SCI_SETPROPERTY, reinterpret_cast<uptr_t>("fold.compact"), reinterpret_cast<sptr_t>("0"));
		v.Send(SCI_SETPROPERTY, reinterpret_cast<uptr_t>("fold.comment"), reinterpret_cast<sptr_t>("1"));
		v.Send(SCI_SETPROPERTY, reinterpret_cast<uptr_t>("fold.preprocessor"), reinterpret_cast<sptr_t>("1"));
	}
	d.lexed = true;
}

void Layout();

/* Put a tab in a pane. */
void ShowDoc(Pane &p, Doc *d) {
	if (p.doc == d || d == nullptr)
		return;
	SaveState(p);
	p.doc = d;
	dirtyTabs = dirtyStatus = dirtyMap = dirtyContext = true;
	if (sideWin != 0)
		wimp::ForceRedraw(sideWin, 0, -1000000, 4096, 0);         /* the row of the file in front */
	if (d->kind == nullptr) {
		p.view->Send(SCI_SETDOCPOINTER, 0, reinterpret_cast<sptr_t>(d->sdoc));
		if (!d->lexed)
			SetLexer(*p.view, *d);
		ApplyStyle(*p.view, d, false);
		p.view->Send(SCI_SETSEL, static_cast<uptr_t>(d->anchor), d->caret);
		p.view->Send(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(d->first));
		p.map->Send(SCI_SETDOCPOINTER, 0, reinterpret_cast<sptr_t>(d->sdoc));
		ApplyStyle(*p.map, d, true);
		ApplyMarks(p);
	}
	if (!inLayout)
		Layout();
}

Doc *NewDoc() {
	auto d = std::make_unique<Doc>();
	d->sdoc = reinterpret_cast<void *>(panes[0].view->Send(SCI_CREATEDOCUMENT, 0, 0));
	d->title = "Untitled";
	d->lang = LanguageNamed("Text");
	docs.push_back(std::move(d));
	return docs.back().get();
}

bool ValidUtf8(const std::string &s) {
	const unsigned char *p = reinterpret_cast<const unsigned char *>(s.data());
	const size_t n = std::min<size_t>(s.size(), 1u << 20);
	for (size_t i = 0; i < n;) {
		const unsigned char c = p[i];
		int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
		if (more < 0)
			return false;
		if (i + static_cast<size_t>(more) >= n && more > 0)
			return true;                           /* cut by the limit */
		for (int k = 1; k <= more; k++)
			if ((p[i + static_cast<size_t>(k)] & 0xC0) != 0x80)
				return false;
		i += static_cast<size_t>(more) + 1;
	}
	return true;
}

/* A file's text into a document that a pane is showing. */
void FillDoc(Pane &p, Doc &d, const std::string &data) {
	View &v = *p.view;
	d.latin1 = !ValidUtf8(data);
	v.Send(SCI_SETCODEPAGE, d.latin1 ? 0 : SC_CP_UTF8);
	v.Send(SCI_SETUNDOCOLLECTION, 0);
	v.Send(SCI_CLEARALL);
	v.Send(SCI_ALLOCATE, data.size() + 4096);
	v.Send(SCI_ADDTEXT, data.size(), reinterpret_cast<sptr_t>(data.data()));
	v.Send(SCI_SETUNDOCOLLECTION, 1);
	v.Send(SCI_EMPTYUNDOBUFFER);
	v.Send(SCI_SETSAVEPOINT);
	v.Send(SCI_GOTOPOS, 0);
	/* the line ends and the indentation the file has */
	int eol = SC_EOL_LF, tabs = 0, spaces = 0;
	const size_t look = std::min<size_t>(data.size(), 65536);
	for (size_t i = 0; i < look; i++) {
		if (data[i] == '\r') {
			eol = i + 1 < data.size() && data[i + 1] == '\n' ? SC_EOL_CRLF : SC_EOL_CR;
			break;
		}
		if (data[i] == '\n')
			break;
	}
	for (size_t i = 0; i + 1 < look; i++)
		if (data[i] == '\n') {
			if (data[i + 1] == '\t') tabs++;
			else if (data[i + 1] == ' ' && i + 2 < look && data[i + 2] == ' ') spaces++;
		}
	v.Send(SCI_SETEOLMODE, static_cast<uptr_t>(eol));
	v.Send(SCI_SETUSETABS, tabs + spaces > 0 ? tabs > spaces : settings.useTabs);
	v.Send(SCI_SETTABWIDTH, static_cast<uptr_t>(settings.tabWidth));
	d.dirty = false;
}

Doc *FindDoc(const std::string &path) {
	for (auto &d : docs)
		if (!d->path.empty() && strcasecmp(d->path.c_str(), path.c_str()) == 0)
			return d.get();
	return nullptr;
}

std::string DocText(Pane &p) {
	const sptr_t n = p.view->Send(SCI_GETLENGTH);
	const char *t = reinterpret_cast<const char *>(p.view->Send(SCI_GETCHARACTERPOINTER));
	return std::string(t, static_cast<size_t>(n));
}

bool SaveDoc(Pane &p) {
	Doc *d = p.doc;
	if (d == nullptr)
		return false;
	if (d->kind != nullptr)
		return d->kind->save != nullptr && d->kind->save(d->instance);
	if (d->path.empty())
		return false;
	View &v = *p.view;
	if (settings.trimOnSave && !d->large) {
		v.Send(SCI_BEGINUNDOACTION);
		const sptr_t lines = v.Send(SCI_GETLINECOUNT);
		for (sptr_t line = 0; line < lines; line++) {
			const sptr_t start = v.Send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line));
			const sptr_t end = v.Send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line));
			sptr_t at = end;
			while (at > start) {
				const char c = static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(at - 1)));
				if (c != ' ' && c != '\t')
					break;
				at--;
			}
			if (at < end)
				v.Send(SCI_DELETERANGE, static_cast<uptr_t>(at), end - at);
		}
		v.Send(SCI_ENDUNDOACTION);
	}
	if (settings.finalNewline) {
		const sptr_t n = v.Send(SCI_GETLENGTH);
		if (n > 0) {
			const char last = static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(n - 1)));
			if (last != '\n' && last != '\r') {
				static const char *const ends[3] = { "\r\n", "\r", "\n" };
				const char *e = ends[v.Send(SCI_GETEOLMODE) % 3];
				v.Send(SCI_INSERTTEXT, static_cast<uptr_t>(n), reinterpret_cast<sptr_t>(e));
			}
		}
	}
	std::string out = DocText(p);
	/* only a file of the language's own type is kept in its own form
	 * (tokenised BASIC, &FFB); the same program typed Text stays text */
	if (d->lang != nullptr && d->lang->fromText != nullptr && d->filetype == d->lang->filetype) {
		size_t n = 0;
		char *file = d->lang->fromText(out.data(), out.size(), &n);
		if (file == nullptr) {
			frame::Status("Not saved: the text cannot be made into a " + std::string(d->lang->name) + " file");
			return false;
		}
		out.assign(file, n);
		free(file);
	}
	if (!FileWrite(d->path, out, d->filetype)) {
		const _kernel_oserror *e = _kernel_last_oserror();
		frame::Status("Not saved: " + std::string(e != nullptr ? e->errmess : "the file could not be written"));
		return false;
	}
	v.Send(SCI_SETSAVEPOINT);
	d->dirty = false;
	dirtyTabs = true;
	frame::Status("Saved " + d->path);
	Watch(STUDIO_SAVED, d->path);
	return true;
}

void SetDocPath(Doc &d, const std::string &path) {
	d.path = path;
	d.title = Leaf(path);
	const Language *l = LanguageFor(path, d.filetype);
	if (l != d.lang) {
		d.lang = l;
		d.lexed = false;
	}
}

}
namespace frame { void Settle(); }
namespace {
using frame::Settle;

bool closingFrame = false;

bool Changed(const Doc *d) {
	return d->kind != nullptr ? (d->kind->modified != nullptr && d->kind->modified(d->instance)) : d->dirty;
}

bool Alive(const Doc *d) {
	for (const auto &x : docs)
		if (x.get() == d)
			return true;
	return false;
}

/* What RISC OS says of a modified file (5.30 Edit's Messages, txt8 and
 * txt9). */
std::string ModifiedText(const Doc *d) {
	return d->path.empty() ? std::string("This file has been modified") : "File '" + d->path + "' has been modified";
}

/* Take a tab away, whatever is in it. */
void DropDoc(Doc *d) {
	size_t at = 0;
	for (size_t i = 0; i < docs.size(); i++)
		if (docs[i].get() == d)
			at = i;
	if (docs.size() == 1) {
		/* the last tab: the Welcome tab takes its place, unless it is
		 * the Welcome tab itself or the window that is being closed */
		if (!closingFrame && !(d->kind != nullptr && welcome::Is(d->kind))) {
			welcome::Show();
			at = 0;
		}
		if (docs.size() == 1)
			NewDoc();
	}
	Doc *other = docs[at + 1 < docs.size() ? at + 1 : at - 1].get();
	if (other == d)
		other = docs.back().get();
	inLayout = true;
	for (Pane &p : panes)
		if (p.doc == d && p.view)
			ShowDoc(p, other);
	inLayout = false;
	if (d->kind != nullptr) {
		if (d->kindWindow != 0)
			wimp::Close(d->kindWindow);
		d->kind->close(d->instance);
	} else
		panes[0].view->Send(SCI_RELEASEDOCUMENT, 0, reinterpret_cast<sptr_t>(d->sdoc));
	docs.erase(docs.begin() + static_cast<std::ptrdiff_t>(at));
	dirtyTabs = true;
	Layout();
}

bool CanSaveAs(const Doc *d) {
	return d != nullptr && (d->kind == nullptr || d->kind->save_as != nullptr);
}

/* Take a tab away; false if it is still there, because the person is
 * being asked about work that is not saved (Discard, Cancel, Save: Doc.
 * Plans.DevTools 12.5).  then is run once it has gone. */
bool CloseDoc(Doc *d, bool ask, std::function<void()> then = nullptr) {
	if (ask && Changed(d)) {
		/* the tab asked about is the one in front, so that the save
		 * box is its */
		if (Act().doc != d)
			ShowDoc(Act(), d);
		Settle();
		shell::AskClose(ModifiedText(d),
			[d, then] {
				if (!Alive(d) || Act().doc != d)
					return;
				auto gone = [d, then] {
					if (Alive(d) && !Changed(d)) {
						DropDoc(d);
						if (then)
							then();
					}
				};
				if (d->path.empty() && CanSaveAs(d))
					shell::SaveBox(gone);
				else if (SaveDoc(Act()))
					gone();
			},
			[d, then] {
				if (!Alive(d))
					return;
				DropDoc(d);
				if (then)
					then();
			});
		return false;
	}
	DropDoc(d);
	if (then)
		then();
	return true;
}

/* --- where everything is --------------------------------------------------------- */

sptr_t S(const char *s) noexcept { return reinterpret_cast<sptr_t>(s); }

std::map<int32_t, std::array<int, 4>> overhang;       /* a window's furniture outside its visible area */

/* Open a window nested in the frame so that it and its furniture fill a
 * place; the furniture's size is the Wimp's (its tool sprites), measured
 * from the window's outline the first time. */
void OpenAt(int32_t win, const Rect &r) {
	if (win == 0)
		return;
	wimp::State s {};
	int sx = 0, sy = 0;
	if (wimp::GetState(win, s)) {
		sx = s.sx;
		sy = s.sy;
	}
	auto known = overhang.find(win);
	std::array<int, 4> o = { 0, 0, 0, 0 };
	if (known != overhang.end())
		o = known->second;
	const int x0 = fs.x0 + r.x0, y0 = fs.y1 - r.y1, x1 = fs.x0 + r.x1, y1 = fs.y1 - r.y0;
	wimp::OpenChild(win, frameWin, x0 + o[0], y0 + o[1], x1 - o[2], y1 - o[3], sx, sy);
	if (known == overhang.end()) {
		int32_t b[5] = { win, 0, 0, 0, 0 };
		if (_swix(Wimp_GetWindowOutline, _IN(1), b) == nullptr) {
			o = { std::max(0, x0 - b[1]), std::max(0, y0 - b[2]), std::max(0, b[3] - x1), std::max(0, b[4] - y1) };
			overhang[win] = o;
			if (o[0] | o[1] | o[2] | o[3])
				wimp::OpenChild(win, frameWin, x0 + o[0], y0 + o[1], x1 - o[2], y1 - o[3], sx, sy);
		}
	}
}

void OpenView(View &v, int32_t win, const Rect &r) {
	/* The Wimp opens no window bigger than its work area, and a view keeps
	 * its work area to what it shows and what there is to scroll to
	 * (ScintillaRISCOS::Flush).  So before a view is given more room its
	 * work area is made big enough for it; the view sets it again once it
	 * has its new size.  (Seen on the board, 08/12/2026: every editor
	 * stayed 800 by 600, the size its window was made.) */
	wimp::State now {};
	if (wimp::GetState(win, now) && (r.W() > now.x1 - now.x0 || r.H() > now.y1 - now.y0 || (now.flags & (1u << 16)) == 0)) {
		int32_t e[4] = { 0, -(1 << 26), std::max(r.W() + 64, 16384), 0 };
		(void)_swix(Wimp_SetExtent, _INR(0, 1), static_cast<long>(win), e);
	}
	OpenAt(win, r);
	wimp::State s {};
	if (!wimp::GetState(win, s))
		return;
	int32_t b[8] = { win, s.x0, s.y0, s.x1, s.y1, s.sx, s.sy, -1 };
	v.Open(b);
}

struct FindPlaces {
	Rect find, repl, tog[4], btn[5], count;
};
const char *const togText[4] = { "Aa", "Word", ".*", "Sel" };
const char *const btnText[5] = { "<", ">", "Replace", "All", "x" };

/* The find widget floats over the top right of the text (Doc.Plans.
 * DevTools 13): the field, the four switches, how many were found, back,
 * on and a cross; under them the replacement, Replace and All. */
constexpr int FIND_W = 1100, FIND_WH = 124, FIND_COUNT_W = 170;
FindPlaces FindGeometry() {
	FindPlaces g;
	const int r1 = rFind.y0 + 10, r1b = r1 + 48, r2 = r1b + 8, r2b = r2 + 48;
	const int fixed = 12 + 8 + 4 * 84 + FIND_COUNT_W + 56 + 8 + 56 + 8 + 48 + 12;
	const int field = std::max(120, rFind.W() - fixed);
	int x = rFind.x0 + 12;
	g.find = { x, r1, x + field, r1b };
	g.repl = { x, r2, x + field, r2b };
	x += field + 8;
	for (int i = 0; i < 4; i++) {
		g.tog[i] = { x, r1, x + 80, r1b };
		x += 84;
	}
	g.count = { x, r1, x + FIND_COUNT_W, r1b };
	x += FIND_COUNT_W;
	g.btn[0] = { x, r1, x + 56, r1b };
	x += 64;
	g.btn[1] = { x, r1, x + 56, r1b };
	x += 64;
	g.btn[4] = { x, r1, x + 48, r1b };
	x = g.repl.x1 + 8;
	g.btn[2] = { x, r2, x + 150, r2b };
	x += 158;
	g.btn[3] = { x, r2, x + 80, r2b };
	return g;
}
std::vector<Rect> TabRects() {
	std::vector<Rect> out;
	int x = rTabs.x0 - tabScroll;
	for (const auto &d : docs) {
		const int w = std::clamp(wimp::TextWidth(d->title.c_str()) + 140, 200, 560);
		out.push_back({ x, rTabs.y0 + 6, x + w, rTabs.y1 });
		x += w + 2;
	}
	return out;
}

void RedrawPlace(const Rect &r) {
	if (frameWin != 0 && r.W() > 0)
		wimp::ForceRedraw(frameWin, r.x0, -r.y1, r.x1, -r.y0);
}

int SideHeight();

void SyncMap(Pane &p) {
	if (!p.mapOpen || p.doc == nullptr || p.doc->kind != nullptr)
		return;
	View &v = *p.view, &m = *p.map;
	const sptr_t total = v.Send(SCI_GETLINECOUNT);
	const sptr_t first = v.Send(SCI_DOCLINEFROMVISIBLE, static_cast<uptr_t>(v.Send(SCI_GETFIRSTVISIBLELINE)));
	const sptr_t shown = std::max<sptr_t>(v.Send(SCI_LINESONSCREEN), 1);
	const sptr_t mapShown = std::max<sptr_t>(m.Send(SCI_LINESONSCREEN), 1);
	sptr_t mapFirst = 0;
	if (total > mapShown)
		mapFirst = first * (total - mapShown) / std::max<sptr_t>(total - shown, 1);
	const sptr_t last = std::min(first + shown, total);
	m.Send(SCI_SETSEL, static_cast<uptr_t>(m.Send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(first))),
	       m.Send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(last)));
	m.Send(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(std::clamp<sptr_t>(mapFirst, 0, std::max<sptr_t>(total - 1, 0))));
}

int lastW = -1, lastH = -1;

/* Search and Git are shown in the side, chosen from the activity strip;
 * the other panels (Terminal, Build, Problems) under the editor. */
bool SidePanel(size_t i) {
	const char *n = panels[i].panel->name;
	return strcmp(n, "Search") == 0 || strcmp(n, "Git") == 0;
}

int PanelNamed(const char *name) {
	for (size_t i = 0; i < panels.size(); i++)
		if (strcmp(panels[i].panel->name, name) == 0)
			return static_cast<int>(i);
	return -1;
}

/* The pictures of the toolbars' file (tb_ in dark ink, td_ in light),
 * in a redraw loop: its box in the work area. */
bool DarkTheme() {
	const uint32_t bg = theme.col[C_BACK];
	return ((bg >> 16) & 0xFF) + ((bg >> 8) & 0xFF) + (bg & 0xFF) < 384;
}

void Glyph(int x0, int y0, int x1, int y1, const char *name, bool half, bool faded = false) {
	static char n[16];
	struct { int32_t x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic;
	snprintf(n, sizeof n, "%s_%s", DarkTheme() ? "td" : "tb", name);
	ic.x0 = x0; ic.y0 = y0; ic.x1 = x1; ic.y1 = y1;
	ic.flags = 0x2u | 0x100u | 0x8u | 0x10u | (half ? 0x800u : 0u) | (faded ? 1u << 22 : 0u) | (7u << 24);
	ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(n));
	ic.data[1] = 1u;
	ic.data[2] = static_cast<uint32_t>(strlen(n)) + 1;
	(void)_swix(Wimp_PlotIcon, _IN(1), &ic);
}

/* The Filer's small sprite for a tab's file. */
std::string DocSprite(const Doc *d, bool *half) {
	DirEntry e;
	e.name = d->title;
	e.type = d->kind == nullptr ? d->filetype : strcmp(d->kind->name, "Design") == 0 ? 0xFEC : 0xFFF;
	return TypeSprite(e, false, half);
}

/* The path above the text, in pieces: within the folder from the
 * folder's name, else the whole of it. */
struct Crumb {
	std::string text, dir;         /* dir: the directory a click opens ("" for the file itself) */
	Rect r;
	long line = -1;                /* the enclosing block's: the line a click goes to */
};
std::vector<Crumb> Crumbs() {
	std::vector<Crumb> out;
	const Doc *d = Act().doc;
	if (d == nullptr)
		return out;
	if (d->path.empty()) {
		out.push_back({ d->title, "", Rect() });
	} else {
		std::string rest = d->path, base;
		if (!folder.empty() && d->path.size() > folder.size() + 1 && strncasecmp(d->path.c_str(), folder.c_str(), folder.size()) == 0 &&
		    d->path[folder.size()] == '.') {
			out.push_back({ Leaf(folder), folder, Rect() });
			base = folder;
			rest = d->path.substr(folder.size() + 1);
		}
		size_t at = 0;
		while (at <= rest.size()) {
			size_t dot = rest.find('.', at);
			if (dot == std::string::npos)
				dot = rest.size();
			const std::string piece = rest.substr(at, dot - at);
			base = base.empty() ? piece : base + "." + piece;
			out.push_back({ piece, dot == rest.size() ? std::string() : base, Rect() });
			at = dot + 1;
		}
		/* a disc's name and its root are not places a click can open
		 * apart: "ADFS::HardDisc" alone is no directory */
		for (Crumb &c : out)
			if (!c.dir.empty() && c.dir.find('$') == std::string::npos && c.dir.find(':') != std::string::npos)
				c.dir.clear();
	}
	/* after the file, the block the top of the text is inside (13: what
	 * sticky scroll is for, without a line of the text given up to it) */
	if (settings.stickyScroll && d->kind == nullptr && !contextText.empty()) {
		Crumb c { contextText, "", Rect() };
		c.line = contextLine;
		out.push_back(c);
	}
	int x = rBread.x0 + 20;
	for (Crumb &c : out) {
		const int w = wimp::TextWidth(c.text.c_str());
		c.r = { x, rBread.y0, x + w, rBread.y1 };
		x += w + 36;
	}
	return out;
}

void Layout() {
	if (frameWin == 0 || !wimp::GetState(frameWin, fs) || (fs.flags & (1u << 16)) == 0)
		return;
	inLayout = true;
	const int W = fs.x1 - fs.x0, H = fs.y1 - fs.y0;
	const bool side = settings.sidebar;
	const int sw = side ? std::min(settings.sidebarWidth, W / 2) : 0;
	const int ex0 = ACT_W + (side ? sw + SIDE_EDGE : 0);
	int bottom = H - STATUS_H;
	const int th = settings.toolbar ? TOOL_H : 0;
	if (sideMode >= static_cast<int>(panels.size()))
		sideMode = -1;
	if (panelFront >= 0 && panelFront < static_cast<int>(panels.size()) && SidePanel(static_cast<size_t>(panelFront))) {
		panelFront = -1;
		for (size_t i = 0; i < panels.size(); i++)
			if (!SidePanel(i)) {
				panelFront = static_cast<int>(i);
				break;
			}
	}
	rTool = { 0, 0, W, th };
	rStatus = { 0, H - STATUS_H, W, H };
	rAct = { 0, th, ACT_W, H - STATUS_H };
	rSide = { ACT_W, th, ACT_W + sw, H - STATUS_H };
	/* a panel in the side has its name over it, drawn by the frame */
	rSideHead = side && sideMode >= 0 ? Rect { rSide.x0, rSide.y0, rSide.x1, rSide.y0 + SIDE_HEAD } : Rect();
	rTabs = { ex0, th, W, th + TAB_H };
	rBread = { ex0, rTabs.y1, W, rTabs.y1 + BREAD_H };
	rPanel = rStrip = rFind = Rect();
	if (panelOpen && panelFront >= 0) {
		const int ph = std::clamp(panelH, STRIP_H + 88, std::max(STRIP_H + 88, (bottom - rTabs.y1) * 2 / 3));
		rStrip = { ex0, bottom - ph, W, bottom - ph + STRIP_H };
		rPanel = { ex0, bottom - ph + STRIP_H, W, bottom };
		bottom -= ph + GAP;
	}
	rEditors = { ex0, rBread.y1, W, std::max(bottom, rBread.y1 + 44) };
	if (findOpen) {
		const int fw = std::min(FIND_W, rEditors.W() - 80);
		rFind = { rEditors.x1 - 60 - fw, rEditors.y0 + 6, rEditors.x1 - 60, rEditors.y0 + 6 + FIND_WH };
	}
	if (side && sideMode < 0) {
		/* never less work area than the window is high, or the Wimp
		 * would open it short */
		wimp::SetExtent(sideWin, 4096, std::max(SideHeight(), rSide.H()));
		OpenAt(sideWin, rSide);
	} else
		wimp::Close(sideWin);
	/* the panes */
	for (int i = 0; i < 2; i++) {
		Pane &p = panes[i];
		if (i >= nPanes) {
			wimp::Close(p.win);
			wimp::Close(p.mapWin);
			p.mapOpen = false;
			continue;
		}
		p.rect = rEditors;
		if (nPanes == 2) {
			if (splitDown) {
				const int mid = (rEditors.y0 + rEditors.y1) / 2;
				if (i == 0) p.rect.y1 = mid - GAP / 2; else p.rect.y0 = mid + GAP / 2;
			} else {
				const int mid = (rEditors.x0 + rEditors.x1) / 2;
				if (i == 0) p.rect.x1 = mid - GAP / 2; else p.rect.x0 = mid + GAP / 2;
			}
		}
		if (p.doc == nullptr || p.doc->kind != nullptr) {
			wimp::Close(p.win);
			wimp::Close(p.mapWin);
			p.mapOpen = false;
			continue;
		}
		/* the text, its minimap, and at the far right the scroll bar
		 * (ours: wimp.h), with nothing ruled between them */
		p.edit = p.mini = p.rect;
		p.mapOpen = settings.minimap && !p.doc->large && p.rect.W() > 4 * MINIMAP_W;
		p.edit.x1 = p.mini.x1 = p.rect.x1 - wimp::BAR_W;
		if (p.mapOpen) {
			p.edit.x1 -= MINIMAP_W;
			p.mini.x0 = p.edit.x1;
		}
		OpenView(*p.view, p.win, p.edit);
		wimp::BarOpen(p.win, frameWin, fs.x0 + p.rect.x1 - wimp::BAR_W, fs.y1 - p.rect.y1, fs.x0 + p.rect.x1, fs.y1 - p.rect.y0);
		if (p.mapOpen)
			OpenView(*p.map, p.mapWin, p.mini);
		else
			wimp::Close(p.mapWin);
	}
	/* the parts' tabs */
	for (auto &d : docs) {
		if (d->kind == nullptr || d->kindWindow == 0)
			continue;
		const Pane *in = nullptr;
		for (int i = nPanes - 1; i >= 0; i--)
			if (panes[i].doc == d.get())
				in = &panes[i];
		if (in != nullptr) {
			OpenAt(d->kindWindow, in->rect);
			if (d->kind->shown)
				d->kind->shown(d->instance, true, in->rect.W(), in->rect.H());
		} else if (wimp::IsOpen(d->kindWindow)) {
			wimp::Close(d->kindWindow);
			if (d->kind->shown)
				d->kind->shown(d->instance, false, 0, 0);
		}
	}
	/* the panels */
	for (size_t i = 0; i < panels.size(); i++) {
		PanelSlot &s = panels[i];
		const bool inSide = SidePanel(i);
		const bool want = inSide ? side && sideMode == static_cast<int>(i) : panelOpen && static_cast<int>(i) == panelFront;
		const Rect place = inSide ? Rect { rSide.x0, rSideHead.y1, rSide.x1, rSide.y1 } : rPanel;
		if (want && s.win == 0 && s.panel->create)
			s.win = s.panel->create(s.panel->data);
		if (s.win == 0)
			continue;
		if (want) {
			OpenAt(s.win, place);
			s.open = true;
			if (s.panel->shown) {
				s.panel->shown(s.panel->data, true, place.W(), place.H());
				/* shown sets the work area for the room there is; the
				 * Wimp opened the window no bigger than the work area
				 * it had (a few lines of output), so open it again
				 * (seen on the Pinebook, 09/12/2026: the frame showing
				 * under a short Build panel) */
				OpenAt(s.win, place);
			}
		} else if (s.open) {
			wimp::Close(s.win);
			s.open = false;
			if (s.panel->shown)
				s.panel->shown(s.panel->data, false, 0, 0);
		}
	}
	/* the find bar's fields */
	if (findOpen) {
		const FindPlaces g = FindGeometry();
		OpenAt(findWin, rFind);
		wimp::ForceRedraw(findWin, 0, -8192, 8192, 0);
		OpenView(*findIn.view, findIn.win, g.find);
		OpenView(*replIn.view, replIn.win, g.repl);
		findIn.open = replIn.open = true;
	} else if (findIn.open) {
		wimp::Close(findWin);
		wimp::Close(findIn.win);
		wimp::Close(replIn.win);
		findIn.open = replIn.open = false;
	}
	/* the palette, on top of everything */
	if (palMode != PAL_NONE) {
		const int cx = (rEditors.x0 + rEditors.x1) / 2, w = std::min(PAL_W, rEditors.W() - 16);
		const int rows = std::min<int>(PAL_ROWS, static_cast<int>(palItems.size()));
		palIn.rect = { cx - w / 2, rTabs.y1 + 8, cx + w / 2, rTabs.y1 + 8 + INPUT_H };
		/* the list's window is behind the field too, a hairline bigger
		 * all round: the two are one box with an edge (the Wimp draws
		 * none round a pane: wimp.h) */
		const Rect list = { palIn.rect.x0 - PAL_EDGE, palIn.rect.y0 - PAL_EDGE, palIn.rect.x1 + PAL_EDGE,
				    palIn.rect.y1 + (rows > 0 ? rows * ROW_H + 4 : 0) + PAL_EDGE };
		OpenAt(palListWin, list);
		wimp::ForceRedraw(palListWin, 0, -8192, 8192, 0);
		OpenView(*palIn.view, palIn.win, palIn.rect);
		palIn.open = true;
	} else if (palIn.open) {
		wimp::Close(palIn.win);
		wimp::Close(palListWin);
		palIn.open = false;
	}
	if (W != lastW || H != lastH) {
		lastW = W;
		lastH = H;
		wimp::ForceRedraw(frameWin, 0, -H, W, 0);
	} else {
		RedrawPlace(rTool);
		RedrawPlace(rTabs);
		RedrawPlace(rBread);
		RedrawPlace(rAct);
		RedrawPlace(rSideHead);
		wimp::ForceRedraw(findWin, 0, -8192, 8192, 0);
		RedrawPlace(rStrip);
	}
	dirtyMap = dirtyStatus = true;
	inLayout = false;
}

/* --- painting the frame ---------------------------------------------------------- */

void UpdateStatus() {
	Pane &p = Act();
	std::vector<StatusSeg> segs;
	std::string all;
	/* at the left: the problems of the last build */
	const int prob = PanelNamed("Problems");
	if (prob >= 0) {
		const int n = std::max(0, panels[static_cast<size_t>(prob)].badge);
		segs.push_back({ "Problems: " + std::to_string(n), "status.problems", Rect() });
	}
	for (const StatusItem &i : statusItems)
		if (!i.text.empty())
			segs.push_back({ i.text, i.command, Rect() });
	/* what is open and what Build will do with it (buildplan.cxx), then the profile
	 * the next build is for, when it is a project */
	{
		const buildplan::Plan &plan = buildplan::Current();
		if (!plan.badge.empty())
			segs.push_back({ plan.badge, "status.plan", Rect() });
		if (plan.kind == buildplan::K_PROJECT && plan.build && !plan.makefileKind.empty())
			segs.push_back({ settings.profile == "debug" ? "Debug" : "Release", "status.profile", Rect() });
	}
	const size_t leftCount = segs.size();
	if (p.doc != nullptr && p.doc->kind == nullptr) {
		View &v = *p.view;
		const sptr_t pos = v.Send(SCI_GETCURRENTPOS);
		const sptr_t line = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos));
		const sptr_t col = v.Send(SCI_GETCOLUMN, static_cast<uptr_t>(pos));
		const sptr_t sels = v.Send(SCI_GETSELECTIONS);
		static const char *const eols[3] = { "CRLF", "CR", "LF" };
		char text[64];
		if (sels > 1) {
			snprintf(text, sizeof text, "%d cursors", static_cast<int>(sels));
			segs.push_back({ text, "", Rect() });
		}
		snprintf(text, sizeof text, "Ln %ld, Col %ld", static_cast<long>(line + 1), static_cast<long>(col + 1));
		segs.push_back({ text, "go.line", Rect() });
		if (v.Send(SCI_GETUSETABS))
			snprintf(text, sizeof text, "Tabs");
		else
			snprintf(text, sizeof text, "Spaces: %d", static_cast<int>(v.Send(SCI_GETTABWIDTH)));
		segs.push_back({ text, "status.indent", Rect() });
		segs.push_back({ p.doc->latin1 ? "Latin 1" : "UTF-8", "", Rect() });
		segs.push_back({ eols[v.Send(SCI_GETEOLMODE) % 3], "status.eol", Rect() });
		segs.push_back({ std::string(p.doc->lang ? p.doc->lang->name : "Text") + (p.doc->large ? " (large file)" : ""), "", Rect() });
	} else if (p.doc != nullptr)
		segs.push_back({ p.doc->kind->name, "", Rect() });
	/* the places: the left ones from the left, the rest from the right */
	int x = rStatus.x0 + 2;
	for (size_t i = 0; i < leftCount; i++) {
		const int w = wimp::TextWidth(segs[i].text.c_str()) + 28;
		segs[i].r = { x, rStatus.y0, x + w, rStatus.y1 };
		x += w;
	}
	x = rStatus.x1 - 4;
	for (size_t i = segs.size(); i-- > leftCount;) {
		const int w = wimp::TextWidth(segs[i].text.c_str()) + 28;
		segs[i].r = { x - w, rStatus.y0, x, rStatus.y1 };
		x -= w;
	}
	for (const StatusSeg &g : segs)
		all += g.text + "    ";
	bool same = segs.size() == statusSegs.size();
	for (size_t i = 0; same && i < segs.size(); i++)
		same = segs[i].text == statusSegs[i].text && segs[i].r.x0 == statusSegs[i].r.x0;
	statusRight = all;
	if (!same) {
		statusSegs = segs;
		RedrawPlace(rStatus);
	}
}

void UpdateTitle() {
	const Doc *d = Act().doc;
	std::string t = "Studio";
	if (d != nullptr)
		t = (d->path.empty() ? d->title : d->path) + (d->dirty ? " *" : "") + " - Studio";
	wimp::SetTitle(frameWin, t);
}

int ToolState(int i) {
	const Pane &p = Act();
	const Doc *d = p.doc;
	const bool editor = d != nullptr && d->kind == nullptr;
	const std::string id = mainTools[i].command;
	auto kindCan = [&](const char *what) {
		return d != nullptr && d->kind != nullptr && d->kind->command != nullptr && d->kind->command(d->instance, what);
	};
	if (id == "edit.undo")
		return (editor ? p.view->Send(SCI_CANUNDO) != 0 : kindCan("can.undo")) ? toolbar::NORMAL : toolbar::OFF;
	if (id == "edit.redo")
		return (editor ? p.view->Send(SCI_CANREDO) != 0 : kindCan("can.redo")) ? toolbar::NORMAL : toolbar::OFF;
	if (id == "find.open")
		return editor ? toolbar::NORMAL : toolbar::OFF;
	if (id == "build.build")
		return buildplan::Current().build ? toolbar::NORMAL : toolbar::OFF;
	if (id == "build.run")
		return buildplan::Current().run ? toolbar::NORMAL : toolbar::OFF;
	if (id == "view.sidebar")
		return settings.sidebar ? toolbar::ON : toolbar::NORMAL;
	if (id == "view.terminal")
		return panelOpen ? toolbar::ON : toolbar::NORMAL;
	if (id == "view.split")
		return nPanes == 2 ? toolbar::ON : toolbar::NORMAL;
	return toolbar::NORMAL;
}

/* A cross to close a tab or a panel, drawn (not a letter x). */
void Cross(int cx, int cy, uint32_t rgb) {
	wimp::Colour(rgb);
	for (int k = 0; k < 2; k++) {
		(void)_swix(OS_Plot, _INR(0, 2), 4L, static_cast<long>(cx - 8 + k * 2), static_cast<long>(cy - 8));
		(void)_swix(OS_Plot, _INR(0, 2), 5L, static_cast<long>(cx + 6 + k * 2), static_cast<long>(cy + 6));
		(void)_swix(OS_Plot, _INR(0, 2), 4L, static_cast<long>(cx - 8 + k * 2), static_cast<long>(cy + 6));
		(void)_swix(OS_Plot, _INR(0, 2), 5L, static_cast<long>(cx + 6 + k * 2), static_cast<long>(cy - 8));
	}
}

/* The find widget: a window of its own over the text; its two fields are
 * windows over it.  Places are the frame's, as everywhere. */
void DrawFind(int32_t *b) {
	long more = 0;
	b[0] = findWin;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	while (more != 0) {
		const int ox = b[1] - b[5] - rFind.x0, oy = b[4] - b[6] + rFind.y0;
		auto F = [&](const Rect &r, uint32_t c) { wimp::Fill(ox + r.x0, oy - r.y1, ox + r.x1, oy - r.y0, c); };
		auto T = [&](int x, const Rect &r, const std::string &s, uint32_t fg, uint32_t bg) {
			wimp::Text(ox + x, oy - (r.y0 + r.y1) / 2, s.c_str(), fg, bg);
		};
		const FindPlaces g = FindGeometry();
		const bool on[4] = { fCase, fWord, fRegex, fSel };
		F(rFind, theme.col[C_BORDER]);
		F({ rFind.x0 + 2, rFind.y0, rFind.x1 - 2, rFind.y1 - 2 }, theme.col[C_PANEL]);
		F({ rFind.x0, rFind.y0, rFind.x0 + 6, rFind.y1 }, theme.col[C_ACCENT]);
		/* an edge round each field (its window is over this one) */
		for (const Rect &f : { g.find, g.repl })
			F({ f.x0 - 2, f.y0 - 2, f.x1 + 2, f.y1 + 2 }, theme.col[C_BORDER]);
		for (int i = 0; i < 4; i++) {
			const uint32_t bg = on[i] ? ChosenBack() : theme.col[C_TAB];
			const uint32_t fg = on[i] ? ChosenInk() : theme.col[C_TABTEXT];
			F(g.tog[i], bg);
			T(g.tog[i].x0 + (g.tog[i].W() - wimp::TextWidth(togText[i])) / 2, g.tog[i], togText[i], fg, bg);
		}
		{
			const std::string n = findCount < 0 ? std::string() : findCount == 0 ? "No results" : findCount >= 2000 ? "2000+ found"
								    : std::to_string(findCount) + " found";
			T(g.count.x0 + 12, g.count, n, findCount == 0 ? theme.tok[T_ERROR].fg : theme.col[C_PANELTEXT], theme.col[C_PANEL]);
		}
		for (int i = 0; i < 5; i++) {
			F(g.btn[i], theme.col[C_TAB]);
			if (i == 4)
				Cross(ox + (g.btn[i].x0 + g.btn[i].x1) / 2, oy - (g.btn[i].y0 + g.btn[i].y1) / 2, theme.col[C_TABACTIVETEXT]);
			else
				T(g.btn[i].x0 + (g.btn[i].W() - wimp::TextWidth(btnText[i])) / 2, g.btn[i], btnText[i],
				  theme.col[C_TABACTIVETEXT], theme.col[C_TAB]);
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

void DrawFrame(int32_t *b) {
	long more = 0;
	b[0] = frameWin;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	const std::vector<Rect> tabs = TabRects();
	while (more != 0) {
		const int ox = b[1] - b[5], oy = b[4] - b[6];
		auto F = [&](const Rect &r, uint32_t c) { wimp::Fill(ox + r.x0, oy - r.y1, ox + r.x1, oy - r.y0, c); };
		auto T = [&](int x, const Rect &r, const std::string &s, uint32_t fg, uint32_t bg) {
			wimp::Text(ox + x, oy - (r.y0 + r.y1) / 2, s.c_str(), fg, bg);
		};
		F({ 0, 0, fs.x1 - fs.x0, fs.y1 - fs.y0 }, theme.col[C_BORDER]);
		/* the toolbar */
		if (settings.toolbar)
			toolbar::Draw(mainTools, MAIN_TOOLS, ox, oy, rTool.W(), ToolState);
		/* the tab bar */
		F(rTabs, theme.col[C_TABBAR]);
		F({ rTabs.x0, rTabs.y1 - 2, rTabs.x1, rTabs.y1 }, theme.col[C_BORDER]);
		for (size_t i = 0; i < tabs.size(); i++) {
			const Doc *d = docs[i].get();
			Rect r = tabs[i];
			if (r.x1 <= rTabs.x0 || r.x0 >= rTabs.x1)
				continue;
			r.x0 = std::max(r.x0, rTabs.x0);
			const bool on = d == Act().doc, other = !on && nPanes == 2 && d == panes[1 - active].doc;
			const uint32_t bg = on || other ? theme.col[C_TABACTIVE] : theme.col[C_TAB];
			const uint32_t fg = on ? theme.col[C_TABACTIVETEXT] : theme.col[C_TABTEXT];
			F(r, bg);
			if (on)
				F({ r.x0, r.y0, r.x1, r.y0 + 4 }, theme.col[C_ACCENT]);
			else
				F({ r.x0, r.y1 - 2, r.x1, r.y1 }, theme.col[C_BORDER]);
			const bool changed = d->kind ? (d->kind->modified && d->kind->modified(d->instance)) : d->dirty;
			std::string title = d->title;
			if (d->kind != nullptr && d->kind->title != nullptr && d->kind->title(d->instance) != nullptr)
				title = d->kind->title(d->instance);
			if (tabs[i].x0 >= rTabs.x0) {
				bool half = false;
				const std::string sprite = DocSprite(d, &half);
				wimp::Sprite(r.x0 + 12, -r.y1 + 4, r.x0 + 52, -r.y0 - 4, sprite.c_str(), half);
				T(r.x0 + 60, r, wimp::Fit(title, r.W() - 116), fg, bg);
			}
			/* a dot while it has changes that are not saved; the cross
			 * on the tab in front and on the one under the pointer */
			if (static_cast<int>(i) == hoverTab || (on && !changed))
				Cross(ox + r.x1 - 30, oy - (r.y0 + r.y1) / 2, theme.col[C_TABTEXT]);
			else if (changed)
				wimp::Dot(ox + r.x1 - 30, oy - (r.y0 + r.y1) / 2, 8, fg);
		}
		/* a plus after the last tab: a new file */
		if (!tabs.empty() && tabs.back().x1 + 56 < rTabs.x1) {
			const int cx = ox + tabs.back().x1 + 30, cy = oy - (rTabs.y0 + 6 + rTabs.y1) / 2;
			wimp::Fill(cx - 10, cy - 1, cx + 10, cy + 1, theme.col[C_TABTEXT]);
			wimp::Fill(cx - 1, cy - 10, cx + 1, cy + 10, theme.col[C_TABTEXT]);
		}
		/* the activity strip: what the side shows */
		{
			static const char *const pictures[4] = { "explorer", "find", "git", "problems" };
			static const char *const panelOf[4] = { nullptr, "Search", "Git", "Problems" };
			F(rAct, theme.col[C_TABBAR]);
			F({ rAct.x1 - 2, rAct.y0, rAct.x1, rAct.y1 }, theme.col[C_BORDER]);
			for (int i = 0; i < 4; i++) {
				const Rect c = { rAct.x0, rAct.y0 + i * ACT_W, rAct.x1 - 2, rAct.y0 + (i + 1) * ACT_W };
				const int pi = panelOf[i] != nullptr ? PanelNamed(panelOf[i]) : -1;
				const bool there = i == 0 || pi >= 0;
				const bool on = i == 0 ? settings.sidebar && sideMode < 0
						: i == 3 ? panelOpen && panelFront == pi
						: settings.sidebar && sideMode == pi && pi >= 0;
				if (on)
					F({ c.x0, c.y0 + 8, c.x0 + 4, c.y1 - 8 }, theme.col[C_ACCENT]);
				Glyph(c.x0 + (c.W() - 44) / 2, -c.y1 + (c.H() - 44) / 2, c.x0 + (c.W() + 44) / 2, -c.y0 - (c.H() - 44) / 2,
				      pictures[i], false, !there);
				if (pi >= 0 && panels[static_cast<size_t>(pi)].badge > 0) {
					const std::string n = std::to_string(std::min(panels[static_cast<size_t>(pi)].badge, 99));
					const int w = std::max(28, wimp::TextWidth(n.c_str()) + 12);
					const Rect bdg = { c.x1 - w - 4, c.y1 - 34, c.x1 - 4, c.y1 - 6 };
					F(bdg, theme.col[C_ACCENT]);
					T(bdg.x0 + (w - wimp::TextWidth(n.c_str())) / 2, bdg, n, theme.col[C_BACK], theme.col[C_ACCENT]);
				}
			}
		}
		/* the name over a panel that is in the side */
		if (rSideHead.W() > 0 && sideMode >= 0 && sideMode < static_cast<int>(panels.size())) {
			F(rSideHead, theme.col[C_SIDEBAR]);
			T(rSideHead.x0 + 20, rSideHead, panels[static_cast<size_t>(sideMode)].panel->name, theme.col[C_SIDEBARTEXT],
			  theme.col[C_SIDEBAR]);
			F({ rSideHead.x0, rSideHead.y1 - 2, rSideHead.x1, rSideHead.y1 }, theme.col[C_BORDER]);
		}
		/* the path of the file in front */
		if (rBread.H() > 0) {
			const std::vector<Crumb> crumbs = Crumbs();
			F(rBread, theme.col[C_BACK]);
			for (size_t i = 0; i < crumbs.size(); i++) {
				const Crumb &c = crumbs[i];
				if (c.r.x1 > rBread.x1 - 20 && c.line < 0)
					break;
				const bool last = i + 1 == crumbs.size() || crumbs[i + 1].line >= 0;
				if (c.line >= 0)
					T(c.r.x0, c.r, wimp::Fit(c.text, std::max(40, rBread.x1 - 20 - c.r.x0)), theme.tok[T_KEYWORD].fg, theme.col[C_BACK]);
				else
					T(c.r.x0, c.r, c.text, last ? theme.col[C_TEXT] : theme.col[C_LINENUMBERS], theme.col[C_BACK]);
				if (i + 1 < crumbs.size()) {
					/* a chevron between two */
					const int cx = ox + c.r.x1 + 18, cy = oy - (c.r.y0 + c.r.y1) / 2;
					wimp::Triangle(cx - 5, cy + 9, cx - 5, cy - 9, cx + 5, cy, theme.col[C_LINENUMBERS]);
					wimp::Triangle(cx - 9, cy + 9, cx - 9, cy - 9, cx + 1, cy, theme.col[C_BACK]);
				}
			}
		}
		/* the status bar: a message at the left, and at the right what
		 * can be clicked: the line, the indent, the line endings */
		F(rStatus, theme.col[C_STATUS]);
		F({ rStatus.x0, rStatus.y0, rStatus.x1, rStatus.y0 + 2 }, theme.col[C_BORDER]);
		{
			int left = rStatus.x0 + 16;
			for (const StatusSeg &g : statusSegs) {
				T(g.r.x0 + 14, rStatus, g.text, theme.col[C_STATUSTEXT], theme.col[C_STATUS]);
				if (g.r.x1 < rStatus.W() / 2)
					left = std::max(left, g.r.x1 + 16);
			}
			int right = rStatus.x1;
			for (const StatusSeg &g : statusSegs)
				if (g.r.x0 > rStatus.W() / 2)
					right = std::min(right, g.r.x0);
			T(left, rStatus, wimp::Fit(statusText, std::max(0, right - left - 32)), theme.col[C_STATUSTEXT], theme.col[C_STATUS]);
		}
		/* the panel strip */
		if (rStrip.W() > 0) {
			int x = rStrip.x0 + 8;
			F(rStrip, theme.col[C_TABBAR]);
			for (size_t i = 0; i < panels.size(); i++) {
				if (SidePanel(i))
					continue;
				std::string name = panels[i].panel->name;
				if (panels[i].badge >= 0)
					name += " " + std::to_string(panels[i].badge);
				const int w = wimp::TextWidth(name.c_str()) + 40;
				const bool on = static_cast<int>(i) == panelFront;
				const Rect r = { x, rStrip.y0, x + w, rStrip.y1 };
				F(r, on ? theme.col[C_PANEL] : theme.col[C_TABBAR]);
				T(x + 20, r, name, on ? theme.col[C_PANELTEXT] : theme.col[C_TABTEXT],
				  on ? theme.col[C_PANEL] : theme.col[C_TABBAR]);
				/* where the strip and the panel are one colour (the dark
				 * theme), a line under the name says which is in front */
				if (on && theme.col[C_PANEL] == theme.col[C_TABBAR])
					F({ r.x0 + 12, r.y1 - 4, r.x1 - 12, r.y1 - 2 }, theme.col[C_ACCENT]);
				x += w + 2;
			}
			Cross(ox + rStrip.x1 - 30, oy - (rStrip.y0 + rStrip.y1) / 2, theme.col[C_TABTEXT]);
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

/* --- the sidebar ----------------------------------------------------------------- */

void AddRows(const std::string &dir, int depth) {
	if (depth > 12 || sideRows.size() > 5000)
		return;
	for (const DirEntry &e : DirRead(dir)) {
		SideRow r;
		r.e = e;
		r.path = dir + "." + e.name;
		r.depth = depth;
		sideRows.push_back(r);
		if (e.dir && openDirs.count(r.path))
			AddRows(r.path, depth + 1);
	}
}

int SideHeight() { return SIDE_HEAD + 4 + static_cast<int>(sideRows.size()) * ROW_H + 8; }

void BuildSidebar() {
	sideRows.clear();
	if (!folder.empty())
		AddRows(folder, 0);
	if (sideWin != 0) {
		wimp::SetExtent(sideWin, 4096, std::max(SideHeight(), rSide.H()));
		wimp::ForceRedraw(sideWin, 0, -1000000, 4096, 0);
	}
}

/* The folder list's heading has small buttons at its right. */
constexpr int SIDE_ACTIONS = 4, SIDE_ACT_W = 52;
const struct { const char *picture, *command, *help; } sideActions[SIDE_ACTIONS] = {
	{ "new", "file.new", "New file. A new, empty tab; save it into the folder with the save box" },
	{ "newfolder", "folder.newdir", "New directory. Type its name; it is made in the folder" },
	{ "refresh", "folder.refresh", "Refresh. Reads the folder again" },
	{ "collapse", "folder.collapse", "Close every directory in the list" },
};

const char *const sideEmpty[] = { "No folder is open.", "", "Drag a folder from a directory", "display onto this window or",
				  "onto the Studio icon on the", "icon bar." };

/* The sidebar: the folder's name over its tree.  A directory has a
 * triangle that turns when it is open; every object has the Filer's own
 * small sprite for its type. */
void DrawSidebar(int32_t *b) {
	long more = 0;
	b[0] = sideWin;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	const Doc *shown = Act().doc;
	const uint32_t back = theme.col[C_SIDEBAR], ink = theme.col[C_SIDEBARTEXT], faint = theme.col[C_LINENUMBERS];
	while (more != 0) {
		const int ox = b[1] - b[5], oy = b[4] - b[6];
		wimp::Fill(b[7], b[8], b[9], b[10], back);
		/* the heading */
		wimp::Text(ox + 20, oy - SIDE_HEAD / 2, folder.empty() ? "Folder" : wimp::Fit(Leaf(folder), rSide.W() - 80 - SIDE_ACTIONS * SIDE_ACT_W).c_str(),
			   folder.empty() ? faint : ink, back);
		wimp::Fill(ox, oy - SIDE_HEAD, ox + 4096, oy - SIDE_HEAD + 2, theme.col[C_BORDER]);
		/* small actions at the heading's right: new file, new
		 * directory, refresh, close every directory */
		for (int i = 0; i < SIDE_ACTIONS; i++) {
			const int x1 = rSide.W() - SIDE_SCROLL - 8 - (SIDE_ACTIONS - 1 - i) * SIDE_ACT_W;
			Glyph(x1 - SIDE_ACT_W, -SIDE_HEAD + 6, x1, -6, sideActions[i].picture, false, folder.empty() && i != 0);
		}
		if (folder.empty()) {
			for (int i = 0; i < 6; i++)
				wimp::Text(ox + 20, oy - SIDE_HEAD - 40 - i * 40, sideEmpty[i], faint, back);
		}
		const int top = oy - SIDE_HEAD - 4;
		const int firstRow = std::max(0, (top - b[10]) / ROW_H), lastRow = (top - b[8]) / ROW_H;
		for (int row = firstRow; row <= lastRow && row < static_cast<int>(sideRows.size()); row++) {
			const int y1 = top - row * ROW_H, y0 = y1 - ROW_H, mid = (y0 + y1) / 2;
			const SideRow &r = sideRows[static_cast<size_t>(row)];
			const bool sel = shown != nullptr && !shown->path.empty() && shown->path == r.path;
			const uint32_t bg = sel ? theme.col[C_SIDEBARSEL] : back;
			const int x = ox + 12 + r.depth * SIDE_INDENT;
			if (sel)
				wimp::Fill(ox, y0, ox + 4096, y1, bg);
			const bool open = r.e.dir && openDirs.count(r.path) != 0;
			if (r.e.dir) {
				if (open)
					wimp::Triangle(x + 2, mid + 6, x + 18, mid + 6, x + 10, mid - 6, faint);
				else
					wimp::Triangle(x + 4, mid + 10, x + 4, mid - 10, x + 16, mid, faint);
			}
			bool half = false;
			const std::string sprite = TypeSprite(r.e, open, &half);
			wimp::Sprite(x + 24 - ox, y0 - oy, x + 24 + 40 - ox, y1 - oy, sprite.c_str(), half);
			wimp::Text(x + 24 + 48, mid, r.e.name.c_str(), ink, bg);
			for (const FileState &st : fileStates)
				if (strcasecmp(st.path.c_str(), r.path.c_str()) == 0) {
					static const Tok tok[7] = { T_DEFAULT, T_ERROR, T_NUMBER, T_COMMENT, T_STRING, T_KEYWORD, T_ERROR };
					wimp::Text(ox + rSide.W() - SIDE_SCROLL - 36, mid, st.letter.c_str(),
						   theme.tok[tok[st.kind >= 1 && st.kind <= 6 ? st.kind : 0]].fg, bg);
					break;
				}
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

void OpenPalette(PalMode mode, const std::string &text = std::string());

void ShowMenu(int x, int y);
void SideClick(const int32_t *b) {
	wimp::State s {};
	if (!wimp::GetState(sideWin, s))
		return;
	if (b[2] & 2) {
		/* the window's one menu: Folder > has Refresh and Close folder */
		ShowMenu(b[0], b[1]);
		return;
	}
	{
		const int hx = b[0] - (s.x0 - s.sx), hy = (s.y1 - s.sy) - b[1];
		if (hy >= 0 && hy < SIDE_HEAD)
			for (int i = 0; i < SIDE_ACTIONS; i++) {
				const int x1 = rSide.W() - SIDE_SCROLL - 8 - (SIDE_ACTIONS - 1 - i) * SIDE_ACT_W;
				if (hx >= x1 - SIDE_ACT_W && hx < x1 && (i == 0 || !folder.empty())) {
					frame::Do(sideActions[i].command);
					return;
				}
			}
	}
	if (folder.empty())
		return;                                 /* a folder is dragged here: there is nothing to click */
	const int y = (s.y1 - s.sy) - b[1] - SIDE_HEAD - 4;
	const int row = y < 0 ? -1 : y / ROW_H;
	if (row < 0 || row >= static_cast<int>(sideRows.size()))
		return;
	const SideRow r = sideRows[static_cast<size_t>(row)];
	if (r.e.dir) {
		if (openDirs.count(r.path))
			openDirs.erase(r.path);
		else
			openDirs.insert(r.path);
		BuildSidebar();
	} else
		frame::OpenFile(r.path);
}

void ScanFolder(const std::string &dir, const std::string &rel, int depth) {
	if (depth > 10 || folderFiles.size() >= 6000)
		return;
	for (const DirEntry &e : DirRead(dir)) {
		const std::string r = rel.empty() ? e.name : rel + "." + e.name;
		if (e.dir) {
			if (e.name == "o" || e.name == "work" || e.name == "/git" || e.name == ".git")
				continue;
			ScanFolder(dir + "." + e.name, r, depth + 1);
		} else if (folderFiles.size() < 6000)
			folderFiles.push_back(r);
	}
}

/* --- marks from the parts -------------------------------------------------------- */

void ApplyMarks(Pane &p) {
	if (p.doc == nullptr || p.doc->kind != nullptr || p.doc->path.empty())
		return;
	View &v = *p.view;
	for (int k = 0; k < MARK_KINDS; k++)
		v.Send(SCI_MARKERDELETEALL, static_cast<uptr_t>(MARK_PART + k));
	v.Send(SCI_SETINDICATORCURRENT, INDIC_PART);
	v.Send(SCI_INDICATORCLEARRANGE, 0, v.Send(SCI_GETLENGTH));
	for (const Mark &m : marks) {
		if (strcasecmp(m.path.c_str(), p.doc->path.c_str()) != 0 || m.line < 1 || m.kind < 1 || m.kind > MARK_KINDS)
			continue;
		const uptr_t line = static_cast<uptr_t>(m.line - 1);
		v.Send(SCI_MARKERADD, line, MARK_PART + m.kind - 1);
		if (m.kind <= STUDIO_MARK_WARNING) {
			const sptr_t a = v.Send(SCI_GETLINEINDENTPOSITION, line), e = v.Send(SCI_GETLINEENDPOSITION, line);
			if (e > a)
				v.Send(SCI_INDICATORFILLRANGE, static_cast<uptr_t>(a), e - a);
		}
	}
}

/* --- find and replace ------------------------------------------------------------ */

std::string InputText(Input &in) {
	const sptr_t n = in.view->Send(SCI_GETLENGTH);
	const char *t = reinterpret_cast<const char *>(in.view->Send(SCI_GETCHARACTERPOINTER));
	std::string s(t, static_cast<size_t>(n));
	const size_t nl = s.find_first_of("\r\n");
	if (nl != std::string::npos)
		s.resize(nl);
	return s;
}

void SetInput(Input &in, const std::string &text) {
	in.view->Send(SCI_SETTEXT, 0, S(text.c_str()));
	in.view->Send(SCI_SELECTALL);
}

int FindFlags() {
	return (fCase ? SCFIND_MATCHCASE : 0) | (fWord ? SCFIND_WHOLEWORD : 0) |
	       (fRegex ? SCFIND_REGEXP | SCFIND_CXX11REGEX : 0);
}

/* Search a range for the find field's text; the match is the target. */
sptr_t Search(View &v, sptr_t from, sptr_t to) {
	const std::string what = InputText(findIn);
	if (what.empty())
		return -1;
	v.Send(SCI_SETSEARCHFLAGS, static_cast<uptr_t>(FindFlags()));
	v.Send(SCI_SETTARGETRANGE, static_cast<uptr_t>(from), to);
	return v.Send(SCI_SEARCHINTARGET, what.size(), S(what.c_str()));
}

void MarkAll() {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	View &v = *p.view;
	const sptr_t length = v.Send(SCI_GETLENGTH);
	v.Send(SCI_SETINDICATORCURRENT, INDIC_FIND);
	v.Send(SCI_INDICATORCLEARRANGE, 0, length);
	if (!findOpen || p.doc->large)
		return;
	int found = 0;
	sptr_t at = 0;
	findCount = -1;
	wimp::ForceRedraw(findWin, 0, -8192, 8192, 0);
	if (InputText(findIn).empty())
		return;
	while (found < 2000 && at <= length && Search(v, at, length) >= 0) {
		const sptr_t a = v.Send(SCI_GETTARGETSTART), e = v.Send(SCI_GETTARGETEND);
		if (e > a)
			v.Send(SCI_INDICATORFILLRANGE, static_cast<uptr_t>(a), e - a);
		at = e > a ? e : e + 1;
		found++;
	}
	findCount = found;
	if (!InputText(findIn).empty())
		frame::Status(found == 0 ? "Not found" : found >= 2000 ? "2000 or more matches"
								       : std::to_string(found) + (found == 1 ? " match" : " matches"));
}

bool FindNext(bool forward) {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return false;
	View &v = *p.view;
	const sptr_t length = v.Send(SCI_GETLENGTH);
	const sptr_t a = v.Send(SCI_GETSELECTIONSTART), e = v.Send(SCI_GETSELECTIONEND);
	sptr_t at = forward ? Search(v, e, length) : Search(v, a, 0);
	if (at < 0)
		at = forward ? Search(v, 0, length) : Search(v, length, 0);         /* round the end */
	if (at < 0) {
		frame::Status("Not found");
		return false;
	}
	const sptr_t ts = v.Send(SCI_GETTARGETSTART), te = v.Send(SCI_GETTARGETEND);
	v.Send(SCI_SETSEL, static_cast<uptr_t>(ts), te);
	v.Send(SCI_SCROLLCARET);
	return true;
}

void ReplaceOne() {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	View &v = *p.view;
	const sptr_t a = v.Send(SCI_GETSELECTIONSTART), e = v.Send(SCI_GETSELECTIONEND);
	const std::string with = InputText(replIn);
	if (e > a && Search(v, a, e) == a && v.Send(SCI_GETTARGETEND) == e) {
		const sptr_t n = v.Send(fRegex ? SCI_REPLACETARGETRE : SCI_REPLACETARGET, with.size(), S(with.c_str()));
		v.Send(SCI_SETSEL, static_cast<uptr_t>(a + n), a + n);
	}
	FindNext(true);
}

void ReplaceAll() {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	View &v = *p.view;
	const std::string with = InputText(replIn);
	sptr_t at = 0, end = v.Send(SCI_GETLENGTH);
	if (fSel && v.Send(SCI_GETSELECTIONEND) > v.Send(SCI_GETSELECTIONSTART)) {
		at = v.Send(SCI_GETSELECTIONSTART);
		end = v.Send(SCI_GETSELECTIONEND);
	}
	int count = 0;
	v.Send(SCI_BEGINUNDOACTION);
	while (at <= end && Search(v, at, end) >= 0) {
		const sptr_t ts = v.Send(SCI_GETTARGETSTART), te = v.Send(SCI_GETTARGETEND);
		const sptr_t n = v.Send(fRegex ? SCI_REPLACETARGETRE : SCI_REPLACETARGET, with.size(), S(with.c_str()));
		end += n - (te - ts);
		at = ts + n + (te == ts ? 1 : 0);
		count++;
	}
	v.Send(SCI_ENDUNDOACTION);
	frame::Status(std::to_string(count) + (count == 1 ? " replacement" : " replacements"));
}

void OpenFind() {
	Pane &p = Act();
	if (p.doc != nullptr && p.doc->kind == nullptr) {
		/* the selection, if it is within a line, is what to find */
		View &v = *p.view;
		const sptr_t a = v.Send(SCI_GETSELECTIONSTART), e = v.Send(SCI_GETSELECTIONEND);
		if (e > a && e - a < 200 &&
		    v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(a)) == v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(e))) {
			std::string sel(static_cast<size_t>(e - a), 0);
			for (sptr_t i = a; i < e; i++)
				sel[static_cast<size_t>(i - a)] = static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(i)));
			SetInput(findIn, sel);
		}
	}
	findOpen = true;
	Layout();
	findIn.view->Send(SCI_SELECTALL);
	wimp::SetCaret(findIn.win);
	MarkAll();
}

void FocusEditor() {
	Pane &p = Act();
	if (p.doc != nullptr && p.doc->kind == nullptr)
		wimp::SetCaret(p.win);
}

void CloseFind() {
	findOpen = false;
	MarkAll();
	Layout();
	FocusEditor();
}

/* --- the palette ----------------------------------------------------------------- */

int Score(const std::string &text, const std::string &query) {
	if (query.empty())
		return 1;
	auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
	/* the query as it stands scores by how early it is; else its
	 * characters in order, anywhere */
	for (size_t i = 0; i + query.size() <= text.size(); i++) {
		size_t k = 0;
		while (k < query.size() && low(text[i + k]) == low(query[k]))
			k++;
		if (k == query.size())
			return 10000 - static_cast<int>(i) * 4 - static_cast<int>(text.size());
	}
	size_t k = 0;
	for (size_t i = 0; i < text.size() && k < query.size(); i++)
		if (low(text[i]) == low(query[k]))
			k++;
	return k == query.size() ? 1000 - static_cast<int>(text.size()) : 0;
}

void PaletteFilter() {
	const std::string q = InputText(palIn);
	palItems.clear();
	palSel = palTop = 0;
	if (palMode == PAL_COMMANDS) {
		const std::vector<Command> &all = Commands();
		for (size_t i = 0; i < all.size(); i++) {
			const int s = Score(all[i].name, q);
			if (s > 0) {
				const int key = settings.keymap == "Modern" ? all[i].modernKey : all[i].editKey;
				palItems.push_back({ all[i].name, key ? KeyName(key) : std::string(), static_cast<int>(i), s });
			}
		}
	} else if (palMode == PAL_FILES) {
		for (size_t i = 0; i < folderFiles.size(); i++) {
			const int leaf = Score(Leaf(folderFiles[i]), q), whole = Score(folderFiles[i], q);
			const int s = std::max(leaf > 0 ? leaf + 5000 : 0, whole);
			if (s > 0)
				palItems.push_back({ Leaf(folderFiles[i]), Parent(folderFiles[i]), static_cast<int>(i), s });
		}
	} else if (palMode == PAL_LINE)
		palItems.push_back({ q.empty() ? "Type a line number" : "Go to line " + q, "", 0, 1 });
	else if (palMode == PAL_NEWDIR)
		palItems.push_back({ "Name of the new directory in " + Leaf(folder) + ", then Return", "", 0, 1 });
	else if (palMode == PAL_OPEN)
		/* F2, "Load named document" (SG p70); the words are Edit's txt69 */
		palItems.push_back({ "Name of new file: type its full name, then Return", "", 0, 1 });
	std::stable_sort(palItems.begin(), palItems.end(), [](const PalItem &a, const PalItem &b) { return a.score > b.score; });
	if (palItems.size() > 200)
		palItems.resize(200);
	Layout();
}

void OpenPalette(PalMode mode, const std::string &text) {
	if (mode == PAL_FILES && !folderScanned) {
		folderFiles.clear();
		if (!folder.empty())
			ScanFolder(folder, "", 0);
		folderScanned = true;
	}
	palMode = mode;
	SetInput(palIn, text);
	palIn.view->Send(SCI_GOTOPOS, static_cast<uptr_t>(text.size()));
	PaletteFilter();
	wimp::SetCaret(palIn.win);
}

void ClosePalette() {
	if (palMode == PAL_NONE)
		return;
	palMode = PAL_NONE;
	Layout();
	FocusEditor();
}

void PaletteAccept() {
	const PalMode mode = palMode;
	const std::string q = InputText(palIn);
	const PalItem item = palSel < static_cast<int>(palItems.size()) ? palItems[static_cast<size_t>(palSel)] : PalItem();
	const bool any = !palItems.empty();
	ClosePalette();
	Pane &p = Act();
	if (mode == PAL_COMMANDS && any) {
		Commands()[static_cast<size_t>(item.index)].run();
	} else if (mode == PAL_FILES && any) {
		frame::OpenFile(folder + "." + folderFiles[static_cast<size_t>(item.index)]);
	} else if (mode == PAL_LINE && p.doc != nullptr && p.doc->kind == nullptr) {
		const long line = atol(q.c_str());
		if (line > 0) {
			p.view->Send(SCI_ENSUREVISIBLEENFORCEPOLICY, static_cast<uptr_t>(line - 1));
			p.view->Send(SCI_GOTOLINE, static_cast<uptr_t>(line - 1));
		}
	} else if (mode == PAL_NEWDIR && !q.empty() && !folder.empty()) {
		const std::string dir = folder + "." + q;
		if (_swix(OS_File, _INR(0, 1) | _IN(4), 8L, dir.c_str(), 0L) != nullptr) {
			const _kernel_oserror *e = _kernel_last_oserror();
			frame::Status(std::string("Not made: ") + (e != nullptr ? e->errmess : "the directory could not be made"));
		} else {
			folderScanned = false;
			BuildSidebar();
		}
	} else if (mode == PAL_OPEN && !q.empty()) {
		int type = 0;
		if (!FileInfo(q, &type, nullptr, nullptr) || type == 0)
			frame::Status("'" + q + "' is not there");
		else if (type == 2)
			frame::OpenFolder(q);
		else
			frame::OpenFile(q);
	}
}

void DrawPalette(int32_t *b) {
	long more = 0;
	b[0] = palListWin;
	if (_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), b, &more) != nullptr)
		return;
	while (more != 0) {
		const int ox = b[1] - b[5] + PAL_EDGE, oy = b[4] - b[6] - PAL_EDGE - INPUT_H, w = b[3] - b[1] - 2 * PAL_EDGE;
		wimp::Fill(b[7], b[8], b[9], b[10], theme.col[C_SCROLLBAR]);
		wimp::Fill(b[1] + PAL_EDGE, b[2] + PAL_EDGE, b[3] - PAL_EDGE, b[4] - PAL_EDGE, theme.col[C_PANEL]);
		for (int row = 0; row < PAL_ROWS && palTop + row < static_cast<int>(palItems.size()); row++) {
			const PalItem &it = palItems[static_cast<size_t>(palTop + row)];
			const bool sel = palTop + row == palSel;
			const uint32_t bg = sel ? ChosenBack() : theme.col[C_PANEL];
			const uint32_t fg = sel ? ChosenInk() : theme.col[C_PANELTEXT];
			const int y1 = oy - row * ROW_H, y0 = y1 - ROW_H;
			if (sel)
				wimp::Fill(ox, y0, ox + w, y1, bg);
			const int dw = it.detail.empty() ? 0 : wimp::TextWidth(it.detail.c_str()) + 32;
			wimp::Text(ox + 16, (y0 + y1) / 2, wimp::Fit(it.text, w - 32 - std::min(dw, w / 2)).c_str(), fg, bg);
			if (dw > 0 && dw < w / 2)
				wimp::Text(ox + w - dw + 16, (y0 + y1) / 2, it.detail.c_str(), sel ? fg : theme.col[C_LINENUMBERS], bg);
		}
		if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), b, &more) != nullptr)
			break;
	}
}

void PaletteMove(int by) {
	if (palItems.empty())
		return;
	palSel = std::clamp(palSel + by, 0, static_cast<int>(palItems.size()) - 1);
	if (palSel < palTop)
		palTop = palSel;
	if (palSel >= palTop + PAL_ROWS)
		palTop = palSel - PAL_ROWS + 1;
	wimp::ForceRedraw(palListWin, 0, -8192, 8192, 0);
}

/* --- what the editor does as you type -------------------------------------------- */

sptr_t autoClosed = -1;                 /* where the closer put in for the person is */

std::string Range(View &v, sptr_t a, sptr_t e) {
	std::string s(static_cast<size_t>(std::max<sptr_t>(e - a, 0)), 0);
	for (sptr_t i = a; i < e; i++)
		s[static_cast<size_t>(i - a)] = static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(i)));
	return s;
}

/* Level 1: the language's keywords and the words in the file; and what
 * the parts' sources give (levels 2 and 3: parts/tabkind.h). */
void Complete(Pane &p, bool asked) {
	View &v = *p.view;
	const sptr_t pos = v.Send(SCI_GETCURRENTPOS);
	const sptr_t start = v.Send(SCI_WORDSTARTPOSITION, static_cast<uptr_t>(pos), 1);
	const sptr_t len = pos - start;
	if (len < (asked ? 1 : 2) || len > 60) {
		if (v.Send(SCI_AUTOCACTIVE))
			v.Send(SCI_AUTOCCANCEL);
		return;
	}
	const std::string prefix = Range(v, start, pos);
	std::set<std::string> words;
	if (p.doc->lang != nullptr)
		for (const char *list : p.doc->lang->keywords) {
			const char *q = list;
			while (*q) {
				const char *e = q;
				while (*e && *e != ' ')
					e++;
				if (static_cast<size_t>(e - q) > prefix.size() && strncmp(q, prefix.c_str(), prefix.size()) == 0)
					words.insert(std::string(q, static_cast<size_t>(e - q)));
				q = *e ? e + 1 : e;
			}
		}
	const sptr_t length = v.Send(SCI_GETLENGTH);
	const sptr_t from = std::max<sptr_t>(0, pos - 200000), to = std::min(length, pos + 200000);
	v.Send(SCI_SETSEARCHFLAGS, SCFIND_WORDSTART | SCFIND_MATCHCASE);
	sptr_t at = from;
	for (int hits = 0; hits < 400 && at < to; hits++) {
		v.Send(SCI_SETTARGETRANGE, static_cast<uptr_t>(at), to);
		if (v.Send(SCI_SEARCHINTARGET, prefix.size(), S(prefix.c_str())) < 0)
			break;
		const sptr_t ws = v.Send(SCI_GETTARGETSTART);
		const sptr_t we = v.Send(SCI_WORDENDPOSITION, static_cast<uptr_t>(ws), 1);
		if (ws != start && we - ws > len && we - ws < 80)
			words.insert(Range(v, ws, we));
		at = std::max(we, ws + 1);
	}
	static char more[8192];
	for (const studio_completion *c : completions) {
		if (c->complete == nullptr)
			continue;
		more[0] = 0;
		c->complete(c->data, p.doc->lang ? p.doc->lang->name : "", p.doc->path.c_str(), prefix.c_str(), more, sizeof more);
		more[sizeof more - 1] = 0;
		for (char *w = strtok(more, "\n"); w != nullptr; w = strtok(nullptr, "\n"))
			if (*w)
				words.insert(w);
	}
	if (words.empty()) {
		if (v.Send(SCI_AUTOCACTIVE))
			v.Send(SCI_AUTOCCANCEL);
		return;
	}
	std::string list;
	for (const std::string &w : words) {
		if (!list.empty())
			list += '\n';
		list += w;
	}
	v.Send(SCI_AUTOCSHOW, static_cast<uptr_t>(len), S(list.c_str()));
}

void CharAdded(Pane &p, int ch) {
	View &v = *p.view;
	if (p.doc == nullptr || p.doc->large)
		return;
	const sptr_t pos = v.Send(SCI_GETCURRENTPOS);
	if (ch == '\n' || ch == '\r') {
		const sptr_t line = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos));
		if (line > 0 && !(ch == '\n' && v.Send(SCI_GETEOLMODE) == SC_EOL_CR)) {
			sptr_t indent = v.Send(SCI_GETLINEINDENTATION, static_cast<uptr_t>(line - 1));
			sptr_t e = v.Send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(line - 1));
			const sptr_t s = v.Send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line - 1));
			char last = 0;
			while (e > s) {
				last = static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(e - 1)));
				if (last != ' ' && last != '\t')
					break;
				e--;
			}
			const bool python = p.doc->lang != nullptr && strcmp(p.doc->lang->name, "Python") == 0;
			if (e > s && (last == '{' || (python && last == ':')))
				indent += v.Send(SCI_GETTABWIDTH);
			if (indent > 0) {
				v.Send(SCI_SETLINEINDENTATION, static_cast<uptr_t>(line), indent);
				v.Send(SCI_GOTOPOS, static_cast<uptr_t>(v.Send(SCI_GETLINEINDENTPOSITION, static_cast<uptr_t>(line))));
			}
		}
		autoClosed = -1;
		return;
	}
	if (settings.autoClose && v.Send(SCI_GETSELECTIONS) == 1) {
		static const char open[] = "([{\"'", shut[] = ")]}\"'";
		const char next = static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(pos)));
		const char *closer = ch < 128 && ch > 0 ? strchr(shut, ch) : nullptr;
		if (closer != nullptr && autoClosed == pos - 1 && next == ch) {
			/* typed the closer that is already there: keep one */
			v.Send(SCI_DELETERANGE, static_cast<uptr_t>(pos), 1);
			autoClosed = -1;
			return;
		}
		const char *opener = ch < 128 && ch > 0 ? strchr(open, ch) : nullptr;
		const bool quote = ch == '"' || ch == '\'';
		const char before = pos >= 2 ? static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(pos - 2))) : ' ';
		const bool room = next == 0 || next == ' ' || next == '\t' || next == '\n' || next == '\r' || next == ')' ||
				  next == ']' || next == '}' || next == ';' || next == ',';
		if (opener != nullptr && room && !(quote && (isalnum(static_cast<unsigned char>(before)) || before == '\\'))) {
			const char text[2] = { shut[opener - open], 0 };
			v.Send(SCI_INSERTTEXT, static_cast<uptr_t>(pos), S(text));
			autoClosed = pos;
		} else if (autoClosed >= 0)
			autoClosed = autoClosed >= pos - 1 ? autoClosed + 1 : -1;
	}
	if (ch == '(') {
		const sptr_t we = pos - 1, ws = v.Send(SCI_WORDSTARTPOSITION, static_cast<uptr_t>(we), 1);
		if (we > ws) {
			const std::string word = Range(v, ws, we);
			for (const studio_completion *c : completions) {
				const char *tip = c->calltip ? c->calltip(c->data, p.doc->lang ? p.doc->lang->name : "", word.c_str()) : nullptr;
				if (tip != nullptr && *tip) {
					v.Send(SCI_CALLTIPSHOW, static_cast<uptr_t>(pos), S(tip));
					break;
				}
			}
		}
	} else if (ch == ',' && pos >= 4 && v.Send(SCI_GETCHARAT, static_cast<uptr_t>(pos - 2)) == '"') {
		/* SYS "Wimp_Poll", : the registers */
		sptr_t ws = pos - 2;
		while (ws > 0 && v.Send(SCI_GETCHARAT, static_cast<uptr_t>(ws - 1)) != '"' && pos - ws < 64)
			ws--;
		const std::string word = Range(v, ws, pos - 2);
		for (const studio_completion *c : completions) {
			const char *tip = c->calltip && !word.empty() ? c->calltip(c->data, p.doc->lang ? p.doc->lang->name : "", word.c_str()) : nullptr;
			if (tip != nullptr && *tip) {
				v.Send(SCI_CALLTIPSHOW, static_cast<uptr_t>(pos), S(tip));
				break;
			}
		}
	} else if (ch == ')' && v.Send(SCI_CALLTIPACTIVE))
		v.Send(SCI_CALLTIPCANCEL);
	if (settings.autoComplete && ch < 128 && (isalnum(ch) || ch == '_'))
		Complete(p, false);
}

/* Which of a language's styles are code: a bracket in a comment or a
 * string is not counted or coloured. */
const std::array<bool, 256> &CodeStyles(View &v, const Language *lang) {
	static std::map<const Language *, std::array<bool, 256>> known;
	const auto at = known.find(lang);
	if (at != known.end())
		return at->second;
	std::array<bool, 256> code;
	code.fill(true);
	const int named = static_cast<int>(v.Send(SCI_GETNAMEDSTYLES));
	for (int style = 0; style < 128; style++) {
		char tags[256] = "";
		if (style < named && v.Send(SCI_TAGSOFSTYLE, static_cast<uptr_t>(style), 0) < static_cast<sptr_t>(sizeof tags))
			v.Send(SCI_TAGSOFSTYLE, static_cast<uptr_t>(style), reinterpret_cast<sptr_t>(tags));
		const Tok t = TokOfStyle(lang, style, tags);
		code[static_cast<size_t>(style)] = t != T_COMMENT && t != T_STRING;
	}
	return known.emplace(lang, code).first->second;
}

void ClearBrackets(View &v) {
	const sptr_t length = v.Send(SCI_GETLENGTH);
	for (int k = 0; k < BRACKET_COLOURS; k++) {
		v.Send(SCI_SETINDICATORCURRENT, static_cast<uptr_t>(INDIC_BRACKET + k));
		v.Send(SCI_INDICATORCLEARRANGE, 0, length);
	}
}

/* Brackets in three colours by how deep they are (13), for the lines in
 * sight: the depth is counted from the top of the text, and only what is
 * wrongly coloured is changed, so that nothing is repainted when nothing
 * has moved. */
void BracketColours(Pane &p) {
	constexpr sptr_t MOST = 1 << 20;
	View &v = *p.view;
	const Doc *d = p.doc;
	if (d == nullptr || d->kind != nullptr || d->large || d->lang == nullptr || !settings.bracketColours)
		return;
	const sptr_t length = v.Send(SCI_GETLENGTH);
	if (length == 0 || length > MOST)
		return;
	const sptr_t top = v.Send(SCI_GETFIRSTVISIBLELINE);
	const sptr_t firstLine = v.Send(SCI_DOCLINEFROMVISIBLE, static_cast<uptr_t>(top));
	const sptr_t lastLine = v.Send(SCI_DOCLINEFROMVISIBLE, static_cast<uptr_t>(top + v.Send(SCI_LINESONSCREEN) + 1));
	const sptr_t start = v.Send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(firstLine));
	const sptr_t end = std::min(length, v.Send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(lastLine)));
	if (start < 0 || end <= start)
		return;
	if (v.Send(SCI_GETENDSTYLED) < end)
		v.Send(SCI_COLOURISE, static_cast<uptr_t>(v.Send(SCI_GETENDSTYLED)), end);
	const std::array<bool, 256> &code = CodeStyles(v, d->lang);
	const char *text = reinterpret_cast<const char *>(v.Send(SCI_GETRANGEPOINTER, 0, end));
	if (text == nullptr)
		return;
	auto isCode = [&](sptr_t at) { return code[static_cast<size_t>(v.Send(SCI_GETSTYLEAT, static_cast<uptr_t>(at)) & 255)]; };
	long depth = 0;
	std::vector<std::pair<sptr_t, int>> want;       /* a bracket in sight and its colour */
	for (sptr_t at = 0; at < end; at++) {
		const char c = text[at];
		const bool open = c == '(' || c == '[' || c == '{', close = c == ')' || c == ']' || c == '}';
		if ((!open && !close) || !isCode(at))
			continue;
		if (close && depth > 0)
			depth--;
		if (at >= start)
			want.push_back({ at, static_cast<int>(depth % BRACKET_COLOURS) });
		if (open)
			depth++;
	}
	for (int k = 0; k < BRACKET_COLOURS; k++) {
		const uptr_t ind = static_cast<uptr_t>(INDIC_BRACKET + k);
		bool current = false;
		auto use = [&] {
			if (!current)
				v.Send(SCI_SETINDICATORCURRENT, ind);
			current = true;
		};
		/* what has this colour and should not: a bracket that changed
		 * depth, a letter typed beside one */
		size_t w = 0;
		for (sptr_t at = start; at < end;) {
			const bool on = v.Send(SCI_INDICATORVALUEAT, ind, at) != 0;
			sptr_t runEnd = v.Send(SCI_INDICATOREND, ind, at);
			if (runEnd <= at || runEnd > end)
				runEnd = end;
			if (on)
				for (sptr_t q = at; q < runEnd; q++) {
					while (w < want.size() && want[w].first < q)
						w++;
					if (w >= want.size() || want[w].first != q || want[w].second != k) {
						use();
						v.Send(SCI_INDICATORCLEARRANGE, static_cast<uptr_t>(q), 1);
					}
				}
			at = runEnd;
		}
		for (const auto &b : want)
			if (b.second == k && v.Send(SCI_INDICATORVALUEAT, ind, b.first) == 0) {
				use();
				v.Send(SCI_INDICATORFILLRANGE, static_cast<uptr_t>(b.first), 1);
			}
	}
}

/* The line that opens the block the top line of the text is in: the
 * nearest fold header above the top of the view (a brace alone on its
 * line is the line before's). */
void EnclosingBlock(Pane &p) {
	std::string text;
	long line = -1;
	const Doc *d = p.doc;
	if (d != nullptr && d->kind == nullptr && !d->large && settings.stickyScroll) {
		View &v = *p.view;
		const sptr_t top = v.Send(SCI_DOCLINEFROMVISIBLE, static_cast<uptr_t>(v.Send(SCI_GETFIRSTVISIBLELINE)));
		sptr_t parent = top > 0 ? v.Send(SCI_GETFOLDPARENT, static_cast<uptr_t>(top)) : -1;
		/* the line at the top may itself open a block: its own parent then */
		while (parent >= top)
			parent = v.Send(SCI_GETFOLDPARENT, static_cast<uptr_t>(parent));
		auto lineText = [&](sptr_t l) {
			std::string s;
			const sptr_t n = v.Send(SCI_LINELENGTH, static_cast<uptr_t>(l));
			if (n <= 0 || n > 4000)
				return s;
			s.resize(static_cast<size_t>(n));
			v.Send(SCI_GETLINE, static_cast<uptr_t>(l), reinterpret_cast<sptr_t>(s.data()));
			std::string out;
			bool space = false;
			for (char c : s) {
				if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
					space = !out.empty();
					continue;
				}
				if (space)
					out += ' ';
				space = false;
				out += c;
			}
			return out;
		};
		if (parent >= 0) {
			sptr_t at = parent;
			text = lineText(at);
			if ((text == "{" || text.empty()) && at > 0)
				text = lineText(--at);
			while (!text.empty() && (text.back() == '{' || text.back() == ' '))
				text.pop_back();
			if (text.size() > 120)
				text.resize(120);
			line = static_cast<long>(at);
		}
	}
	if (text != contextText || line != contextLine) {
		contextText = text;
		contextLine = line;
		RedrawPlace(rBread);
	}
}

void BraceMatch(Pane &p) {
	View &v = *p.view;
	if (p.doc == nullptr || p.doc->large)
		return;
	const sptr_t pos = v.Send(SCI_GETCURRENTPOS);
	sptr_t at = -1;
	for (sptr_t q = pos - 1; q <= pos && at < 0; q++) {
		const char c = q >= 0 ? static_cast<char>(v.Send(SCI_GETCHARAT, static_cast<uptr_t>(q))) : 0;
		if (c != 0 && strchr("()[]{}", c) != nullptr)
			at = q;
	}
	if (at < 0) {
		v.Send(SCI_BRACEHIGHLIGHT, static_cast<uptr_t>(-1), -1);
		return;
	}
	const sptr_t other = v.Send(SCI_BRACEMATCH, static_cast<uptr_t>(at), 0);
	if (other >= 0)
		v.Send(SCI_BRACEHIGHLIGHT, static_cast<uptr_t>(at), other);
	else
		v.Send(SCI_BRACEBADLIGHT, static_cast<uptr_t>(at));
}

void Notify(int index, const NotificationData &n) {
	Pane &p = panes[index];
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	switch (static_cast<int>(n.nmhdr.code)) {
	case SCN_SAVEPOINTREACHED:
	case SCN_SAVEPOINTLEFT:
		p.doc->dirty = static_cast<int>(n.nmhdr.code) == SCN_SAVEPOINTLEFT;
		dirtyTabs = true;
		break;
	case SCN_UPDATEUI:
		dirtyStatus = true;
		if (static_cast<int>(n.updated) & (SC_UPDATE_V_SCROLL | SC_UPDATE_CONTENT))
			dirtyContext = true;
		if (static_cast<int>(n.updated) & (SC_UPDATE_V_SCROLL | SC_UPDATE_CONTENT))
			dirtyMap = true;
		BraceMatch(p);
		break;
	case SCN_MODIFIED:
		dirtyMap = true;
		break;
	case SCN_CHARADDED:
		CharAdded(p, n.ch);
		break;
	case SCN_MARGINCLICK:
		if (n.margin == 1) {
			const uptr_t line = static_cast<uptr_t>(p.view->Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(n.position)));
			/* The Debug panel's breakpoint, if it takes the click. */
			if (marginClick != nullptr && p.doc != nullptr && !p.doc->path.empty() &&
			    marginClick(p.doc->path.c_str(), static_cast<int>(line) + 1))
				break;
			if (p.view->Send(SCI_MARKERGET, line) & (1 << MARK_BOOKMARK))
				p.view->Send(SCI_MARKERDELETE, line, MARK_BOOKMARK);
			else
				p.view->Send(SCI_MARKERADD, line, MARK_BOOKMARK);
		}
		break;
	default:
		break;
	}
}

/* --- clicks ---------------------------------------------------------------------- */

/* The window's menu: one tree, the same wherever Menu is pressed in the
 * window, with everything the program does in it (SG p35).  Its top is
 * 5.30 Edit's (Messages txt11 to txt17: Misc, Save, Select, Edit,
 * Display) and Edit's items keep Edit's names and order; what Edit has
 * not got comes after them, in submenus (Doc.Plans.DevTools 12.3). */
wimp::MenuTree winMenu;
bool winMenuUp = false;
bool popupMenu = false;                         /* winMenu is a status bar item's pop-up, not the window's */

/* A command's key as a RISC OS menu writes it after the item: "F3",
 * "^F2", "Shift F7", "^Shift F4", "^A" (SG p69). */
std::string MenuKey(const char *id) {
	int code = 0;
	for (const Command &c : Commands())
		if (strcmp(c.id, id) == 0)
			code = settings.keymap == "Modern" ? c.modernKey : c.editKey;
	char out[32];
	if (code >= 1 && code <= 26) {
		snprintf(out, sizeof out, "^%c", 'A' + code - 1);
		return out;
	}
	if (code < 0x180)
		return std::string();
	const int base = code & ~0x30;
	const char *mods = (code & 0x30) == 0x30 ? "^Shift " : (code & 0x20) ? "^" : (code & 0x10) ? "Shift " : "";
	if (base >= 0x181 && base <= 0x189)
		snprintf(out, sizeof out, "%sF%d", mods, base - 0x180);
	else if (base >= 0x1CA && base <= 0x1CC)
		snprintf(out, sizeof out, "%sF%d", mods, base - 0x1CA + 10);
	else if (base == 0x18A)
		snprintf(out, sizeof out, "%sTab", mods);
	else
		return std::string();
	return out;
}

wimp::MenuItem Item(const char *text, const char *id, bool shade = false, bool tick = false) {
	wimp::MenuItem m;
	const std::string key = MenuKey(id);
	m.text = key.empty() ? std::string(text) : std::string(text) + "  " + key;
	m.command = id;
	m.shade = shade;
	m.tick = tick;
	return m;
}

wimp::MenuItem Sub(const char *text, std::vector<wimp::MenuItem> items) {
	wimp::MenuItem m;
	m.text = text;
	m.sub = std::move(items);
	return m;
}

wimp::MenuItem Line(wimp::MenuItem m) {
	m.line = true;
	return m;
}

void BuildMenu() {
	Pane &p = Act();
	const Doc *d = p.doc;
	const bool editor = d != nullptr && d->kind == nullptr;
	const bool off = !editor;                               /* what only text has */
	View *v = editor ? p.view.get() : nullptr;
	const bool sel = v != nullptr && v->Send(SCI_GETSELECTIONEND) > v->Send(SCI_GETSELECTIONSTART);
	auto kindCan = [&](const char *what) {
		return d != nullptr && d->kind != nullptr && d->kind->command != nullptr && d->kind->command(d->instance, what);
	};
	const bool canUndo = editor ? v->Send(SCI_CANUNDO) != 0 : kindCan("can.undo");
	const bool canRedo = editor ? v->Send(SCI_CANREDO) != 0 : kindCan("can.redo");
	const int eol = editor ? static_cast<int>(v->Send(SCI_GETEOLMODE)) : -1;
	const bool tabs = editor && v->Send(SCI_GETUSETABS) != 0;
	bool anyChanged = false;
	for (const auto &x : docs)
		if (x->dirty && !x->path.empty() && x->kind == nullptr)
			anyChanged = true;

	winMenu.title = "Studio";
	winMenu.items.clear();
	std::vector<wimp::MenuItem> &top = winMenu.items;

	/* Misc: Edit's Info, File; then what is the tab's */
	{
		wimp::MenuItem info, file;
		info.text = "Info";
		info.box = true;
		info.command = "box.info";
		file.text = "File";
		file.box = true;
		file.command = "box.fileinfo";
		file.line = true;
		top.push_back(Sub("Misc", { info, file,
					    Item("Revert", "file.revert", off || d->path.empty() || !d->dirty),
					    Item("Save all", "file.saveall", !anyChanged),
					    Item("Close tab", "file.close") }));
	}
	/* Save: the save box is its submenu; a click saves a file that has
	 * a name (SG p36, p41) */
	{
		wimp::MenuItem save = Item("Save", "file.save");
		save.box = true;
		top.push_back(save);
	}
	/* Select: Edit's Swap case, Indent, Cut, Copy, Paste, Delete, Select
	 * all, Clear, in its order */
	wimp::MenuItem selSave;
	selSave.text = "Save";
	selSave.box = true;
	selSave.command = "box.saveselection";
	selSave.shade = !sel;
	top.push_back(Sub("Select", {
		selSave,
		Item("Swap case", "edit.swapcase", !sel),
		Item("Indent", "edit.indent", off),
		Item("Outdent", "edit.outdent", off),
		Item("Cut", "edit.cut", !sel),
		Item("Copy", "edit.copy", !sel),
		Item("Paste", "edit.paste", off),
		Item("Delete", "edit.delete", !sel),
		Item("Select all", "edit.selectall", d == nullptr),
		Line(Item("Clear", "edit.clearselection", d == nullptr)),
		Item("Upper case", "edit.upper", !sel),
		Item("Lower case", "edit.lower", !sel),
		Item("Comment", "edit.comment", off),
		Line(Item("Duplicate", "edit.duplicate", d == nullptr)),
		Item("Next occurrence", "select.next", off),
		Item("All occurrences", "select.all", off),
		Item("Cursor above", "cursor.above", off),
		Item("Cursor below", "cursor.below", off),
	}));
	/* Edit: Edit's Find, Goto, Undo, Redo first */
	top.push_back(Sub("Edit", {
		Item("Find...", "find.open", off),
		Item("Goto line...", "go.line", off),
		Item("Undo", "edit.undo", !canUndo),
		Line(Item("Redo", "edit.redo", !canRedo)),
		Item("Find next", "find.next", off),
		Line(Item("Find previous", "find.previous", off)),
		Item("Delete line", "edit.deleteline", d == nullptr),
		Item("Move lines up", "edit.lineup", off),
		Item("Move lines down", "edit.linedown", off),
		Line(Item("Complete word", "edit.complete", off)),
		Sub("Bookmark", { Item("Set or clear", "bookmark.toggle", off), Item("Next", "bookmark.next", off),
				  Item("Previous", "bookmark.previous", off), Item("Clear all", "bookmark.clear", off) }),
		Sub("Fold", { Item("Fold here", "fold.toggle", off), Item("Fold all", "fold.all", off),
			      Item("Unfold all", "fold.none", off) }),
		Sub("Line endings", { Item("LF", "eol.lf", off, eol == SC_EOL_LF), Item("CRLF", "eol.crlf", off, eol == SC_EOL_CRLF),
				      Item("CR", "eol.cr", off, eol == SC_EOL_CR) }),
		Sub("Indent with", { Item("Tabs", "indent.tabs", off, editor && tabs), Item("Spaces", "indent.spaces", off, editor && !tabs) }),
	}));
	/* Display: what is shown; each is one ticked item (SG p39) */
	top.push_back(Sub("Display", {
		Item("Toolbar", "view.toolbar", false, settings.toolbar),
		Item("Folder list", "view.sidebar", false, settings.sidebar),
		Item("Minimap", "view.minimap", false, settings.minimap),
		Item("Line numbers", "view.linenumbers", false, settings.lineNumbers),
		Item("Window wrap", "view.wrap", false, settings.wrap),
		Item("White space", "view.whitespace", false, settings.whitespace),
		Item("Bracket colours", "view.brackets", false, settings.bracketColours),
		Line(Item("Enclosing block", "view.context", false, settings.stickyScroll)),
		Item("Zoom in", "view.zoomin", off),
		Line(Item("Zoom out", "view.zoomout", off)),
		Sub("Split", { Item("Side by side", "view.splitright", off, false), Item("One above the other", "view.splitdown", off, false),
			       Item("One view", "view.unsplit", nPanes != 2), Item("Other view", "view.otherpane", nPanes != 2) }),
		Sub("Theme", { Item("As the desktop", "theme.", false, settings.theme.empty()),
			       Item("Light", "theme.Light", false, settings.theme == "Light"),
			       Item("Dark", "theme.Dark", false, settings.theme == "Dark"),
			       Item("High contrast", "theme.Contrast", false, settings.theme == "Contrast") }),
	}));
	/* ours: the folder, the tabs, the tools */
	top.push_back(Sub("Folder", {
		Item("Refresh", "folder.refresh", folder.empty()),
		Item("Close folder", "file.closefolder", folder.empty()),
		Item("Quick open...", "palette.files", folder.empty()),
	}));
	top.push_back(Sub("Tabs", {
		Item("New tab", "file.new"),
		Item("Next tab", "view.nexttab", docs.size() < 2),
		Item("Previous tab", "view.prevtab", docs.size() < 2),
	}));
	/* building, in the order it is done: the project, its profile, build,
	 * run, the problems (Doc.Plans.DevTools 14.10) */
	const bool isProject = project::IsProject();
	const buildplan::Plan &plan = buildplan::Current();
	top.push_back(Sub("Tools", {
		Line(Item("Commands...", "palette.commands")),
		Item("New project...", "project.new"),
		Item("Project...", "project.options", !isProject),
		Item("Import DDE project", "project.importdde", folder.empty() || isProject),
		Line(Sub("Profile", { Item("Release", "profile.release", !isProject, isProject && settings.profile != "debug"),
				      Item("Debug", "profile.debug", !isProject, isProject && settings.profile == "debug") })),
		Item("Build", "build.build", !plan.build),
		Item("Run", "build.run", !plan.run),
		Item("Clean", "build.clean", !plan.clean),
		Item("Stop", "build.stop", !studio_build_running()),
		Item("Check 64-bit port", "build.portcheck", !plan.check),
		Line(Item("Next problem", "problem.next")),
		Item("Terminal", "view.terminal", false, panelOpen),
	}));
	/* help: ours, and the SDK's guide chapter by chapter (each opens in a
	 * tab, as any text does) */
	{
		std::vector<wimp::MenuItem> guide;
		for (const std::string &c : project::GuideChapters()) {
			wimp::MenuItem m;
			m.text = c;
			m.command = "help.sdk." + c;
			guide.push_back(m);
		}
		wimp::MenuItem sdk = Sub("SDK guide", guide);
		if (guide.empty()) {
			sdk.sub.clear();
			sdk.shade = true;
		}
		top.push_back(Sub("Help", {
			Item("Studio", "help.studio"),
			Line(Item("Welcome", "help.welcome")),
			sdk,
			Item("SDK examples", "help.examples", project::SdkDir().empty()),
			Item("SDK skeletons", "help.skeletons", project::SdkDir().empty()),
		}));
	}
}

void ShowMenu(int x, int y) {
	menuChosen = nullptr;
	BuildMenu();
	popupMenu = false;
	winMenuUp = true;
	wimp::MenuOpen(winMenu, x, y);
}

/* Something was chosen from the window's menu. */
void MenuChose(const int32_t *path) {
	const wimp::MenuItem *m = wimp::MenuFind(winMenu, path);
	if (m == nullptr || m->shade)
		return;
	const bool adjust = wimp::AdjustHeld();
	const std::string id = m->command;
	if (id.empty() || id.compare(0, 4, "box.") == 0)
		return;
	if (id == "file.save")
		/* a click on Save itself: "save a document using its existing
		 * pathname (if it has one)", else the save box (SG p36) */
		frame::Do("file.savenow");
	else if (!RunCommand(id.c_str()))
		frame::Do(id.c_str());
	/* Adjust leaves the menu up (SG p36), with its ticks as they now are */
	if (adjust && id != "file.save" && !popupMenu) {
		BuildMenu();
		wimp::MenuAgain(winMenu);
	}
}

/* Message_MenuWarning: the pointer is over the arrow of an item whose
 * submenu is a dialogue box. */
bool MenuWarning(const int32_t *b) {
	if (!winMenuUp)
		return false;
	const wimp::MenuItem *m = wimp::MenuFind(winMenu, b + 8);
	if (m == nullptr || !m->box || m->shade)
		return false;
	shell::SubBox(m->command == "file.save" ? "box.save" : m->command, b[6], b[7]);
	return true;
}

void FrameClick(int x, int y, int buttons) {
	if (buttons & 2) {
		ShowMenu(fs.x0 + x, fs.y1 - y);
		return;
	}
	if (settings.toolbar && rTool.Has(x, y)) {
		const int i = toolbar::Hit(mainTools, MAIN_TOOLS, x, y);
		toolbar::TipClose();
		/* Build, Run and Next problem are the parts' commands (RunCommand),
		 * not the frame's (Do): the menu has always asked RunCommand first */
		if (i >= 0 && ToolState(i) != toolbar::OFF && !RunCommand(mainTools[i].command))
			frame::Do(mainTools[i].command);
		return;
	}
	if (rAct.Has(x, y)) {
		static const char *const panelOf[4] = { nullptr, "Search", "Git", "Problems" };
		const int i = (y - rAct.y0) / ACT_W;
		if (i == 0) {
			if (settings.sidebar && sideMode < 0)
				settings.sidebar = false;
			else {
				settings.sidebar = true;
				sideMode = -1;
			}
			Layout();
		} else if (i >= 1 && i <= 3) {
			const int pi = PanelNamed(panelOf[i]);
			if (pi < 0)
				frame::Status(std::string(panelOf[i]) + " is not in this build, or what it needs is not installed");
			else if (i == 3) {
				if (panelOpen && panelFront == pi)
					studio_panel_hide();
				else
					studio_panel_show(panels[static_cast<size_t>(pi)].panel);
			} else if (settings.sidebar && sideMode == pi) {
				settings.sidebar = false;
				Layout();
			} else
				studio_panel_show(panels[static_cast<size_t>(pi)].panel);
		}
		return;
	}
	if (rBread.Has(x, y)) {
		/* a piece of the path opens that directory's display */
		for (const Crumb &c : Crumbs())
			if (c.r.Has(x, y) && c.line >= 0 && Act().doc != nullptr && Act().doc->kind == nullptr) {
				/* the block's first line, at the top */
				View &v = *Act().view;
				v.Send(SCI_GOTOLINE, static_cast<uptr_t>(c.line));
				v.Send(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(v.Send(SCI_VISIBLEFROMDOCLINE, static_cast<uptr_t>(c.line))));
				FocusEditor();
			} else if (c.r.Has(x, y) && !c.dir.empty())
				(void)_swix(OS_CLI, _IN(0), ("Filer_OpenDir " + c.dir).c_str());
		return;
	}
	if (rStatus.Has(x, y)) {
		for (const StatusSeg &g : statusSegs)
			if (g.r.Has(x, y) && !g.command.empty()) {
				if (g.command == "status.problems") {
					const int pi = PanelNamed("Problems");
					if (panelOpen && panelFront == pi)
						studio_panel_hide();
					else if (pi >= 0)
						studio_panel_show(panels[static_cast<size_t>(pi)].panel);
				} else if (g.command == "status.profile") {
					winMenu.title = "Profile";
					winMenu.items = { Item("Release", "profile.release", false, settings.profile != "debug"),
							  Item("Debug", "profile.debug", false, settings.profile == "debug") };
					menuChosen = nullptr;
					winMenuUp = true;
					popupMenu = true;
					wimp::MenuOpen(winMenu, fs.x0 + g.r.x0 + 64, fs.y1 - rStatus.y0 + 8 + 2 * wimp::MenuItemHeight());
				} else if (g.command == "status.indent" || g.command == "status.eol") {
					/* a pop-up menu over the item */
					const bool eol = g.command == "status.eol";
					View *v = Act().view.get();
					const int mode = static_cast<int>(v->Send(SCI_GETEOLMODE));
					const bool tabs = v->Send(SCI_GETUSETABS) != 0;
					winMenu.title = eol ? "Line endings" : "Indent with";
					if (eol)
						winMenu.items = { Item("LF", "eol.lf", false, mode == SC_EOL_LF), Item("CRLF", "eol.crlf", false, mode == SC_EOL_CRLF),
								  Item("CR", "eol.cr", false, mode == SC_EOL_CR) };
					else
						winMenu.items = { Item("Tabs", "indent.tabs", false, tabs), Item("Spaces", "indent.spaces", false, !tabs) };
					menuChosen = nullptr;
					winMenuUp = true;
					popupMenu = true;
					wimp::MenuOpen(winMenu, fs.x0 + g.r.x0 + 64, fs.y1 - rStatus.y0 + 8 + static_cast<int>(winMenu.items.size()) * wimp::MenuItemHeight());
				} else if (!RunCommand(g.command.c_str()))
					frame::Do(g.command.c_str());
				return;
			}
		return;
	}
	if (rTabs.Has(x, y)) {
		const std::vector<Rect> tabs = TabRects();
		for (size_t i = 0; i < tabs.size(); i++) {
			if (!tabs[i].Has(x, y))
				continue;
			if (x >= tabs[i].x1 - 56)
				CloseDoc(docs[i].get(), true);
			else {
				ShowDoc(Act(), docs[i].get());
				FocusEditor();
			}
			return;
		}
		if (!tabs.empty() && x >= tabs.back().x1 && x < tabs.back().x1 + 60)
			frame::NewFile();
		return;
	}
	if (findOpen && rFind.Has(x, y)) {
		const FindPlaces g = FindGeometry();
		bool *const tog[4] = { &fCase, &fWord, &fRegex, &fSel };
		for (int i = 0; i < 4; i++)
			if (g.tog[i].Has(x, y)) {
				*tog[i] = !*tog[i];
				wimp::ForceRedraw(findWin, 0, -8192, 8192, 0);
				MarkAll();
			}
		static const char *const what[5] = { "find.previous", "find.next", "find.replace", "find.replaceall", "find.close" };
		for (int i = 0; i < 5; i++)
			if (g.btn[i].Has(x, y))
				frame::Do(what[i]);
		return;
	}
	if (rStrip.Has(x, y)) {
		if (x >= rStrip.x1 - 56) {
			studio_panel_hide();
			return;
		}
		int px = rStrip.x0 + 8;
		for (size_t i = 0; i < panels.size(); i++) {
			if (SidePanel(i))
				continue;
			std::string name = panels[i].panel->name;
			if (panels[i].badge >= 0)
				name += " " + std::to_string(panels[i].badge);
			const int w = wimp::TextWidth(name.c_str()) + 40;
			if (x >= px && x < px + w) {
				panelFront = static_cast<int>(i);
				Layout();
				return;
			}
			px += w + 2;
		}
	}
}

struct Target {
	View *view = nullptr;
	Pane *pane = nullptr;
	Input *input = nullptr;
	bool map = false;
};

Target TargetOf(int32_t win) {
	Target t;
	if (win == 0)
		return t;
	for (Pane &p : panes) {
		if (p.win == win) { t.view = p.view.get(); t.pane = &p; }
		if (p.mapWin == win) { t.view = p.map.get(); t.pane = &p; t.map = true; }
	}
	for (Input *in : { &findIn, &replIn, &palIn })
		if (in->win == win) { t.view = in->view.get(); t.input = in; }
	return t;
}

void MapClick(Pane &p, const int32_t *b) {
	wimp::State s {};
	if (!wimp::GetState(p.mapWin, s) || (b[2] & 2))
		return;
	using namespace Scintilla::Internal;
	const int px = (b[0] - s.x0) >> RiscOS::XEig(), py = (s.y1 - 1 - b[1]) >> RiscOS::YEig();
	const sptr_t pos = p.map->Send(SCI_POSITIONFROMPOINT, static_cast<uptr_t>(px), py);
	const sptr_t line = p.map->Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos));
	const sptr_t shown = p.view->Send(SCI_LINESONSCREEN);
	const sptr_t visible = p.view->Send(SCI_VISIBLEFROMDOCLINE, static_cast<uptr_t>(line));
	p.view->Send(SCI_SETFIRSTVISIBLELINE, static_cast<uptr_t>(std::max<sptr_t>(visible - shown / 2, 0)));
	dirtyMap = true;
}

bool PartEvent(int reason, int32_t *b) {
	const int32_t win = reason == 6 ? b[3] : b[0];
	if (reason < 1 || reason > 12 || reason == 7 || reason == 9)
		return false;
	for (PanelSlot &s : panels)
		if (s.win != 0 && s.panel->owns && s.panel->owns(s.panel->data, win))
			return s.panel->event != nullptr && s.panel->event(s.panel->data, reason, b);
	for (auto &d : docs)
		if (d->kind != nullptr && d->kind->owns && d->kind->owns(d->instance, win))
			return d->kind->event != nullptr && d->kind->event(d->instance, reason, b);
	return false;
}

void KeyPressed(int32_t *b) {
	const int code = b[6];
	const Target t = TargetOf(b[0]);
	const bool shift = wimp::Held(0);
	if (t.view == nullptr || t.map) {
		(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return;
	}
	if (t.input == &palIn) {
		switch (code) {
		case 0x18F: PaletteMove(-1); return;
		case 0x18E: PaletteMove(1); return;
		case 0x19F: PaletteMove(-PAL_ROWS); return;
		case 0x19E: PaletteMove(PAL_ROWS); return;
		case 13: PaletteAccept(); return;
		case 27: ClosePalette(); return;
		default: break;
		}
		if (!t.view->Key(code))
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return;
	}
	if (t.input != nullptr) {
		switch (code) {
		case 13:
			if (t.input == &replIn) ReplaceOne(); else FindNext(!shift);
			return;
		case 27: CloseFind(); return;
		case 9:
		case 0x18A:
		case 0x19A:
			wimp::SetCaret(t.input == &findIn ? replIn.win : findIn.win);
			return;
		default: break;
		}
		const Command *c = code >= 0x180 ? CommandForKey(code) : nullptr;
		if (c != nullptr)
			c->run();
		else if (!t.view->Key(code))
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return;
	}
	/* an editor */
	for (int i = 0; i < 2; i++)
		if (t.pane == &panes[i] && active != i) {
			active = i;
			dirtyTabs = dirtyStatus = true;
		}
	const bool listUp = t.view->Send(SCI_AUTOCACTIVE) != 0;
	const bool listKey = code == 27 || code == 13 || code == 9 || code == 0x18E || code == 0x18F || code == 0x19E || code == 0x19F;
	const Command *c = listUp && listKey ? nullptr : CommandForKey(code);
	const uint64_t t0 = Scintilla::Internal::RiscOS::NowNs();
	if (c != nullptr)
		c->run();
	else if (!t.view->Key(code)) {
		(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(code));
		return;
	}
	t.view->Flush();
	speed::Keystroke(t0);
}

void Split(bool down) {
	if (nPanes == 2 && splitDown == down)
		return;
	splitDown = down;
	if (nPanes == 1) {
		nPanes = 2;
		ShowDoc(panes[1], panes[0].doc);
	}
	Layout();
}

void ToggleBookmark() {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	const uptr_t line = static_cast<uptr_t>(p.view->Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(p.view->Send(SCI_GETCURRENTPOS))));
	if (p.view->Send(SCI_MARKERGET, line) & (1 << MARK_BOOKMARK))
		p.view->Send(SCI_MARKERDELETE, line, MARK_BOOKMARK);
	else
		p.view->Send(SCI_MARKERADD, line, MARK_BOOKMARK);
}

void NextBookmark(bool forward) {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	View &v = *p.view;
	const sptr_t line = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(v.Send(SCI_GETCURRENTPOS)));
	sptr_t to = forward ? v.Send(SCI_MARKERNEXT, static_cast<uptr_t>(line + 1), 1 << MARK_BOOKMARK)
			    : v.Send(SCI_MARKERPREVIOUS, static_cast<uptr_t>(line - 1), 1 << MARK_BOOKMARK);
	if (to < 0)
		to = forward ? v.Send(SCI_MARKERNEXT, 0, 1 << MARK_BOOKMARK)
			     : v.Send(SCI_MARKERPREVIOUS, static_cast<uptr_t>(v.Send(SCI_GETLINECOUNT)), 1 << MARK_BOOKMARK);
	if (to < 0) {
		frame::Status("No bookmarks");
		return;
	}
	v.Send(SCI_ENSUREVISIBLEENFORCEPOLICY, static_cast<uptr_t>(to));
	v.Send(SCI_GOTOLINE, static_cast<uptr_t>(to));
}

void ToggleComment() {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr || p.doc->lang == nullptr || !p.doc->lang->lineComment[0])
		return;
	View &v = *p.view;
	const std::string mark = p.doc->lang->lineComment;
	const sptr_t first = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(v.Send(SCI_GETSELECTIONSTART)));
	sptr_t last = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(v.Send(SCI_GETSELECTIONEND)));
	if (last > first && v.Send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(last)) == v.Send(SCI_GETSELECTIONEND))
		last--;
	bool all = true;
	for (sptr_t l = first; l <= last && all; l++) {
		const sptr_t a = v.Send(SCI_GETLINEINDENTPOSITION, static_cast<uptr_t>(l));
		if (a < v.Send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(l)) &&
		    Range(v, a, a + static_cast<sptr_t>(mark.size())) != mark)
			all = false;
	}
	v.Send(SCI_BEGINUNDOACTION);
	for (sptr_t l = first; l <= last; l++) {
		const sptr_t a = v.Send(SCI_GETLINEINDENTPOSITION, static_cast<uptr_t>(l));
		if (a >= v.Send(SCI_GETLINEENDPOSITION, static_cast<uptr_t>(l)))
			continue;
		if (all) {
			sptr_t n = static_cast<sptr_t>(mark.size());
			if (v.Send(SCI_GETCHARAT, static_cast<uptr_t>(a + n)) == ' ' && mark.back() != ' ')
				n++;
			v.Send(SCI_DELETERANGE, static_cast<uptr_t>(a), n);
		} else
			v.Send(SCI_INSERTTEXT, static_cast<uptr_t>(a), S((mark + (mark.back() == ' ' ? "" : " ")).c_str()));
	}
	v.Send(SCI_ENDUNDOACTION);
}

void AddCursor(int direction) {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return;
	View &v = *p.view;
	/* a caret on the line above the first or below the last, at the main
	 * caret's column */
	const sptr_t n = v.Send(SCI_GETSELECTIONS);
	sptr_t edge = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(v.Send(SCI_GETSELECTIONNCARET, 0)));
	for (sptr_t i = 1; i < n; i++) {
		const sptr_t l = v.Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(v.Send(SCI_GETSELECTIONNCARET, static_cast<uptr_t>(i))));
		edge = direction < 0 ? std::min(edge, l) : std::max(edge, l);
	}
	const sptr_t line = edge + direction;
	if (line < 0 || line >= v.Send(SCI_GETLINECOUNT))
		return;
	const sptr_t col = v.Send(SCI_GETCOLUMN, static_cast<uptr_t>(v.Send(SCI_GETCURRENTPOS)));
	const sptr_t pos = v.Send(SCI_FINDCOLUMN, static_cast<uptr_t>(line), col);
	v.Send(SCI_ADDSELECTION, static_cast<uptr_t>(pos), pos);
}

void CloseFrameNow() {
	closingFrame = true;
	inLayout = true;
	while (docs.size() > 1 || docs[0]->dirty || !docs[0]->path.empty() || docs[0]->kind != nullptr) {
		const size_t before = docs.size();
		const Doc *first = docs[0].get();
		DropDoc(docs[0].get());
		if (docs.size() == before && docs[0].get() == first)
			break;
		if (docs.size() == 1 && docs[0]->path.empty() && !docs[0]->dirty && docs[0]->kind == nullptr)
			break;
	}
	inLayout = false;
	closingFrame = false;
	palMode = PAL_NONE;
	wimp::Close(frameWin);
}

/* How many tabs have work that is not saved, and (the last of) which. */
int Unsaved(Doc **which = nullptr) {
	int n = 0;
	for (const auto &d : docs)
		if (Changed(d.get())) {
			n++;
			if (which != nullptr)
				*which = d.get();
		}
	return n;
}

/* Edit's txt6 and txt7. */
std::string UnsavedText(int n) {
	return n == 1 ? std::string("1 file modified") : std::to_string(n) + " files modified";
}

/* The window's close icon closes every tab: one that is modified is
 * asked about as a closed document is (Discard, Cancel, Save); several
 * as a quit is (Discard, Cancel). */
void CloseFrame() {
	Doc *one = nullptr;
	const int n = Unsaved(&one);
	if (n == 0)
		CloseFrameNow();
	else if (n == 1)
		(void)CloseDoc(one, true, [] { CloseFrameNow(); });
	else
		shell::AskDiscard(UnsavedText(n), [] { CloseFrameNow(); });
}

}

/* --- the frame, to the rest of the program --------------------------------------- */

namespace frame {

void EachView(const std::function<void(View &)> &fn) {
	for (Pane &p : panes) {
		if (p.view) fn(*p.view);
		if (p.map) fn(*p.map);
	}
	for (Input *in : { &findIn, &replIn, &palIn })
		if (in->view) fn(*in->view);
}

void BarColour(int32_t window, uint32_t *track, uint32_t *thumb);
void Start() {
	LoadTheme();
	wimp::BarColours(BarColour);
	frameWin = wimp::Create(wimp::WF_NEW | wimp::WF_MOVEABLE | wimp::WF_BACK | wimp::WF_CLOSE | wimp::WF_TITLE |
					wimp::WF_TOGGLE | wimp::WF_SIZE,
				3, 8192, 8192, 255);
	sideWin = wimp::Create(wimp::WF_NEW | wimp::WF_VSCROLL, 3, 4096, ROW_H, 255);
	palListWin = wimp::Create(wimp::WF_NEW, 3, 8192, 8192, 255);
	findWin = wimp::Create(wimp::WF_NEW, 3, 8192, 8192, 255);
	for (int i = 0; i < 2; i++) {
		Pane &p = panes[i];
		p.win = MakeViewWindow(true);
		wimp::BarDetach(p.win);
		p.mapWin = MakeViewWindow(false);
		p.view = std::make_unique<View>(p.win);
		p.map = std::make_unique<View>(p.mapWin);
		SetupEditor(*p.view, false);
		SetupEditor(*p.map, true);
		ApplyViewSettings(*p.view);
		p.view->onNotify = [i](const NotificationData &n) { Notify(i, n); };
	}
	for (Input *in : { &findIn, &replIn, &palIn }) {
		in->win = MakeViewWindow(false);
		in->view = std::make_unique<View>(in->win);
		SetupInput(*in->view);
		StyleInput(*in->view);
	}
	findIn.view->onNotify = [](const NotificationData &n) {
		if (static_cast<int>(n.nmhdr.code) == SCN_MODIFIED && findOpen)
			MarkAll();
	};
	palIn.view->onNotify = [](const NotificationData &n) {
		if (static_cast<int>(n.nmhdr.code) == SCN_MODIFIED && palMode != PAL_NONE && !inLayout)
			PaletteFilter();
	};
	inLayout = true;
	ShowDoc(panes[0], NewDoc());
	inLayout = false;
	if (!settings.folder.empty()) {
		int type = 0;
		if (FileInfo(settings.folder, &type, nullptr, nullptr) && type == 2)
			folder = settings.folder;
	}
	BuildSidebar();
}

int32_t Handle() { return frameWin; }
View *Active() { return Act().doc != nullptr && Act().doc->kind == nullptr ? Act().view.get() : nullptr; }
bool Visible() { return wimp::IsOpen(frameWin); }

void Show() {
	if (!Visible()) {
		using namespace Scintilla::Internal;
		const int sw = RiscOS::ScreenWidthPx() << RiscOS::XEig(), sh = RiscOS::ScreenHeightPx() << RiscOS::YEig();
		const int w = std::min(sw - 200, 2400), h = std::min(sh - 320, 1600);
		int32_t b[8] = { frameWin, (sw - w) / 2, (sh - h) / 2 + 40, (sw + w) / 2, (sh + h) / 2 + 40, 0, 0, -1 };
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
	} else {
		wimp::State s {};
		if (wimp::GetState(frameWin, s)) {
			int32_t b[8] = { frameWin, s.x0, s.y0, s.x1, s.y1, 0, 0, -1 };
			(void)_swix(Wimp_OpenWindow, _IN(1), b);
		}
	}
	Layout();
	UpdateTitle();
	FocusEditor();
}

std::string StatusText() { return statusText; }

void Status(const std::string &text) {
	statusText = text;
	RedrawPlace(rStatus);
}

void NewFile() {
	ShowDoc(Act(), NewDoc());
	Show();
}

void OpenFile(const std::string &path) {
	Doc *d = FindDoc(path);
	if (d != nullptr) {
		ShowDoc(Act(), d);
		Show();
		return;
	}
	int type = 0, filetype = 0xFFF;
	long size = 0;
	if (!FileInfo(path, &type, &size, &filetype) || type == 0) {
		Status("'" + path + "' is not there");
		return;
	}
	if (type == 2) {
		OpenFolder(path);
		return;
	}
	for (const studio_tabkind *k : tabKinds)
		if (k->claims != nullptr && k->claims(path.c_str(), filetype)) {
			studio_tab_open(k, path.c_str());
			return;
		}
	std::string data;
	if (!FileRead(path, data, &filetype)) {
		const _kernel_oserror *e = _kernel_last_oserror();
		Status("Not opened: " + std::string(e != nullptr ? e->errmess : "the file could not be read"));
		return;
	}
	/* an untitled, untouched tab is used rather than left behind */
	Pane &p = Act();
	Doc *spare = p.doc != nullptr && p.doc->kind == nullptr && p.doc->path.empty() && !p.doc->dirty &&
			     p.view->Send(SCI_GETLENGTH) == 0 ? p.doc : nullptr;
	d = spare != nullptr ? spare : NewDoc();
	d->filetype = filetype;
	d->large = size > LARGE_FILE;
	SetDocPath(*d, path);
	if (d->lang != nullptr && d->lang->toText != nullptr) {
		size_t n = 0;
		char *text = d->lang->toText(data.data(), data.size(), &n);
		if (text != nullptr) {
			data.assign(text, n);
			free(text);
		}
	}
	inLayout = true;
	ShowDoc(p, d);
	FillDoc(p, *d, data);
	if (spare != nullptr || !d->lexed) {
		SetLexer(*p.view, *d);
		ApplyStyle(*p.view, d, false);
		ApplyStyle(*p.map, d, true);
	}
	ApplyMarks(p);
	inLayout = false;
	dirtyTabs = dirtyStatus = dirtyMap = dirtyContext = true;
	Show();
	if (sideWin != 0)
		wimp::ForceRedraw(sideWin, 0, -1000000, 4096, 0);
	Watch(STUDIO_OPENED, path);
}

std::vector<std::string> RecentFolders() {
	std::vector<std::string> out;
	size_t at = 0;
	while (at < settings.recent.size()) {
		size_t bar = settings.recent.find('|', at);
		if (bar == std::string::npos)
			bar = settings.recent.size();
		if (bar > at)
			out.push_back(settings.recent.substr(at, bar - at));
		at = bar + 1;
	}
	return out;
}

void OpenFolder(const std::string &path) {
	folder = path;
	settings.folder = path;
	{
		/* remembered for the Welcome tab: the latest first, six kept */
		std::string list = path;
		int kept = 1;
		for (const std::string &f : RecentFolders())
			if (strcasecmp(f.c_str(), path.c_str()) != 0 && kept < 6) {
				list += "|" + f;
				kept++;
			}
		settings.recent = list;
	}
	sideMode = -1;
	settings.sidebar = true;
	openDirs.clear();
	folderScanned = false;
	BuildSidebar();
	Show();
	Watch(STUDIO_FOLDER, path);
	/* the status bar says whether it is a project, and for which profile */
	dirtyStatus = true;
	Settle();
}

bool MayQuit(std::function<void()> discard) {
	for (const PanelSlot &s : panels)
		if (s.panel->may_quit != nullptr && !s.panel->may_quit(s.panel->data))
			return false;
	const int changed = Unsaved();
	if (changed == 0)
		return true;
	/* "1 file modified": Discard, Cancel (SG p20; Edit's quit box) */
	Show();
	shell::AskDiscard(UnsavedText(changed), std::move(discard));
	return false;
}

std::string ActiveTitle() {
	const Doc *d = Act().doc;
	return d != nullptr ? d->title : std::string();
}

long ActiveSize(bool *modified) {
	Pane &p = Act();
	if (modified != nullptr)
		*modified = p.doc != nullptr && Changed(p.doc);
	if (p.doc == nullptr || p.doc->kind != nullptr) {
		long size = 0;
		if (p.doc != nullptr && !p.doc->path.empty())
			(void)FileInfo(p.doc->path, nullptr, &size, nullptr);
		return size;
	}
	return static_cast<long>(p.view->Send(SCI_GETLENGTH));
}

bool SelectionText(std::string &text) {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr || !p.view)
		return false;
	const sptr_t a = p.view->Send(SCI_GETSELECTIONSTART), e = p.view->Send(SCI_GETSELECTIONEND);
	if (e <= a)
		return false;
	text = Range(*p.view, a, e);
	return true;
}

/* Select on the icon bar icon: a new document (SG p21).  The window is
 * shown; if what it then shows is not already a new, empty document, one
 * is made. */
void BarSelect() {
	const bool was = Visible();
	const Doc *d = Act().doc;
	const bool empty = d != nullptr && d->kind == nullptr && d->path.empty() && !d->dirty &&
			   Act().view && Act().view->Send(SCI_GETLENGTH) == 0;
	if (was && !empty)
		NewFile();
	else if (!was && !empty)
		NewFile();
	else
		Show();
}

void ApplySettings() {
	LoadTheme();
	for (int i = 0; i < 2; i++) {
		Pane &p = panes[i];
		ApplyViewSettings(*p.view);
		if (p.doc != nullptr && p.doc->kind == nullptr) {
			ApplyStyle(*p.view, p.doc, false);
			ApplyStyle(*p.map, p.doc, true);
		}
	}
	for (Input *in : { &findIn, &replIn, &palIn })
		StyleInput(*in->view);
	for (PanelSlot &s : panels)
		if (s.panel->theme_changed)
			s.panel->theme_changed(s.panel->data);
	for (auto &d : docs)
		if (d->kind != nullptr && d->kind->theme_changed)
			d->kind->theme_changed(d->instance);
	lastW = -1;
	if (Visible())
		Layout();
	if (sideWin != 0)
		wimp::ForceRedraw(sideWin, 0, -1000000, 4096, 0);
	wimp::BarsRedraw();
}

/* What the pointer is resting on, for the tip: a button of the frame's
 * toolbar, or whatever a part's tab says. */
std::string HelpAt(int32_t window, int x, int y) {
	if (window == frameWin) {
		const int i = settings.toolbar ? toolbar::Hit(mainTools, MAIN_TOOLS, x - fs.x0, fs.y1 - y) : -1;
		if (i < 0 && rAct.Has(x - fs.x0, fs.y1 - y)) {
			static const char *const help[4] = { "Folder list. Shows the folder's files in the side, or hides the side",
							     "Search. Find in the folder's files",
							     "Git. What has changed, staging and commits",
							     "Problems. The errors and warnings of the last build" };
			const int k = (fs.y1 - y - rAct.y0) / ACT_W;
			return k >= 0 && k < 4 ? help[k] : std::string();
		}
		return i >= 0 ? ToolHelp(i) : std::string();
	}
	if (window == sideWin && window != 0) {
		wimp::State s {};
		if (wimp::GetState(sideWin, s)) {
			const int hx = x - (s.x0 - s.sx), hy = (s.y1 - s.sy) - y;
			if (hy >= 0 && hy < SIDE_HEAD)
				for (int i = 0; i < SIDE_ACTIONS; i++) {
					const int x1 = rSide.W() - SIDE_SCROLL - 8 - (SIDE_ACTIONS - 1 - i) * SIDE_ACT_W;
					if (hx >= x1 - SIDE_ACT_W && hx < x1)
						return sideActions[i].help;
				}
		}
		return std::string();
	}
	const Doc *d = Act().doc;
	if (d != nullptr && d->kind != nullptr && d->kind->help != nullptr) {
		const char *h = d->kind->help(d->instance, window, x, y);
		return h != nullptr ? h : "";
	}
	return std::string();
}

/* The script's pointer: where it says the pointer is resting, since it
 * may not move the real one. */
int32_t fakePtr[5];
bool fakePtrSet = false;
void FakePointer(int32_t window, int x, int y) {
	fakePtr[0] = x;
	fakePtr[1] = y;
	fakePtr[2] = 0;
	fakePtr[3] = window;
	fakePtrSet = window != 0;
	if (!fakePtrSet)
		toolbar::TipClose();
}

/* The pointer resting on a word of the text for half a second: what the
 * API index says of it (a function's prototype, a SWI's registers), as a
 * call tip there.  It goes when the pointer moves on. */
int tipX = 0, tipY = 0, tipRest = 0;
bool tipUp = false;

void HoverTip(const int32_t *ptr) {
	Pane &p = Act();
	if (ptr[0] != tipX || ptr[1] != tipY) {
		tipX = ptr[0];
		tipY = ptr[1];
		tipRest = 0;
		if (tipUp && p.view) {
			p.view->Send(SCI_CALLTIPCANCEL);
			p.view->Flush();
		}
		tipUp = false;
		return;
	}
	if (tipUp || ++tipRest != 5 || p.doc == nullptr || p.doc->kind != nullptr || ptr[3] != p.win || p.view->Send(SCI_CALLTIPACTIVE) ||
	    p.view->Send(SCI_AUTOCACTIVE))
		return;
	wimp::State s {};
	if (!wimp::GetState(p.win, s))
		return;
	View &v = *p.view;
	const int px = (ptr[0] - s.x0) >> Scintilla::Internal::RiscOS::XEig(), py = (s.y1 - 1 - ptr[1]) >> Scintilla::Internal::RiscOS::YEig();
	const sptr_t pos = v.Send(SCI_POSITIONFROMPOINTCLOSE, static_cast<uptr_t>(px), py);
	if (pos < 0)
		return;
	const sptr_t ws = v.Send(SCI_WORDSTARTPOSITION, static_cast<uptr_t>(pos), 1), we = v.Send(SCI_WORDENDPOSITION, static_cast<uptr_t>(pos), 1);
	if (we <= ws || we - ws > 80)
		return;
	const std::string word = Range(v, ws, we);
	for (const studio_completion *c : completions) {
		const char *tip = c->calltip ? c->calltip(c->data, p.doc->lang ? p.doc->lang->name : "", word.c_str()) : nullptr;
		if (tip != nullptr && *tip) {
			v.Send(SCI_CALLTIPSHOW, static_cast<uptr_t>(ws), reinterpret_cast<sptr_t>(tip));
			v.Flush();
			tipUp = true;
			break;
		}
	}
}

void Hover() {
	int32_t ptr[5] = {};
	if (fakePtrSet) {
		toolbar::Rest(HelpAt(fakePtr[3], fakePtr[0], fakePtr[1]), fakePtr[0], fakePtr[1]);
		HoverTip(fakePtr);
		return;
	}
	if (!pointerIn || _swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr || (ptr[2] & 7) != 0) {
		toolbar::Rest(std::string(), 0, 0);
		if (hoverTab != -1) {
			hoverTab = -1;
			RedrawPlace(rTabs);
		}
		return;
	}
	{
		int over = -1;
		if (ptr[3] == frameWin) {
			const int x = ptr[0] - fs.x0, y = fs.y1 - ptr[1];
			const std::vector<Rect> tabs = TabRects();
			for (size_t i = 0; i < tabs.size(); i++)
				if (tabs[i].Has(x, y) && rTabs.Has(x, y))
					over = static_cast<int>(i);
		}
		if (over != hoverTab) {
			hoverTab = over;
			RedrawPlace(rTabs);
		}
	}
	HoverTip(ptr);
	toolbar::Rest(HelpAt(ptr[3], ptr[0], ptr[1]), ptr[0], ptr[1]);
}

void OnTick(void (*fn)()) { tickHooks.push_back(fn); }

bool WantsTick() { return (pointerIn && Visible()) || toolbar::TipShowing() || script::Running(); }

bool WantsIdle() {
	bool want = false;
	EachView([&want](View &v) { want = want || v.WantsIdle() || v.Dragging() || v.ClickPending(); });
	for (const PanelSlot &s : panels)
		want = want || (s.open && s.panel->idle != nullptr);
	for (const NullHook &h : nullHooks)
		want = want || h.wants();
	return want || wimp::BarDragging();
}

void Idle() {
	if (wimp::BarDragging())
		wimp::BarDrag();
	int32_t ptr[5] = {};
	const bool have = _swix(Wimp_GetPointerInfo, _IN(1), ptr) == nullptr;
	EachView([&](View &v) {
		if (v.Dragging())
			v.PointerMoved();
		else if (v.ClickPending() && have && (ptr[2] & 7) == 0)
			v.EndClick();
		if (v.WantsIdle())
			v.RunIdle();
	});
	for (PanelSlot &s : panels)
		if (s.open && s.panel->idle != nullptr)
			(void)s.panel->idle(s.panel->data);
}

void Settle();
void Wakes() {
	Wake run[WAKES];
	osmutex_lock(&wakeLock);
	const unsigned n = wakeCount;
	for (unsigned i = 0; i < n; i++)
		run[i] = wakeRing[(wakeHead + i) % WAKES];
	wakeHead = (wakeHead + n) % WAKES;
	wakeCount = 0;
	osmutex_unlock(&wakeLock);
	for (unsigned i = 0; i < n; i++)
		run[i].fn(run[i].data);
}

/* The poll word was not 0 (Wimp_Poll's reason 13): the bits it had. */
void Polled(uint32_t bits) {
	if (bits & 1)
		View::RunTimers();
	if (bits & 2)
		Wakes();
	for (const PollBit &p : pollBits)
		if (bits & p.bit)
			p.fn();
	Settle();
}

std::vector<std::pair<std::string, long>> OpenPaths(std::string *front) {
	std::vector<std::pair<std::string, long>> out;
	for (const auto &d : docs)
		if (!d->path.empty())
			out.push_back({ d->path, d.get() == Act().doc && d->kind == nullptr
							 ? static_cast<long>(Act().view->Send(SCI_GETCURRENTPOS))
							 : static_cast<long>(d->caret) });
	if (front != nullptr)
		*front = Act().doc != nullptr ? Act().doc->path : std::string();
	return out;
}

const std::vector<std::string> &FolderFiles() {
	if (!folderScanned) {
		folderFiles.clear();
		if (!folder.empty())
			ScanFolder(folder, std::string(), 0);
		folderScanned = true;
	}
	return folderFiles;
}

std::string Folder() { return folder; }

std::string ActivePath(int *filetype) {
	const Doc *d = Act().doc;
	if (filetype != nullptr)
		*filetype = d == nullptr ? -1 : d->kind == nullptr ? d->filetype : d->kind->save_as != nullptr ? 0xFEC : -1;
	return d != nullptr ? d->path : std::string();
}

std::string ActiveLanguage() {
	const Doc *d = Act().doc;
	return d != nullptr && d->kind == nullptr && d->lang != nullptr && !d->path.empty() ? d->lang->name : std::string();
}

bool SaveAs(const std::string &q) {
	Pane &p = Act();
	if (q.empty() || p.doc == nullptr)
		return false;
	if (p.doc->kind != nullptr) {
		/* a part's tab writes itself (the Designer's Templates file) */
		if (p.doc->kind->save_as == nullptr || !p.doc->kind->save_as(p.doc->instance, q.c_str()))
			return false;
		p.doc->path = q;
		p.doc->title = Leaf(q);
		dirtyTabs = true;
		BuildSidebar();
		return true;
	}
	SetDocPath(*p.doc, q);
	if (!p.doc->lexed) {
		SetLexer(*p.view, *p.doc);
		ApplyStyle(*p.view, p.doc, false);
		ApplyStyle(*p.map, p.doc, true);
	}
	const bool ok = SaveDoc(p);
	BuildSidebar();
	return ok;
}

/* After each event: what the notifications asked for, then every view
 * paints what it has invalidated. */
static void After() { Settle(); }
void Settle() {
	if (dirtyMap) {
		dirtyMap = false;
		for (int i = 0; i < nPanes; i++)
			SyncMap(panes[i]);
	}
	if (dirtyStatus) {
		dirtyStatus = false;
		UpdateStatus();
	}
	if (dirtyContext) {
		dirtyContext = false;
		for (int i = 0; i < nPanes; i++)
			BracketColours(panes[i]);
		EnclosingBlock(Act());
	}
	if (dirtyTabs) {
		dirtyTabs = false;
		UpdateTitle();
		RedrawPlace(rTabs);
	}
	std::vector<int> states(MAIN_TOOLS);
	for (int i = 0; i < MAIN_TOOLS; i++)
		states[static_cast<size_t>(i)] = ToolState(i);
	if (states != toolStates) {
		toolStates = states;
		RedrawPlace(rTool);
	}
	EachView([](View &v) { v.Flush(); });
	wimp::BarsSync();
}

/* The colours of a pane's scroll bar: the track is what the pane is
 * painted on, so the bar is part of it. */
void BarColour(int32_t window, uint32_t *track, uint32_t *thumb) {
	/* the folder list's, and the lists inside a part's tab (the
	 * Designer's), are the side's colour; a panel's the panel's; a
	 * view's and a part's whole tab (a diff) the page's */
	Col back = C_SIDEBAR;
	if (TargetOf(window).view != nullptr)
		back = C_BACK;
	for (const PanelSlot &p : panels)
		if (p.win == window)
			back = C_PANEL;
	for (auto &d : docs)
		if (d->kind != nullptr && d->kindWindow == window)
			back = C_BACK;
	*track = theme.col[back];
	*thumb = theme.col[C_SCROLLBAR];
}

/* A turn of the wheel over a pane with a bar of ours, or over the bar:
 * an extended Scroll_Request (WindowScroll: four a notch, positive up
 * and right), or a plain one (a line, a page). */
bool WheelEvent(int32_t *b) {
	const int32_t over = wimp::BarTarget(b[0]) != 0 ? wimp::BarTarget(b[0]) : b[0];
	if (!wimp::OwnScroll(over))
		return false;
	const int dx = b[8], dy = b[9];
	const Target t = TargetOf(over);
	if (t.view != nullptr) {
		if ((dx % 4) == 0 && (dy % 4) == 0)
			t.view->Send(SCI_LINESCROLL, static_cast<uptr_t>(dx), -(dy / 4) * 3);
		else {
			b[0] = over;
			t.view->ScrollRequest(b);
		}
		dirtyMap = true;
	} else {
		wimp::State s {};
		const int page = wimp::GetState(over, s) ? std::max(s.y1 - s.y0 - ROW_H, ROW_H) : ROW_H;
		wimp::ScrollBy(over, (dy % 4) == 0 ? (dy / 4) * 3 * ROW_H : (dy == 2 || dy == -2) ? (dy / 2) * page : dy * ROW_H);
	}
	return true;
}

bool Event(int reason, int32_t *b) {
	using Scintilla::Internal::RiscOS::PopupEvent;
	bool taken = true;
	if (reason != 0 && reason != 6 && reason != 7)
		EachView([](View &v) { if (!v.Dragging()) v.EndClick(); });
	if (PopupEvent(reason, b)) {
		After();
		return true;
	}
	/* the panes' scroll bars (wimp.h) */
	if (reason == 1 && wimp::BarTarget(b[0]) != 0) {
		wimp::BarDraw(b);
		return true;
	}
	if (reason == 2 && wimp::BarTarget(b[0]) != 0) {
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	}
	if (reason == 6 && wimp::BarTarget(b[3]) != 0) {
		wimp::BarClick(b);
		After();
		return true;
	}
	if (reason == 10 && WheelEvent(b)) {
		After();
		return true;
	}
	if (reason == 4 || reason == 5) {
		pointerIn = reason == 5;
		if (!pointerIn)
			toolbar::TipClose();
		return true;
	}
	if ((reason == 1 || reason == 2 || reason == 3) && toolbar::Event(reason, b))
		return true;
	if (reason == 6 || reason == 8)
		toolbar::TipClose();
	if (PartEvent(reason, b)) {
		After();
		return true;
	}
	if (project::Event(reason, b)) {
		After();
		return true;
	}
	if (shell::Event(reason, b)) {
		After();
		return true;
	}
	switch (reason) {
	case 0:
		Idle();
		for (const NullHook &h : nullHooks)
			if (h.wants())
				h.null(b);
		Hover();
		for (auto fn : tickHooks)
			fn();
		script::Tick();
		break;
	case 1:
		if (b[0] == frameWin) DrawFrame(b);
		else if (b[0] == findWin) DrawFind(b);
		else if (b[0] == sideWin) DrawSidebar(b);
		else if (b[0] == palListWin) DrawPalette(b);
		else {
			const Target t = TargetOf(b[0]);
			if (t.view != nullptr)
				t.view->RedrawEvent(b);
			else
				taken = false;
		}
		return taken;                                  /* nothing to flush: it was a paint */
	case 2:
		if (b[0] == frameWin) {
			(void)_swix(Wimp_OpenWindow, _IN(1), b);
			Layout();
		} else {
			const Target t = TargetOf(b[0]);
			if (t.view != nullptr) {
				t.view->Open(b);
				dirtyMap = true;
			} else if (b[0] == sideWin || b[0] == palListWin || b[0] == findWin)
				(void)_swix(Wimp_OpenWindow, _IN(1), b);
			else
				taken = false;
		}
		break;
	case 3:
		if (b[0] == frameWin)
			CloseFrame();
		else
			taken = false;
		break;
	case 6: {
		const int32_t win = b[3];
		if (win == frameWin || win == findWin)
			FrameClick(b[0] - fs.x0, fs.y1 - b[1], b[2]);
		else if (win == sideWin)
			SideClick(b);
		else if (win == palListWin) {
			wimp::State s {};
			if (wimp::GetState(palListWin, s)) {
				const int down = s.y1 - b[1] - PAL_EDGE - INPUT_H;
				const int row = palTop + down / ROW_H;
				if (down >= 0 && row >= 0 && row < static_cast<int>(palItems.size())) {
					palSel = row;
					PaletteAccept();
				}
			}
		} else {
			const Target t = TargetOf(win);
			if (t.view == nullptr) {
				taken = false;
				break;
			}
			if (t.map) {
				MapClick(*t.pane, b);
				break;
			}
			if (t.pane != nullptr) {
				if (palMode != PAL_NONE)
					ClosePalette();
				for (int i = 0; i < 2; i++)
					if (t.pane == &panes[i] && active != i) {
						active = i;
						dirtyTabs = dirtyStatus = true;
					}
				if (b[2] & 2) {
					ShowMenu(b[0], b[1]);
					break;
				}
			}
			t.view->Click(b);
		}
		break;
	}
	case 7:
		EachView([](View &v) { if (v.Dragging()) v.DragEnd(); });
		break;
	case 8:
		KeyPressed(b);
		break;
	case 9:
		if (menuChosen != nullptr) {
			if (b[0] >= 0)
				menuChosen(menuData, b[0]);
		} else if (winMenuUp)
			MenuChose(b);
		break;
	case 10: {
		const Target t = TargetOf(b[0]);
		if (t.view != nullptr && !t.map && t.input == nullptr)
			t.view->ScrollRequest(b);
		else
			taken = t.view != nullptr;
		break;
	}
	case 11:
	case 12: {
		const Target t = TargetOf(b[0]);
		if (t.view != nullptr && !t.map)
			t.view->Focus(reason == 12);
		else
			taken = false;
		/* back from the Choices window, perhaps: its Set has saved */
		if (reason == 12 && SettingsChanged()) {
			const std::string was = settings.folder;
			SettingsLoad();
			settings.folder = was;
			ApplySettings();
		}
		break;
	}
	default:
		taken = false;
		break;
	}
	After();
	return taken;
}

bool Message(int reason, int32_t *b) {
	if (reason != 19 && b[4] == 0x400C1) {                             /* Message_ModeChange */
		EachView([](View &v) { v.ModeChanged(); });
		overhang.clear();
		lastW = -1;
		if (Visible())
			Layout();
		After();
		return true;
	}
	if (reason != 19 && b[4] == 0x502) {                               /* Message_HelpRequest */
		const std::string help = HelpAt(b[8], b[5], b[6]);
		if (!help.empty())
			toolbar::Help(b, help);
		return true;
	}
	if (reason != 19 && b[4] == 0x400C0) {                                   /* Message_MenuWarning */
		(void)MenuWarning(b);
		After();
		return true;
	}
	if (project::Message(reason, b) || shell::Message(reason, b)) {
		After();
		return true;
	}
	for (PanelSlot &s : panels)
		if (s.panel->message != nullptr && s.panel->message(s.panel->data, reason, b)) {
			After();
			return true;
		}
	for (auto &d : docs)
		if (d->kind != nullptr && d->kind->message != nullptr && d->kind->message(d->instance, reason, b)) {
			After();
			return true;
		}
	return false;
}

void Do(const char *what) {
	const std::string w = what;
	Pane &p = Act();
	const bool editor = p.doc != nullptr && p.doc->kind == nullptr;
	/* a part's tab has its own undo, select all and the like */
	if (p.doc != nullptr && p.doc->kind != nullptr && p.doc->kind->command != nullptr && w.compare(0, 5, "edit.") == 0 &&
	    p.doc->kind->command(p.doc->instance, what)) {
		dirtyTabs = true;
		return;
	}
	static const struct { const char *id; unsigned message; } direct[] = {
		{ "edit.undo", SCI_UNDO }, { "edit.redo", SCI_REDO }, { "edit.cut", SCI_CUT }, { "edit.copy", SCI_COPY },
		{ "edit.paste", SCI_PASTE }, { "edit.selectall", SCI_SELECTALL }, { "edit.duplicate", SCI_SELECTIONDUPLICATE },
		{ "edit.deleteline", SCI_LINEDELETE }, { "edit.lineup", SCI_MOVESELECTEDLINESUP },
		{ "edit.linedown", SCI_MOVESELECTEDLINESDOWN }, { "edit.upper", SCI_UPPERCASE }, { "edit.lower", SCI_LOWERCASE },
		{ "edit.indent", SCI_TAB }, { "edit.outdent", SCI_BACKTAB }, { "fold.all", SCI_FOLDALL },
		{ "fold.toggle", SCI_TOGGLEFOLD }, { "select.next", SCI_MULTIPLESELECTADDNEXT },
		{ "select.all", SCI_MULTIPLESELECTADDEACH }, { "view.zoomin", SCI_ZOOMIN }, { "view.zoomout", SCI_ZOOMOUT },
	};
	for (const auto &d : direct)
		if (w == d.id) {
			if (!editor)
				return;
			if (d.message == SCI_FOLDALL)
				p.view->Send(SCI_FOLDALL, SC_FOLDACTION_CONTRACT);
			else if (d.message == SCI_TOGGLEFOLD)
				p.view->Send(SCI_TOGGLEFOLD, static_cast<uptr_t>(p.view->Send(SCI_LINEFROMPOSITION,
						static_cast<uptr_t>(p.view->Send(SCI_GETCURRENTPOS)))));
			else if (d.message == SCI_MULTIPLESELECTADDNEXT || d.message == SCI_MULTIPLESELECTADDEACH) {
				p.view->Send(SCI_SETSEARCHFLAGS, SCFIND_MATCHCASE | SCFIND_WHOLEWORD);
				p.view->Send(SCI_TARGETWHOLEDOCUMENT);
				p.view->Send(d.message);
			} else
				p.view->Send(d.message);
			return;
		}
	if (w == "file.new") NewFile();
	else if (w == "file.open") { Show(); OpenPalette(PAL_OPEN, folder.empty() ? std::string() : folder + "."); }
	else if (w == "help.welcome") { welcome::Show(); }
	else if (w == "help.studio") { OpenFile(studioDir + ".!Help"); }
	else if (w.compare(0, 9, "help.sdk.") == 0) { OpenFile(project::SdkDir() + ".Docs." + w.substr(9)); }
	else if (w == "help.examples" || w == "help.skeletons") {
		/* a directory display: an example is copied out of it to be built */
		(void)_swix(OS_CLI, _IN(0), ("Filer_OpenDir " + project::SdkDir() + (w == "help.examples" ? ".Examples" : ".Skeletons")).c_str());
	}
	else if (w == "status.plan") { Status(buildplan::Current().summary); }
	else if (w == "project.options") { project::Options(); }
	else if (w == "project.new") { project::New(); }
	else if (w == "profile.release" || w == "profile.debug") { project::SetProfile(w.substr(8)); }
	else if (w == "folder.refresh") { folderScanned = false; BuildSidebar(); }
	else if (w == "folder.collapse") { openDirs.clear(); BuildSidebar(); }
	else if (w == "folder.newdir") { if (!folder.empty()) { Show(); OpenPalette(PAL_NEWDIR, std::string()); } }
	else if (w == "view.toolbar") { settings.toolbar = !settings.toolbar; lastW = -1; Layout(); wimp::ForceRedraw(frameWin, 0, -8192, 8192, 0); }
	else if (w == "edit.delete") { if (editor) p.view->Send(SCI_CLEAR); }
	else if (w == "file.closefolder") {
		folder.clear();
		settings.folder.clear();
		openDirs.clear();
		folderScanned = false;
		BuildSidebar();
		Watch(STUDIO_FOLDER, folder);
	} else if (w == "file.newtemplates") NewTemplates();
	else if (w == "view.terminal") {
		if (panelOpen)
			studio_panel_hide();
		else if (!RunCommand("panel.terminal") && !panels.empty())
			studio_panel_show(panels[0].panel);
	} else if (w == "view.split") Do(nPanes == 2 ? "view.unsplit" : "view.splitright");
	else if (w == "file.save") {
		/* F3: the save box, always (Doc.Plans.DevTools 12.4) */
		if (CanSaveAs(p.doc))
			shell::SaveBox();
		else
			SaveDoc(p);
	} else if (w == "file.savenow") {
		/* the toolbar's Save and a click on the menu's: a file that has
		 * a name is saved, one that has none gets the box */
		if (p.doc != nullptr && p.doc->path.empty() && CanSaveAs(p.doc))
			shell::SaveBox();
		else
			SaveDoc(p);
	} else if (w == "file.saveall") {
		Doc *was = p.doc;
		inLayout = true;
		for (auto &d : docs)
			if (d->dirty && !d->path.empty() && d->kind == nullptr) {
				ShowDoc(p, d.get());
				SaveDoc(p);
			}
		ShowDoc(p, was);
		inLayout = false;
		Layout();
	} else if (w == "file.close") {
		if (p.doc != nullptr)
			CloseDoc(p.doc, true);
	} else if (w == "file.revert") {
		std::string data;
		if (editor && !p.doc->path.empty() && FileRead(p.doc->path, data, nullptr)) {
			Doc *d = p.doc;
			auto revert = [d] {
				std::string text;
				if (Alive(d) && Act().doc == d && FileRead(d->path, text, nullptr))
					FillDoc(Act(), *d, text);
			};
			if (d->dirty)
				shell::AskDiscard(ModifiedText(d), revert);
			else
				revert();
		}
	} else if (w == "find.open") OpenFind();
	else if (w == "find.next") { if (InputText(findIn).empty()) OpenFind(); else FindNext(true); }
	else if (w == "find.previous") { if (InputText(findIn).empty()) OpenFind(); else FindNext(false); }
	else if (w == "find.replace") ReplaceOne();
	else if (w == "find.replaceall") ReplaceAll();
	else if (w == "find.close") CloseFind();
	else if (w == "go.line") OpenPalette(PAL_LINE);
	else if (w == "palette.commands") OpenPalette(PAL_COMMANDS);
	else if (w == "palette.files") {
		if (folder.empty())
			OpenPalette(PAL_OPEN);
		else
			OpenPalette(PAL_FILES);
	} else if (w == "view.splitright") Split(false);
	else if (w == "view.splitdown") Split(true);
	else if (w == "view.unsplit") {
		if (nPanes == 2) {
			if (active == 1) {
				inLayout = true;
				ShowDoc(panes[0], panes[1].doc);
				inLayout = false;
			}
			nPanes = 1;
			active = 0;
			Layout();
			FocusEditor();
		}
	} else if (w == "view.otherpane") {
		if (nPanes == 2) {
			active = 1 - active;
			dirtyTabs = dirtyStatus = true;
			FocusEditor();
		}
	} else if (w == "view.sidebar") { settings.sidebar = !settings.sidebar; Layout(); }
	else if (w == "view.minimap") { settings.minimap = !settings.minimap; Layout(); }
	else if (w == "view.wrap") { settings.wrap = !settings.wrap; ApplySettings(); }
	else if (w == "view.whitespace") { settings.whitespace = !settings.whitespace; ApplySettings(); }
	else if (w == "view.brackets") {
		settings.bracketColours = !settings.bracketColours;
		if (!settings.bracketColours)
			for (int i = 0; i < nPanes; i++)
				if (panes[i].doc != nullptr && panes[i].doc->kind == nullptr)
					ClearBrackets(*panes[i].view);
		dirtyContext = true;
	}
	else if (w == "view.context") { settings.stickyScroll = !settings.stickyScroll; dirtyContext = true; }
	else if (w == "view.linenumbers") { settings.lineNumbers = !settings.lineNumbers; ApplySettings(); }
	else if (w == "view.nexttab" || w == "view.prevtab") {
		for (size_t i = 0; i < docs.size(); i++)
			if (docs[i].get() == p.doc) {
				const size_t n = docs.size();
				ShowDoc(p, docs[(i + (w == "view.nexttab" ? 1 : n - 1)) % n].get());
				break;
			}
	} else if (w == "bookmark.toggle") ToggleBookmark();
	else if (w == "bookmark.next") NextBookmark(true);
	else if (w == "bookmark.previous") NextBookmark(false);
	else if (w == "bookmark.clear") { if (editor) p.view->Send(SCI_MARKERDELETEALL, MARK_BOOKMARK); }
	else if (w == "fold.none") { if (editor) p.view->Send(SCI_FOLDALL, SC_FOLDACTION_EXPAND); }
	else if (w == "edit.comment") ToggleComment();
	else if (w == "edit.complete") { if (editor) Complete(p, true); }
	else if (w == "edit.clearselection") { if (editor) p.view->Send(SCI_SETEMPTYSELECTION, static_cast<uptr_t>(p.view->Send(SCI_GETCURRENTPOS))); }
	else if (w == "edit.swapcase") {
		/* Edit's Ctrl-S (c.txtedit, txtedit_swapcase): the selection's
		 * letters, each to its other case */
		if (editor) {
			View &v = *p.view;
			const sptr_t a = v.Send(SCI_GETSELECTIONSTART), e = v.Send(SCI_GETSELECTIONEND);
			std::string s = Range(v, a, e);
			for (char &c : s) {
				if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
				else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
			}
			if (e > a) {
				v.Send(SCI_SETTARGETRANGE, static_cast<uptr_t>(a), e);
				v.Send(SCI_REPLACETARGET, s.size(), S(s.c_str()));
				v.Send(SCI_SETSEL, static_cast<uptr_t>(a), e);
			}
		}
	} else if (w == "cursor.above") AddCursor(-1);
	else if (w == "cursor.below") AddCursor(1);
	else if (w == "eol.lf" || w == "eol.crlf" || w == "eol.cr") {
		if (editor) {
			const int mode = w == "eol.lf" ? SC_EOL_LF : w == "eol.crlf" ? SC_EOL_CRLF : SC_EOL_CR;
			p.view->Send(SCI_SETEOLMODE, static_cast<uptr_t>(mode));
			p.view->Send(SCI_CONVERTEOLS, static_cast<uptr_t>(mode));
			dirtyStatus = true;
		}
	} else if (w == "indent.tabs" || w == "indent.spaces") {
		if (editor) {
			p.view->Send(SCI_SETUSETABS, w == "indent.tabs");
			dirtyStatus = true;
		}
	} else if (w == "app.choices") {
		/* the same file as ours, if -choices named one */
		(void)_swix(Wimp_StartTask, _IN(0),
			    ("Run " + studioDir + ".Choices" + (choicesFile.empty() ? "" : " -choices " + choicesFile)).c_str());
	} else if (w == "app.speed") {
		speed::Run("<Wimp$ScrapDir>.StudioSpeed");
	} else if (w == "app.quit") {
		if (MayQuit([] { quitNow = true; }))
			quitNow = true;
	} else if (w.compare(0, 6, "theme.") == 0) {
		settings.theme = w.substr(6);
		ApplySettings();
	}
}

}

/* --- for the script (script.cxx) ------------------------------------------------- */

namespace frame {

int32_t WindowNamed(const std::string &name) {
	if (name == "save") return shell::saveWin;
	if (name == "close") return shell::closeWin;
	if (name == "quitbox") return shell::quitWin;
	if (name == "fileinfo") return shell::fileInfoWin;
	if (name == "info") return infoWindow;
	if (name == "frame") return frameWin;
	if (name == "side") return sideWin;
	if (name == "editor") return Act().win;
	if (name == "palette") return palIn.win;
	if (name == "palettelist") return palListWin;
	if (name == "find") return findIn.win;
	if (name == "findbar") return findWin;
	if (name == "panel") return panelOpen && panelFront >= 0 && panelFront < static_cast<int>(panels.size()) ? panels[static_cast<size_t>(panelFront)].win : 0;
	if (name == "replace") return replIn.win;
	if (name == "save") return shell::saveWin;
	if (name == "tab") return Act().doc != nullptr && Act().doc->kind != nullptr ? Act().doc->kindWindow : Act().win;
	return 0;
}

/* The middle of a thing on the screen: a toolbar button by its command,
 * a tab ("tab") or its cross ("tabclose") by number, a row of the folder
 * list ("side": -1 is the heading), a panel's name in the strip. */
bool PlaceOf(const std::string &what, int index, int *x, int *y) {
	wimp::State s {};
	if (what == "side") {
		if (!wimp::GetState(sideWin, s))
			return false;
		*x = s.x0 + 120;
		*y = (s.y1 - s.sy) - (index < 0 ? SIDE_HEAD / 2 : SIDE_HEAD + 4 + index * ROW_H + ROW_H / 2);
		return true;
	}
	if (!wimp::GetState(frameWin, s))
		return false;
	if (what == "tab" || what == "tabclose") {
		const std::vector<Rect> tabs = TabRects();
		if (index < 0 || index >= static_cast<int>(tabs.size()))
			return false;
		const Rect &r = tabs[static_cast<size_t>(index)];
		*x = s.x0 + (what == "tab" ? r.x0 + 40 : r.x1 - 30);
		*y = s.y1 - (r.y0 + r.y1) / 2;
		return true;
	}
	if (what == "strip") {
		int px = rStrip.x0 + 8;
		for (size_t i = 0; i < panels.size(); i++) {
			if (SidePanel(i))
				continue;
			std::string name = panels[i].panel->name;
			if (panels[i].badge >= 0)
				name += " " + std::to_string(panels[i].badge);
			const int w = wimp::TextWidth(name.c_str()) + 40;
			if (static_cast<int>(i) == index) {
				*x = s.x0 + px + w / 2;
				*y = s.y1 - (rStrip.y0 + rStrip.y1) / 2;
				return true;
			}
			px += w + 2;
		}
		return false;
	}
	for (int i = 0; i < MAIN_TOOLS; i++)
		if (what == mainTools[i].command) {
			int x0 = 0, x1 = 0;
			(void)toolbar::Place(mainTools, MAIN_TOOLS, i, &x0, &x1);
			*x = s.x0 + (x0 + x1) / 2;
			*y = s.y1 - TOOL_H / 2;
			return true;
		}
	return false;
}

/* What is showing, a line a thing: the script's report has it, so that a
 * run can be checked without reading a picture. */
std::string Describe() {
	std::string out = "folder: " + folder + "\n";
	out += std::string("sidebar: ") + (settings.sidebar && wimp::IsOpen(sideWin) ? "shown" : "hidden") + ", " +
	       std::to_string(sideRows.size()) + " rows\n";
	for (size_t i = 0; i < sideRows.size() && i < 40; i++)
		out += "  row " + std::to_string(i) + ": " + std::string(static_cast<size_t>(sideRows[i].depth) * 2, ' ') +
		       sideRows[i].e.name + (sideRows[i].e.dir ? (openDirs.count(sideRows[i].path) ? " (open folder)" : " (folder)") : "") + "\n";
	for (size_t i = 0; i < docs.size(); i++)
		out += "tab " + std::to_string(i) + ": " + docs[i]->title + (docs[i]->kind != nullptr ? std::string(" [") + docs[i]->kind->name + "]" : "") +
		       (docs[i].get() == Act().doc ? " (front)" : "") + (docs[i]->dirty ? " *" : "") + "\n";
	out += "panes: " + std::to_string(nPanes) + ", panel: " + (panelOpen && panelFront >= 0 ? panels[static_cast<size_t>(panelFront)].panel->name : "none") +
	       ", find: " + (findOpen ? "open" : "closed") + ", palette: " + std::to_string(static_cast<int>(palMode)) + "\n";
	out += "status: " + statusText + " | " + statusRight + "\n";
	if (Act().doc != nullptr && Act().doc->kind == nullptr)
		out += "top line: " + std::to_string(Act().view->Send(SCI_GETFIRSTVISIBLELINE) + 1) + "\n";
	out += "tip: " + toolbar::TipText() + "\n";
	/* runs of text painted again because another task had changed the
	 * Font Manager's colours under them (PlatRISCOS.cxx, Paint) */
	out += "font colour clashes: " + std::to_string(Scintilla::Internal::RiscOS::Count().colourClashes) + "\n";
	out += "block: " + contextText + (contextLine >= 0 ? " @" + std::to_string(contextLine + 1) : std::string()) + "\n";
	return out;
}

/* The caret back in the editor, after one of the boxes has gone. */
void Focus() {
	if (Visible())
		FocusEditor();
}

bool IsModified(const std::string &path) {
	const Doc *d = FindDoc(path);
	return d != nullptr && d->dirty;
}

void Reload(const std::string &path) {
	Doc *d = FindDoc(path);
	std::string text;
	if (d == nullptr || d->kind != nullptr || !FileRead(path, text, nullptr))
		return;
	Pane &p = Act();
	Doc *was = p.doc;
	if (was != d)
		ShowDoc(p, d);
	FillDoc(p, *d, text);
	if (was != d && was != nullptr)
		ShowDoc(p, was);
	dirtyTabs = dirtyStatus = true;
}

void StatusChanged() {
	dirtyStatus = true;
	if (Visible())
		Settle();
}

void NewTemplates() {
	for (const studio_tabkind *k : tabKinds)
		if (strcmp(k->name, "Design") == 0) {
			studio_tab_open(k, "");
			return;
		}
	Status("The Designer is not in this build");
}

}

/* --- what the parts are given (parts/studio_parts.h, panel.h, tabkind.h) --------- */

extern "C" {

int32_t studio_frame_window(void) { return frameWin; }
int32_t studio_task(void) { return taskHandle; }
const char *studio_folder(void) { return folder.c_str(); }
const char *studio_dir(void) { return studioDir.c_str(); }

void studio_open_at(const char *path, int line, int column) {
	frame::OpenFile(path);
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr || strcasecmp(p.doc->path.c_str(), path) != 0 || line < 1)
		return;
	p.view->Send(SCI_ENSUREVISIBLEENFORCEPOLICY, static_cast<uptr_t>(line - 1));
	const sptr_t pos = p.view->Send(SCI_FINDCOLUMN, static_cast<uptr_t>(line - 1), column > 0 ? column - 1 : 0);
	p.view->Send(SCI_GOTOPOS, static_cast<uptr_t>(pos));
	p.view->Send(SCI_VERTICALCENTRECARET);
	p.view->Flush();
}

const char *studio_active_path(void) {
	return Act().doc != nullptr ? Act().doc->path.c_str() : "";
}

const char *studio_active_text(size_t *length) {
	Pane &p = Act();
	if (p.doc == nullptr || p.doc->kind != nullptr)
		return nullptr;
	if (length != nullptr)
		*length = static_cast<size_t>(p.view->Send(SCI_GETLENGTH));
	return reinterpret_cast<const char *>(p.view->Send(SCI_GETCHARACTERPOINTER));
}

void studio_status(const char *text) { frame::Status(text); }

void studio_status_item(const char *owner, const char *text, const char *command) {
	for (StatusItem &i : statusItems)
		if (i.owner == owner) {
			if (i.text == text)
				return;
			i.text = text;
			i.command = command != nullptr ? command : "";
			frame::StatusChanged();
			return;
		}
	statusItems.push_back({ owner, text, command != nullptr ? command : "" });
	frame::StatusChanged();
}

void studio_margin_click(bool (*fn)(const char *path, int line)) { marginClick = fn; }

void studio_mark(const char *owner, const char *path, int line, int kind, const char *text) {
	marks.push_back({ owner, path, text != nullptr ? text : "", line, kind });
	for (int i = 0; i < nPanes; i++)
		if (panes[i].doc != nullptr && strcasecmp(panes[i].doc->path.c_str(), path) == 0)
			ApplyMarks(panes[i]);
}

void studio_marks_clear(const char *owner, const char *path) {
	marks.erase(std::remove_if(marks.begin(), marks.end(), [&](const Mark &m) {
		return m.owner == owner && (path == nullptr || strcasecmp(m.path.c_str(), path) == 0);
	}), marks.end());
	for (int i = 0; i < nPanes; i++)
		ApplyMarks(panes[i]);
}

long studio_theme_colour(const char *name) {
	for (int i = 0; i < C_COUNT; i++)
		if (strcmp(name, colNames[i]) == 0)
			return static_cast<long>(theme.col[i]);
	if (strncmp(name, "token ", 6) == 0)
		for (int i = 0; i < T_COUNT; i++)
			if (strcmp(name + 6, tokNames[i]) == 0)
				return static_cast<long>(theme.tok[i].fg);
	return -1;
}

const char *studio_font(int *size) {
	if (size != nullptr)
		*size = settings.fontSize;
	return settings.font.c_str();
}

void studio_command_register(const char *id, const char *name, void (*run)(void), int key) {
	Commands().push_back({ id, name, run, key, key });
}

void studio_wake(void (*fn)(void *data), void *data) {
	osmutex_lock(&wakeLock);
	if (wakeCount < WAKES) {
		wakeRing[(wakeHead + wakeCount) % WAKES] = { fn, data };
		wakeCount++;
	}
	osmutex_unlock(&wakeLock);
	__atomic_or_fetch(&pollWord, 2u, __ATOMIC_RELEASE);
}

void studio_file_state(const char *owner, const char *path, const char *letter, int kind) {
	fileStates.push_back({ owner, path, letter, kind });
	if (sideWin != 0)
		wimp::ForceRedraw(sideWin, 0, -1000000, 4096, 0);
}

void studio_file_states_clear(const char *owner) {
	fileStates.erase(std::remove_if(fileStates.begin(), fileStates.end(),
					[&](const FileState &f) { return f.owner == owner; }), fileStates.end());
	if (sideWin != 0)
		wimp::ForceRedraw(sideWin, 0, -1000000, 4096, 0);
}

const char *studio_file_state_of(const char *path) {
	for (const FileState &f : fileStates)
		if (strcasecmp(f.path.c_str(), path) == 0)
			return f.letter.c_str();
	return "";
}

int studio_marks_on(const char *owner, const char *path, int kind) {
	int n = 0;
	for (const Mark &m : marks)
		if (m.owner == owner && m.kind == kind && strcasecmp(m.path.c_str(), path) == 0)
			n++;
	return n;
}

void studio_watch(void (*changed)(int what, const char *path)) { watchers.push_back(changed); }

uint32_t studio_poll_bit(void (*fn)(void), volatile uint32_t **word) {
	const uint32_t bit = 4u << pollBits.size();
	if (pollBits.size() >= 24)
		return 0;
	pollBits.push_back({ bit, fn });
	if (word != nullptr)
		*word = &pollWord;
	return bit;
}

void studio_menu(const char *title, const char *const *items, int count, int x, int y,
		 void (*chosen)(void *data, int item), void *data) {
	menuChosen = chosen;
	menuData = data;
	winMenuUp = false;
	wimp::Menu(title, items, count, x, y);
}

void studio_null_register(bool (*wants)(void), void (*null)(int32_t *block)) {
	nullHooks.push_back({ wants, null });
}

bool studio_command(const char *id) { return RunCommand(id); }

void studio_panel_register(const studio_panel *panel) {
	panels.push_back({ panel, 0, -1, false });
}

void studio_panel_show(const studio_panel *panel) {
	for (size_t i = 0; i < panels.size(); i++)
		if (panels[i].panel == panel) {
			if (SidePanel(i)) {
				sideMode = static_cast<int>(i);
				settings.sidebar = true;
			} else {
				panelFront = static_cast<int>(i);
				panelOpen = true;
			}
			Layout();
		}
}

void studio_panel_hide(void) {
	panelOpen = false;
	Layout();
}

void studio_panel_badge(const studio_panel *panel, int count) {
	for (PanelSlot &s : panels)
		if (s.panel == panel)
			s.badge = count;
	RedrawPlace(rStrip);
	RedrawPlace(rAct);
	dirtyStatus = true;
}

void studio_tabkind_register(const studio_tabkind *kind) {
	tabKinds.push_back(kind);
}

void studio_tab_open(const studio_tabkind *kind, const char *path) {
	for (auto &d : docs)
		if (d->kind == kind && d->path == path) {
			ShowDoc(Act(), d.get());
			return;
		}
	int32_t window = 0;
	void *instance = kind->open != nullptr ? kind->open(path, &window) : nullptr;
	if (instance == nullptr) {
		frame::Status(std::string(kind->name) + ": '" + path + "' could not be opened");
		return;
	}
	auto d = std::make_unique<Doc>();
	d->kind = kind;
	d->instance = instance;
	d->kindWindow = window;
	d->path = path;
	d->title = Leaf(path);
	/* a new one, with no file yet: what the kind calls it */
	if (d->title.empty())
		d->title = kind->title != nullptr && kind->title(instance) != nullptr ? kind->title(instance) : kind->name;
	docs.push_back(std::move(d));
	ShowDoc(Act(), docs.back().get());
	frame::Show();
}

void studio_tab_changed(void *) {
	dirtyTabs = true;
	RedrawPlace(rTabs);
}

void studio_language_register(const studio_language *l) {
	Language n = { l->name, l->lexilla != nullptr ? l->lexilla : "null", l->exts != nullptr ? l->exts : "",
		       l->leaves != nullptr ? l->leaves : "", l->filetype,
		       { l->keywords[0] ? l->keywords[0] : "", l->keywords[1] ? l->keywords[1] : "",
			 l->keywords[2] ? l->keywords[2] : "" },
		       l->styles != nullptr ? l->styles : "", l->line_comment != nullptr ? l->line_comment : "", 1,
		       l->lexer, l->to_text, l->from_text };
	/* before Text, which takes what nothing else does */
	languages.push_front(n);        /* a deque: the tabs already open keep their Language */
}

void studio_completion_register(const studio_completion *source) {
	completions.push_back(source);
}

}

/* The parts built in (parts/parts.def). */
extern "C" {
#define PART(name) void studio_part_##name##_init(void);
#include "../parts/parts.def"
#undef PART
}

void frame::Quit() { Watch(STUDIO_QUIT, std::string()); }

void frame::StartParts() {
	welcome::Start();
	shell::Start();
	project::Start();
#define PART(name) studio_part_##name##_init();
#include "../parts/parts.def"
#undef PART
}
