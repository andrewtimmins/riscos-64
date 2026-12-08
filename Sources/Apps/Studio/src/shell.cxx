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

/* shell.cxx: the smaller things a desktop editor owes the desktop
 * (Doc.Plans.DevTools 10.6):
 *
 *   - Message_DataOpen: a double click in the Filer on a file of one of
 *     the types in the choice "opentypes" opens it here while !Studio is
 *     loaded (PRM 3-253: acknowledged with Message_DataLoadAck);
 *   - the save box, RISC OS's one way to save (Doc.Plans.DevTools 12.4):
 *     a file icon to drag to a directory display (Message_DataSave,
 *     DataSaveAck, DataLoad: PRM 3-250), or a whole name typed and Save
 *     or Return; the whole file or the selection;
 *   - the box that asks about unsaved work (Discard, Cancel, Save) and
 *     "About this file" (12.5, 12.3);
 *   - the open tabs and where the caret was in each, kept beside the
 *     choices and opened again at the next start;
 *   - snippets: the built-in ones (a SWI call, the Wimp poll loop, a
 *     module header) and the user's, Choices:Studio.Snippets;
 *   - Message_StudioChoicesChanged (&831C1, Doc.Plans.Allocations): the
 *     Choices window has saved, so the choices are read again.
 */

#include "studio.h"
#include "wimp.h"

extern "C" {
#include "appspace.h"
}

int32_t infoWindow = 0;                        /* the program information box (main.cxx loads it) */

namespace shell {

int32_t saveWin = 0, closeWin = 0, quitWin = 0, fileInfoWin = 0, asking = 0;
int boxAtX = 0, boxAtY = 0;
static char fallbackName[256];
char *saveName = fallbackName;                 /* the save box's writable icon */

namespace {

constexpr int M_DATASAVE = 1, M_DATASAVEACK = 2, M_DATALOAD = 3, M_DATALOADACK = 4, M_DATAOPEN = 5;
constexpr int SAVE_W = 308, SAVE_H = 296;
int saveType = 0xFFF;
int32_t saveRef = 0;
bool saveDragging = false;

std::string Beside(const char *leaf, bool write) {
	if (!choicesFile.empty())
		return Parent(choicesFile) + "." + leaf;
	return std::string(write ? "<Choices$Write>.Studio." : "Choices:Studio.") + leaf;
}

/* --- Message_DataOpen ------------------------------------------------------------ */

bool Claims(int type) {
	const char *p = settings.openTypes.c_str();
	while (*p) {
		char *end = nullptr;
		const long t = strtol(p, &end, 16);
		if (end == p)
			break;
		if (t == type)
			return true;
		p = end;
	}
	return false;
}

/* --- the boxes: making them ------------------------------------------------------ */

/* The boxes are made here, icon for icon as the originals' templates
 * have them (Doc.Plans.DevTools 12.4, 12.5), not loaded from a file, so
 * that they are the same in the tests. */
constexpr uint32_t I_TEXT = 0x1, I_SPRITE = 0x2, I_BORDER = 0x4, I_HC = 0x8, I_VC = 0x10, I_FILLED = 0x20,
		   I_IND = 0x100, I_RJ = 0x200, I_SHADED = 1u << 22, I_SELECTED = 1u << 21;
constexpr uint32_t FG7 = 7u << 24, BG1 = 1u << 28;
inline uint32_t Bt(unsigned n) { return n << 12; }

/* An icon with indirected text of its own (room characters) and a
 * validation string; its number. */
int Icon(int32_t window, int x0, int y0, int x1, int y1, uint32_t flags, const char *text, const char *valid, size_t room = 0,
	 char **buffer = nullptr) {
	struct { int32_t window, x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic = {};
	room = std::max(room, strlen(text) + 1);
	char *t = static_cast<char *>(appspace_malloc(room));
	char *v = valid != nullptr ? static_cast<char *>(appspace_malloc(strlen(valid) + 1)) : nullptr;
	long handle = -1;
	if (t == nullptr)
		return -1;
	memset(t, 0, room);
	strcpy(t, text);
	if (v != nullptr)
		strcpy(v, valid);
	ic.window = window;
	ic.x0 = x0; ic.y0 = y0; ic.x1 = x1; ic.y1 = y1;
	ic.flags = flags | I_IND;
	ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(t));
	ic.data[1] = v != nullptr ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(v)) : (flags & I_TEXT ? 0xFFFFFFFFu : 1u);
	ic.data[2] = static_cast<uint32_t>(room);
	(void)_swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), 0L, &ic, &handle);
	if (buffer != nullptr)
		*buffer = t;
	return static_cast<int>(handle);
}

int Action(int32_t window, int x0, int y0, int x1, int y1, const char *text, bool isDefault) {
	return Icon(window, x0, y0, x1, y1, I_TEXT | I_BORDER | I_HC | I_VC | I_FILLED | Bt(3) | FG7 | BG1, text,
		    isDefault ? "R6,3" : "R5,3");
}

void SetIcon(int32_t window, int icon, uint32_t eor, uint32_t clear) {
	int32_t b[4] = { window, icon, static_cast<int32_t>(eor), static_cast<int32_t>(clear) };
	(void)_swix(Wimp_SetIconState, _IN(1), b);
}

bool IconSelected(int32_t window, int icon) {
	int32_t b[10] = { window, icon };
	if (_swix(Wimp_GetIconState, _IN(1), b) != nullptr)
		return false;
	return (static_cast<uint32_t>(b[6]) & I_SELECTED) != 0;
}

/* A dialogue box's window: a title bar to move it by and nothing else
 * (no close icon: SG p48). */
int32_t Box(int w, int h, const char *title) {
	const int32_t win = wimp::Create(wimp::WF_NEW | wimp::WF_MOVEABLE | wimp::WF_TITLE, 0, w, h, 1);
	if (win != 0)
		wimp::SetTitle(win, title);
	return win;
}

/* Open a box as RISC_OSLib's c.dbox does one that no menu led to: a menu
 * of its own by the pointer, so that a click outside it or Escape takes
 * it away. */
void OpenByPointer(int32_t window) {
	int32_t ptr[5] = {};
	(void)_swix(Wimp_GetPointerInfo, _IN(1), ptr);
	if (boxAtX != 0 || boxAtY != 0) {               /* the script's: it may not move the pointer */
		ptr[0] = boxAtX + 48;
		ptr[1] = boxAtY - 48;
	}
	(void)_swix(Wimp_CreateMenu, _INR(1, 3), static_cast<long>(window), static_cast<long>(ptr[0] - 48), static_cast<long>(ptr[1] + 48));
}

void Caret(int32_t window, int icon, int index) {
	(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(window), static_cast<long>(icon), 0L, 0L, -1L,
		    static_cast<long>(index));
}

/* --- the save box ---------------------------------------------------------------- */

/* 5.30's Toolbox SaveAs object (Toolbox.SaveAs Resources.UK.Res,
 * _SaveAs1), the box the Style Guide draws (p57), box for box. */
enum { SV_FILE, SV_NAME, SV_SELECTION, SV_CANCEL, SV_SAVE };
constexpr int FILE_X0 = 116, FILE_Y0 = -84, FILE_X1 = 188, FILE_Y1 = -12;
char *saveSpriteAt = nullptr;
std::string wholeName;                          /* the name before Selection was switched on */
std::function<void()> afterSave;

void MakeSaveBox() {
	char *name = nullptr;
	saveWin = Box(SAVE_W, SAVE_H, "Save as");
	if (saveWin == 0)
		return;
	/* the file, to drag (button type 6: click and drag) */
	(void)Icon(saveWin, FILE_X0, FILE_Y0, FILE_X1, FILE_Y1, I_SPRITE | I_HC | I_VC | Bt(6) | FG7 | BG1, "file_fff", nullptr, 16,
		   &saveSpriteAt);
	/* no spaces in a name: SG p23 */
	(void)Icon(saveWin, 36, -144, 276, -92, I_TEXT | I_BORDER | I_VC | I_FILLED | Bt(15) | FG7, "", "a~ ;Pptr_write", 256, &name);
	(void)Icon(saveWin, 12, -204, 224, -160, I_TEXT | I_SPRITE | I_VC | I_FILLED | Bt(11) | FG7 | BG1, "Selection", "Soptoff,opton");
	(void)Action(saveWin, 12, -276, 140, -224, "Cancel", false);
	(void)Action(saveWin, 168, -284, 296, -216, "Save", true);
	saveName = name != nullptr ? name : fallbackName;
}

bool WholeName(const char *name) {
	return strchr(name, '.') != nullptr || strchr(name, ':') != nullptr;
}

bool SelectionOn() {
	return saveWin != 0 && IconSelected(saveWin, SV_SELECTION);
}

/* Write what the box is saving to a file: the selection, or the tab
 * (which then has that name).  home is false if the file is another
 * program's scrap copy: the tab keeps its name. */
bool SaveTo(const std::string &path, bool home) {
	if (SelectionOn()) {
		std::string text;
		if (!frame::SelectionText(text))
			return false;
		if (!FileWrite(path, text, saveType)) {
			const _kernel_oserror *e = _kernel_last_oserror();
			wimp::Report(e != nullptr ? e->errmess : "The selection could not be saved");
			return false;
		}
		frame::Status("Selection saved as " + path);
		return true;
	}
	const std::string was = frame::ActivePath(nullptr);
	if (!frame::SaveAs(path))
		return false;
	if (!home && !was.empty())
		(void)frame::SaveAs(was);
	return true;
}

/* Saved: the box and the menu go (unless Adjust did it: SG p23), and
 * whatever was waiting for the save (a tab being closed) goes on. */
void Saved(bool adjust) {
	const bool whole = !SelectionOn();
	if (!adjust) {
		wimp::MenuClose();
		frame::Focus();
	}
	if (whole && afterSave) {
		const std::function<void()> then = std::move(afterSave);
		afterSave = nullptr;
		then();
	}
}

void SaveTyped(bool adjust) {
	if (!WholeName(saveName)) {
		/* RISC_OSLib's saveas1 */
		wimp::Report("To save, drag the icon to a directory display");
		return;
	}
	int type = 0;
	if (FileInfo(saveName, &type, nullptr, nullptr) && type == 2) {
		wimp::Report("That is a directory");
		return;
	}
	if (SaveTo(saveName, true))
		Saved(adjust);
}

void SelectionClicked() {
	const bool on = SelectionOn();
	if (on) {
		wholeName = saveName;
		/* SG p57: so that the whole file is not written over by a part
		 * of it */
		strcpy(saveName, "Selection");
	} else
		snprintf(saveName, 256, "%s", wholeName.c_str());
	SetIcon(saveWin, SV_NAME, 0, 0);
	Caret(saveWin, SV_NAME, static_cast<int>(strlen(saveName)));
}

void DragStart() {
	wimp::State s {};
	if (!wimp::GetState(saveWin, s))
		return;
	const int ox = s.x0 - s.sx, oy = s.y1 - s.sy;
	int32_t drag[10] = { saveWin, 5, ox + FILE_X0, oy + FILE_Y0, ox + FILE_X1, oy + FILE_Y1, 0, 0, 0x7FFFFFF, 0x7FFFFFF };
	drag[6] = -0x7FFFFFF;
	drag[7] = -0x7FFFFFF;
	saveDragging = _swix(Wimp_DragBox, _IN(1), drag) == nullptr;
}

/* The drag has ended: ask whoever is under the pointer to take the file. */
void DragEnd() {
	int32_t ptr[5] = {};
	static int32_t m[64];
	saveDragging = false;
	if (_swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr || ptr[3] == saveWin)
		return;
	const std::string leaf = Leaf(saveName);
	memset(m, 0, sizeof m);
	m[0] = 256;
	m[4] = M_DATASAVE;
	m[5] = ptr[3];
	m[6] = ptr[4];
	m[7] = ptr[0];
	m[8] = ptr[1];
	m[9] = 0;
	m[10] = saveType;
	snprintf(reinterpret_cast<char *>(m + 11), 200, "%s", leaf.empty() ? "Untitled" : leaf.c_str());
	if (_swix(Wimp_SendMessage, _INR(0, 3), 18L, m, static_cast<long>(ptr[3]), static_cast<long>(ptr[4])) == nullptr)
		saveRef = m[2];
}

/* Fill the box in for the tab in front; false if it has nothing to save. */
bool PrepareSaveBox() {
	int type = 0xFFF;
	std::string selection;
	const std::string path = frame::ActivePath(&type);
	if (type < 0)
		return false;
	if (saveWin == 0)
		MakeSaveBox();
	if (saveWin == 0)
		return false;
	saveType = type;
	char sprite[16];
	snprintf(sprite, sizeof sprite, "file_%03x", static_cast<unsigned>(type) & 0xFFF);
	if (!wimp::SpriteExists(sprite))
		strcpy(sprite, "file_xxx");
	if (saveSpriteAt != nullptr)
		strcpy(saveSpriteAt, sprite);
	/* its whole name if it has one, so that Save or Return saves it
	 * where it is; else the name in its tab, to be dragged (SG p57) */
	snprintf(saveName, 256, "%s", path.empty() ? frame::ActiveTitle().c_str() : path.c_str());
	for (char *c = saveName; *c; c++)
		if (*c == ' ')
			*c = '_';
	wholeName = saveName;
	/* Selection: always off when the box opens, shaded if there is
	 * none (SG p41) */
	SetIcon(saveWin, SV_SELECTION, frame::SelectionText(selection) ? 0 : I_SHADED, I_SHADED | I_SELECTED);
	SetIcon(saveWin, SV_FILE, 0, 0);
	SetIcon(saveWin, SV_NAME, 0, 0);
	return true;
}

/* --- unsaved work: Discard, Cancel, Save ----------------------------------------- */

/* 5.30 Edit's "close" and "quit" templates (EditApp Resources.UK.
 * Templates), box for box; the words are its Messages' txt6 to txt9
 * (Doc.Plans.DevTools 12.5). */
enum { AK_DISCARD, AK_TEXT, AK_CANCEL, AK_SAVE };
char *closeText = nullptr, *quitText = nullptr;
std::function<void()> askSave, askDiscard;

void MakeAskBoxes() {
	closeWin = Box(738, 276, "Studio");
	if (closeWin != 0) {
		(void)Action(closeWin, 66, -256, 208, -204, "Discard", false);
		(void)Icon(closeWin, 6, -196, 734, -4, I_TEXT | I_HC | I_VC | FG7 | BG1, "", "L40", 300, &closeText);
		(void)Action(closeWin, 300, -256, 442, -204, "Cancel", false);
		(void)Action(closeWin, 530, -264, 672, -196, "Save", true);
	}
	quitWin = Box(738, 276, "Studio");
	if (quitWin != 0) {
		(void)Action(quitWin, 66, -256, 208, -204, "Discard", false);
		(void)Icon(quitWin, 6, -204, 734, -4, I_TEXT | I_HC | I_VC | FG7 | BG1, "", "L40", 300, &quitText);
		(void)Action(quitWin, 542, -256, 686, -204, "Cancel", false);
	}
}

void Ask(int32_t window, char *textAt, const std::string &text) {
	if (window == 0 || textAt == nullptr)
		return;
	snprintf(textAt, 300, "%s", text.c_str());
	SetIcon(window, AK_TEXT, 0, 0);
	asking = window;
	OpenByPointer(window);
	/* the caret, unseen, so that Return and Escape come here (SG p50) */
	Caret(window, -1, -1);
}

void Answer(int icon, bool adjust) {
	const std::function<void()> save = std::move(askSave), discard = std::move(askDiscard);
	const bool wasClose = asking == closeWin;
	askSave = nullptr;
	askDiscard = nullptr;
	asking = 0;
	(void)adjust;
	wimp::MenuClose();
	frame::Focus();
	if (icon == AK_DISCARD) {
		if (discard)
			discard();
	} else if (icon == AK_SAVE && wasClose) {
		if (save)
			save();
	}
}

/* --- about this file ------------------------------------------------------------- */

/* 5.30 Edit's "fileInfo" (Misc > File): Modified?, Type, the name, Size,
 * Date (SG p25). */
enum { FI_SPRITE, FI_MODIFIED, FI_TYPE, FI_NAME, FI_SIZE, FI_DATE };
char *fiText[6];

void MakeFileInfo() {
	const uint32_t label = I_TEXT | I_VC | I_RJ | FG7 | BG1, value = I_TEXT | I_BORDER | I_HC | I_VC | I_FILLED | FG7 | BG1;
	fileInfoWin = Box(582, 356, "About this file");
	if (fileInfoWin == 0)
		return;
	(void)Icon(fileInfoWin, 74, -148, 158, -60, I_SPRITE | I_HC | I_VC | FG7 | BG1, "file_fff", nullptr, 16, &fiText[FI_SPRITE]);
	(void)Icon(fileInfoWin, 352, -104, 574, -52, value, "", "R2", 8, &fiText[FI_MODIFIED]);
	(void)Icon(fileInfoWin, 352, -164, 574, -112, value, "", "R2", 24, &fiText[FI_TYPE]);
	(void)Icon(fileInfoWin, 6, -224, 574, -172, value | I_RJ, "", "R2", 256, &fiText[FI_NAME]);
	(void)Icon(fileInfoWin, 100, -284, 574, -232, value, "", "R2", 24, &fiText[FI_SIZE]);
	(void)Icon(fileInfoWin, 100, -344, 574, -292, value, "", "R2", 40, &fiText[FI_DATE]);
	(void)Icon(fileInfoWin, 196, -104, 348, -56, label, "Modified?", nullptr);
	(void)Icon(fileInfoWin, 258, -164, 348, -116, label, "Type", nullptr);
	(void)Icon(fileInfoWin, 2, -284, 94, -236, label, "Size", nullptr);
	(void)Icon(fileInfoWin, 4, -344, 96, -296, label, "Date", nullptr);
}

void PrepareFileInfo() {
	int type = 0xFFF, object = 0;
	long size = 0;
	bool modified = false;
	const std::string path = frame::ActivePath(&type);
	if (fileInfoWin == 0)
		MakeFileInfo();
	if (fileInfoWin == 0)
		return;
	if (type < 0)
		type = 0xFFF;
	size = frame::ActiveSize(&modified);
	char sprite[16], name[16] = "", date[40] = "";
	snprintf(sprite, sizeof sprite, "file_%03x", static_cast<unsigned>(type) & 0xFFF);
	if (!wimp::SpriteExists(sprite))
		strcpy(sprite, "file_xxx");
	strcpy(fiText[FI_SPRITE], sprite);
	/* Edit's txt66 and txt67 */
	strcpy(fiText[FI_MODIFIED], modified ? "YES" : "NO");
	{
		long a = 0, b = 0;
		if (_swix(OS_FSControl, _IN(0) | _IN(2) | _OUTR(2, 3), 18L, static_cast<long>(type), &a, &b) == nullptr) {
			memcpy(name, &a, 4);
			memcpy(name + 4, &b, 4);
			name[8] = 0;
			for (int i = 7; i >= 0 && name[i] == ' '; i--)
				name[i] = 0;
		}
	}
	snprintf(fiText[FI_TYPE], 24, "%s (%03x)", name, static_cast<unsigned>(type) & 0xFFF);
	snprintf(fiText[FI_NAME], 256, "%s", path.empty() ? "<untitled>" : path.c_str());
	snprintf(fiText[FI_SIZE], 24, "%ld", size);
	if (!path.empty() && FileInfo(path, &object, nullptr, nullptr) && object == 1) {
		long load = 0, exec = 0;
		if (_swix(OS_File, _INR(0, 1) | _OUTR(2, 3), 17L, path.c_str(), &load, &exec) == nullptr &&
		    (static_cast<unsigned long>(load) & 0xFFF00000ul) == 0xFFF00000ul) {
			unsigned char stamp[5] = { static_cast<unsigned char>(exec), static_cast<unsigned char>(exec >> 8),
						   static_cast<unsigned char>(exec >> 16), static_cast<unsigned char>(exec >> 24),
						   static_cast<unsigned char>(load) };
			if (_swix(OS_ConvertStandardDateAndTime, _INR(0, 2), stamp, date, static_cast<long>(sizeof date)) != nullptr)
				date[0] = 0;
		}
	}
	snprintf(fiText[FI_DATE], 40, "%s", date);
	for (int i = 0; i <= FI_DATE; i++)
		SetIcon(fileInfoWin, i, 0, 0);
}

/* --- snippets -------------------------------------------------------------------- */

struct Snippet {
	std::string language, name, text;       /* "|" in the text is where the caret goes */
};
std::vector<Snippet> snippets;
std::vector<std::string> snippetNames;          /* the commands' names must stay put */

const char *const builtIn =
	"[C] SWI call\n"
	"_kernel_oserror *e = _swix(|, _INR(0, 1) | _OUT(0), 0L, 0L, &result);\n"
	"if (e != NULL)\n"
	"\treturn e;\n"
	"[C] Wimp poll loop\n"
	"static int32_t block[64];\n"
	"bool quit = false;\n"
	"while (!quit) {\n"
	"\tlong reason = 0;\n"
	"\tif (_swix(Wimp_Poll, _INR(0, 1) | _OUT(0), 1L, block, &reason) != NULL)\n"
	"\t\tbreak;\n"
	"\tswitch (reason) {\n"
	"\tcase 1: /* Redraw_Window_Request */\n"
	"\t\t|\n"
	"\t\tbreak;\n"
	"\tcase 2: /* Open_Window_Request */\n"
	"\t\t(void)_swix(Wimp_OpenWindow, _IN(1), block);\n"
	"\t\tbreak;\n"
	"\tcase 3: /* Close_Window_Request */\n"
	"\t\t(void)_swix(Wimp_CloseWindow, _IN(1), block);\n"
	"\t\tbreak;\n"
	"\tcase 17:\n"
	"\tcase 18: /* User_Message */\n"
	"\t\tif (block[4] == 0) /* Message_Quit */\n"
	"\t\t\tquit = true;\n"
	"\t\tbreak;\n"
	"\t}\n"
	"}\n"
	"[C] Module header\n"
	"/* The module's entries (Doc.Interface.Modules): made into the header by the\n"
	" * build from this table. */\n"
	"_kernel_oserror *module_init(const char *tail, int podule, void *pw)\n"
	"{\n"
	"\t|\n"
	"\treturn NULL;\n"
	"}\n"
	"\n"
	"_kernel_oserror *module_final(int fatal, int podule, void *pw)\n"
	"{\n"
	"\treturn NULL;\n"
	"}\n"
	"\n"
	"_kernel_oserror *module_swi(int number, _kernel_swi_regs *r, void *pw)\n"
	"{\n"
	"\treturn NULL;\n"
	"}\n"
	"[BBC BASIC] SWI call\n"
	"SYS \"|\",0,0 TO result%\n"
	"[BBC BASIC] Wimp poll loop\n"
	"DIM block% 255\n"
	"quit%=FALSE\n"
	"REPEAT\n"
	"  SYS \"Wimp_Poll\",1,block% TO reason%\n"
	"  CASE reason% OF\n"
	"    WHEN 1:|\n"
	"    WHEN 2:SYS \"Wimp_OpenWindow\",,block%\n"
	"    WHEN 3:SYS \"Wimp_CloseWindow\",,block%\n"
	"    WHEN 17,18:IF block%!16=0 THEN quit%=TRUE\n"
	"  ENDCASE\n"
	"UNTIL quit%\n"
	"[Obey] Run file\n"
	"Set |$Dir <Obey$Dir>\n"
	"WimpSlot -min 256K -max 256K\n"
	"Run <Obey$Dir>.!RunImage %*0\n";

void ParseSnippets(const std::string &text) {
	size_t at = 0;
	Snippet *now = nullptr;
	while (at < text.size()) {
		size_t end = text.find('\n', at);
		if (end == std::string::npos)
			end = text.size();
		const std::string l = text.substr(at, end - at);
		at = end + 1;
		const size_t close = l.find("] ");
		if (!l.empty() && l[0] == '[' && close != std::string::npos) {
			const std::string language = l.substr(1, close - 1), name = l.substr(close + 2);
			now = nullptr;
			for (Snippet &s : snippets)             /* the user's replaces ours of the same name */
				if (s.language == language && s.name == name) {
					s.text.clear();
					now = &s;
				}
			if (now == nullptr) {
				snippets.push_back({ language, name, std::string() });
				now = &snippets.back();
			}
		} else if (now != nullptr)
			now->text += l + "\n";
	}
}

void Insert(size_t index) {
	View *v = frame::Active();
	if (v == nullptr || index >= snippets.size())
		return;
	const Snippet &s = snippets[index];
	const sptr_t pos = v->Send(SCI_GETCURRENTPOS);
	const sptr_t line = v->Send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos));
	const sptr_t indent = v->Send(SCI_GETLINEINDENTATION, static_cast<uptr_t>(line));
	const bool tabs = v->Send(SCI_GETUSETABS) != 0;
	const int width = static_cast<int>(v->Send(SCI_GETTABWIDTH));
	std::string lead;
	if (tabs)
		lead.assign(static_cast<size_t>(indent / std::max(1, width)), '\t');
	else
		lead.assign(static_cast<size_t>(indent), ' ');
	std::string text = s.text;
	if (!text.empty() && text.back() == '\n')
		text.pop_back();
	std::string out;
	long caret = -1;
	for (size_t i = 0; i < text.size(); i++) {
		const char c = text[i];
		if (c == '|' && caret < 0 && (i == 0 || text[i - 1] != '|') && (i + 1 >= text.size() || text[i + 1] != '|')) {
			caret = static_cast<long>(out.size());
			continue;
		}
		if (c == '\t' && !tabs) {
			out.append(static_cast<size_t>(width), ' ');
			continue;
		}
		out += c;
		if (c == '\n')
			out += lead;
	}
	v->Send(SCI_BEGINUNDOACTION);
	v->Send(SCI_REPLACESEL, 0, reinterpret_cast<sptr_t>(out.c_str()));
	v->Send(SCI_ENDUNDOACTION);
	const sptr_t start = v->Send(SCI_GETCURRENTPOS) - static_cast<sptr_t>(out.size());
	if (caret >= 0)
		v->Send(SCI_GOTOPOS, static_cast<uptr_t>(start + caret));
	v->Flush();
}

/* A command is a function with no arguments, so each snippet has one of
 * these. */
constexpr size_t MAX_SNIPPETS = 48;
template <size_t N> void Thunk() { Insert(N); }
template <size_t... I> constexpr std::array<void (*)(), sizeof...(I)> Thunks(std::index_sequence<I...>) {
	return { { &Thunk<I>... } };
}
const std::array<void (*)(), MAX_SNIPPETS> thunks = Thunks(std::make_index_sequence<MAX_SNIPPETS>());

}

/* --- what the frame calls ---------------------------------------------------------- */

void Start() {
	std::string user;
	snippets.clear();
	ParseSnippets(builtIn);
	if (FileRead(Beside("Snippets", false), user, nullptr))
		ParseSnippets(user);
	if (snippets.size() > MAX_SNIPPETS)
		snippets.resize(MAX_SNIPPETS);
	snippetNames.clear();
	snippetNames.reserve(snippets.size());
	static std::vector<std::string> ids;
	ids.clear();
	ids.reserve(snippets.size());
	for (size_t i = 0; i < snippets.size(); i++) {
		snippetNames.push_back("Snippet: " + snippets[i].name + " (" + snippets[i].language + ")");
		ids.push_back("snippet." + std::to_string(i));
		Commands().push_back({ ids[i].c_str(), snippetNames[i].c_str(), thunks[i], 0, 0 });
	}
}

void SaveBox(std::function<void()> after) {
	afterSave = nullptr;
	if (!PrepareSaveBox())
		return;
	afterSave = std::move(after);
	OpenByPointer(saveWin);
	Caret(saveWin, SV_NAME, static_cast<int>(strlen(saveName)));
}

/* The pointer has gone over the arrow of an item whose submenu is one of
 * the boxes (Message_MenuWarning: PRM 3-262). */
void SubBox(const std::string &which, int x, int y) {
	int32_t window = 0;
	if (which == "box.save") {
		afterSave = nullptr;
		if (!PrepareSaveBox())
			return;
		window = saveWin;
	} else if (which == "box.fileinfo") {
		PrepareFileInfo();
		window = fileInfoWin;
	} else if (which == "box.info")
		window = infoWindow;
	if (window == 0)
		return;
	(void)_swix(Wimp_CreateSubMenu, _INR(1, 3), static_cast<long>(window), static_cast<long>(x), static_cast<long>(y));
	if (window == saveWin)
		Caret(saveWin, SV_NAME, static_cast<int>(strlen(saveName)));
}

void AskClose(const std::string &text, std::function<void()> save, std::function<void()> discard) {
	if (closeWin == 0)
		MakeAskBoxes();
	askSave = std::move(save);
	askDiscard = std::move(discard);
	Ask(closeWin, closeText, text);
}

void AskDiscard(const std::string &text, std::function<void()> discard) {
	if (quitWin == 0)
		MakeAskBoxes();
	askSave = nullptr;
	askDiscard = std::move(discard);
	Ask(quitWin, quitText, text);
}

std::string AskText() {
	if (asking == 0)
		return std::string();
	return asking == closeWin ? closeText : quitText;
}

bool Event(int reason, int32_t *b) {
	if (reason == 7 && saveDragging) {
		DragEnd();
		return true;
	}
	switch (reason) {
	case 2:
		if (b[0] == 0 || (b[0] != saveWin && b[0] != closeWin && b[0] != quitWin && b[0] != fileInfoWin))
			return false;
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 6:
		if (b[3] != 0 && b[3] == saveWin) {
			if (b[4] == SV_FILE && (b[2] & 0x50))          /* a drag with Select or Adjust */
				DragStart();
			else if (b[4] == SV_SAVE && (b[2] & 5))
				SaveTyped((b[2] & 1) != 0);
			else if (b[4] == SV_CANCEL && (b[2] & 5)) {
				afterSave = nullptr;
				wimp::MenuClose();
				frame::Focus();
			} else if (b[4] == SV_SELECTION)
				SelectionClicked();
			return true;
		}
		if (b[3] != 0 && (b[3] == closeWin || b[3] == quitWin)) {
			if ((b[2] & 5) && (b[4] == AK_DISCARD || b[4] == AK_CANCEL || (b[4] == AK_SAVE && b[3] == closeWin)))
				Answer(b[4], (b[2] & 1) != 0);
			return true;
		}
		return b[3] != 0 && b[3] == fileInfoWin;
	case 8:
		if (b[0] != 0 && b[0] == saveWin) {
			if (b[6] == 13)
				SaveTyped(false);
			else if (b[6] == 27) {
				afterSave = nullptr;
				wimp::MenuClose();
				frame::Focus();
			} else
				(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
			return true;
		}
		if (b[0] != 0 && (b[0] == closeWin || b[0] == quitWin)) {
			/* Return is the default action, Escape is Cancel (SG p50) */
			if (b[6] == 13 && b[0] == closeWin)
				Answer(AK_SAVE, false);
			else if (b[6] == 27)
				Answer(AK_CANCEL, false);
			else if (b[6] != 13)
				(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
			return true;
		}
		return false;
	default:
		return false;
	}
}

bool Message(int reason, int32_t *b) {
	if (reason == 19)
		return false;
	switch (b[4]) {
	case M_DATAOPEN: {
		const char *path = reinterpret_cast<const char *>(b + 11);
		if (!Claims(b[10]))
			return false;
		/* claimed before it is opened, so that nothing else runs it */
		b[3] = b[2];
		b[4] = M_DATALOADACK;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(b[1]));
		frame::OpenFile(path);
		return true;
	}
	case M_DATASAVEACK: {
		if (saveRef == 0 || b[3] != saveRef)
			return false;
		saveRef = 0;
		const std::string path = reinterpret_cast<const char *>(b + 11);
		/* b[9] is -1 if where it went is not a home for it (another
		 * program's scrap file): the tab then keeps its old name and
		 * stays modified */
		if (!SaveTo(path, b[9] != -1))
			return true;
		b[3] = b[2];
		b[4] = M_DATALOAD;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 18L, b, static_cast<long>(b[1]));
		Saved(false);
		return true;
	}
	case M_STUDIO_CHOICES: {
		const std::string was = settings.folder;
		SettingsLoad();
		settings.folder = was;
		frame::ApplySettings();
		return true;
	}
	default:
		return false;
	}
}

/* --- the open tabs --------------------------------------------------------------- */

void SessionSave() {
	std::string front, text = "| !Studio's open tabs\n";
	for (const auto &p : frame::OpenPaths(&front))
		text += "open: " + std::to_string(p.second) + " " + p.first + "\n";
	text += "front: " + front + "\n";
	if (choicesFile.empty())
		(void)_swix(OS_File, _INR(0, 1) | _IN(4), 8L, "<Choices$Write>.Studio", 0L);
	(void)FileWrite(Beside("Session", true), text, 0xFFF);
}

void SessionRestore() {
	std::string text, front;
	if (!settings.restoreTabs || !FileRead(Beside("Session", false), text, nullptr))
		return;
	size_t at = 0;
	while (at < text.size()) {
		size_t end = text.find('\n', at);
		if (end == std::string::npos)
			end = text.size();
		const std::string l = text.substr(at, end - at);
		at = end + 1;
		if (l.compare(0, 6, "open: ") == 0) {
			char *rest = nullptr;
			const long pos = strtol(l.c_str() + 6, &rest, 10);
			const std::string path = *rest == ' ' ? rest + 1 : rest;
			int type = 0;
			if (path.empty() || !FileInfo(path, &type, nullptr, nullptr) || type != 1)
				continue;                       /* gone since: nothing is said */
			frame::OpenFile(path);
			View *v = frame::Active();
			if (v != nullptr && frame::ActivePath(nullptr) == path && pos > 0) {
				v->Send(SCI_GOTOPOS, static_cast<uptr_t>(std::min<long>(pos, static_cast<long>(v->Send(SCI_GETLENGTH)))));
				v->Send(SCI_VERTICALCENTRECARET);
			}
		} else if (l.compare(0, 7, "front: ") == 0)
			front = l.substr(7);
	}
	if (!front.empty() && FileInfo(front, nullptr, nullptr, nullptr))
		frame::OpenFile(front);
}

}
