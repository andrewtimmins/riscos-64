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
 *   - the save box: a file icon to drag to a directory display
 *     (Message_DataSave, DataSaveAck, DataLoad: PRM 3-250), or a whole
 *     name typed and Return;
 *   - the open tabs and where the caret was in each, kept beside the
 *     choices and opened again at the next start;
 *   - snippets: the built-in ones (a SWI call, the Wimp poll loop, a
 *     module header) and the user's, Choices:Studio.Snippets;
 *   - Message_StudioChoicesChanged (&831C1, Doc.Plans.Allocations): the
 *     Choices window has saved, so the choices are read again.
 */

#include "studio.h"
#include "wimp.h"

namespace shell {

int32_t saveWin = 0;
char saveName[256];

namespace {

constexpr int M_DATASAVE = 1, M_DATASAVEACK = 2, M_DATALOAD = 3, M_DATALOADACK = 4, M_DATAOPEN = 5;
constexpr int SAVE_W = 560, SAVE_H = 264;
char saveSprite[16];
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

/* --- the save box ---------------------------------------------------------------- */

void Icon(int x0, int y0, int x1, int y1, uint32_t flags, const void *a, uint32_t b, uint32_t c, const char *text) {
	struct { int32_t window, x0, y0, x1, y1; uint32_t flags; uint32_t data[3]; } ic = {};
	ic.window = saveWin;
	ic.x0 = x0; ic.y0 = y0; ic.x1 = x1; ic.y1 = y1;
	ic.flags = flags;
	if (text != nullptr)
		snprintf(reinterpret_cast<char *>(ic.data), 12, "%s", text);
	else {
		ic.data[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(a));
		ic.data[1] = b;
		ic.data[2] = c;
	}
	(void)_swix(Wimp_CreateIcon, _INR(0, 1), 0L, &ic);
}

void MakeSaveBox() {
	static char valid[] = "Pptr_write";
	saveWin = wimp::Create(wimp::WF_NEW | wimp::WF_MOVEABLE | wimp::WF_TITLE, 0, SAVE_W, SAVE_H, 1);
	if (saveWin == 0)
		return;
	wimp::SetTitle(saveWin, "Save as");
	/* 0: the file, to drag (button type 6: click and drag); 1: its name;
	 * 2: Save */
	Icon(SAVE_W / 2 - 34, -100, SAVE_W / 2 + 34, -24, 0x2u | 0x8u | 0x10u | 0x100u | (6u << 12) | (7u << 24), saveSprite, 1u,
	     sizeof saveSprite, nullptr);
	Icon(16, -172, SAVE_W - 16, -116, 0x1u | 0x4u | 0x10u | 0x20u | 0x100u | (15u << 12) | (7u << 24), saveName,
	     static_cast<uint32_t>(reinterpret_cast<uintptr_t>(valid)), sizeof saveName, nullptr);
	Icon(SAVE_W - 196, -248, SAVE_W - 16, -188, 0x1u | 0x4u | 0x8u | 0x10u | 0x20u | (3u << 12) | (7u << 24) | (1u << 28),
	     nullptr, 0, 0, "Save");
}

bool WholeName(const char *name) {
	return strchr(name, '.') != nullptr || strchr(name, ':') != nullptr;
}

void SaveTyped() {
	if (!WholeName(saveName)) {
		wimp::Report("To save, drag the icon to a directory display");
		return;
	}
	int type = 0;
	if (FileInfo(saveName, &type, nullptr, nullptr) && type == 2) {
		wimp::Report("That is a directory");
		return;
	}
	if (frame::SaveAs(saveName))
		(void)_swix(Wimp_CreateMenu, _IN(1), -1L);
}

void DragStart() {
	wimp::State s {};
	if (!wimp::GetState(saveWin, s))
		return;
	const int ox = s.x0 - s.sx, oy = s.y1 - s.sy;
	int32_t drag[10] = { saveWin, 5, ox + SAVE_W / 2 - 34, oy - 100, ox + SAVE_W / 2 + 34, oy - 24, 0, 0, 0x7FFFFFF, 0x7FFFFFF };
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

void SaveBox() {
	int type = 0xFFF;
	int32_t ptr[5] = {};
	const std::string path = frame::ActivePath(&type);
	if (type < 0)
		return;
	if (saveWin == 0)
		MakeSaveBox();
	if (saveWin == 0)
		return;
	saveType = type;
	snprintf(saveSprite, sizeof saveSprite, "file_%03x", static_cast<unsigned>(type) & 0xFFF);
	if (!wimp::SpriteExists(saveSprite))
		strcpy(saveSprite, "file_xxx");
	snprintf(saveName, sizeof saveName, "%s", path.empty() ? "Untitled" : path.c_str());
	(void)_swix(Wimp_GetPointerInfo, _IN(1), ptr);
	/* as a menu, so that a click elsewhere closes it (PRM 3-164) */
	(void)_swix(Wimp_CreateMenu, _INR(1, 3), static_cast<long>(saveWin), static_cast<long>(ptr[0] - 64), static_cast<long>(ptr[1] + 64));
	int32_t caret[6] = { saveWin, 1, 0, 0, -1, static_cast<int32_t>(strlen(saveName)) };
	(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(caret[0]), 1L, 0L, 0L, -1L, static_cast<long>(caret[5]));
}

bool Event(int reason, int32_t *b) {
	if (reason == 7 && saveDragging) {
		DragEnd();
		return true;
	}
	if (saveWin == 0)
		return false;
	switch (reason) {
	case 2:
		if (b[0] != saveWin)
			return false;
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 6:
		if (b[3] != saveWin)
			return false;
		if (b[4] == 0 && (b[2] & 0x50))                /* a drag with Select or Adjust */
			DragStart();
		else if (b[4] == 2 && (b[2] & 5))
			SaveTyped();
		return true;
	case 8:
		if (b[0] != saveWin)
			return false;
		if (b[6] == 13)
			SaveTyped();
		else if (b[6] == 27)
			(void)_swix(Wimp_CreateMenu, _IN(1), -1L);
		else
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
		return true;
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
		const std::string was = frame::ActivePath(nullptr);
		if (!frame::SaveAs(path))
			return true;
		/* b[9] is -1 if where it went is not a home for it (another
		 * program's scrap file): the tab then keeps its old name */
		if (b[9] == -1 && !was.empty())
			(void)frame::SaveAs(was);
		b[3] = b[2];
		b[4] = M_DATALOAD;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 18L, b, static_cast<long>(b[1]));
		(void)_swix(Wimp_CreateMenu, _IN(1), -1L);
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
