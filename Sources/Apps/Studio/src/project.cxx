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

/* project.cxx: the folder that is open, as a project of the RiscOS-64
 * SDK's (Doc.Plans.DevTools 14.10; Doc.SDK.03-Makefiles).
 *
 * A project is a folder whose Makefile includes one of the SDK's four
 * makefiles (CUtil, CApp, CModule, CLibrary).  The Makefile is the whole
 * of what is kept about it: nothing of !Studio's own sits beside it, so
 * the same folder builds with *make, with !Builder and on Linux.
 *
 *   the Project box    Tools > Project...: the project's name and kind,
 *                      its sources (OBJS), libraries (LIBS), compiler
 *                      and linker options (CFLAGS, LDFLAGS), C++ or not
 *                      (LINK_TYPE), the profile (Release or Debug) and
 *                      the command line Build will run.  Save writes the
 *                      Makefile's own lines for those, and no others.  A
 *                      source dragged to the box is added to the sources.
 *   the New project box   Tools > New project...: a name, one of the four
 *                      kinds, and the folder to drag to a directory
 *                      display, as a file is saved.  The folder is the
 *                      SDK's skeleton of that kind (RiscOS64SDK.Skeletons)
 *                      with "Skeleton" renamed throughout; it becomes the
 *                      folder that is open.
 *   the profile        the choice "profile": make is given PROFILE=debug
 *                      or PROFILE=release when the folder is a project.
 *   the SDK's guide    Help > SDK guide: the chapters of RiscOS64SDK.Docs,
 *                      each opened in a tab.
 *
 * The boxes are Wimp windows from our Templates ("Project" and
 * "NewProject", made by mkapp on Configure's grid).
 */

#include "studio.h"
#include "wimp.h"

#include "project.h"

extern "C" {
#include "appspace.h"
#include "studio_parts.h"
#include "git.h"
}

namespace project {

std::string sdkDirForTest;

namespace {

/* Icon numbers: mkapp's PJ and NP pages. */
enum { PJ_NAME = 5, PJ_KIND = 7, PJ_SOURCES = 9, PJ_LIBS = 11, PJ_CFLAGS = 13, PJ_LDFLAGS = 15, PJ_CXX = 16,
       PJ_RELEASE = 17, PJ_DEBUG = 18, PJ_COMMAND = 20, PJ_CANCEL = 21, PJ_SAVE = 22 };
enum { NP_NAME = 2, NP_KIND0 = 3, NP_FOLDER = 7, NP_CANCEL = 9, NP_CREATE = 10 };
constexpr int M_DATASAVE = 1, M_DATASAVEACK = 2, M_DATALOAD = 3, M_DATALOADACK = 4;

int32_t projectWin = 0, newWin = 0;
bool loaded = false, newDragging = false;
int32_t newRef = 0;
std::string boxFolder;                         /* the folder the Project box is of */

/* What the folder is, kept until the folder or its Makefile changes. */
std::string knownFolder;
bool knownIs = false, knownValid = false;

std::string Var(const char *name) {
	char buffer[512];
	long n = 0;
	if (_swix(OS_ReadVarVal, _INR(0, 4) | _OUT(2), name, buffer, static_cast<long>(sizeof buffer - 1), 0L, 3L, &n) != nullptr)
		return std::string();
	return std::string(buffer, static_cast<size_t>(std::max<long>(n, 0)));
}

std::string Trim(const std::string &s) {
	size_t a = 0, e = s.size();
	while (a < e && (s[a] == ' ' || s[a] == '\t'))
		a++;
	while (e > a && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r'))
		e--;
	return s.substr(a, e - a);
}

std::vector<std::string> Lines(const std::string &text) {
	std::vector<std::string> out;
	size_t at = 0;
	while (at <= text.size()) {
		const size_t nl = text.find('\n', at);
		if (nl == std::string::npos) {
			if (at < text.size())
				out.push_back(text.substr(at));
			break;
		}
		out.push_back(text.substr(at, nl - at));
		at = nl + 1;
	}
	return out;
}

/* "NAME = value", "NAME := value", "NAME += value", "NAME ?= value":
 * the name, where the value starts, and the value. */
bool Assignment(const std::string &line, std::string *name, size_t *valueAt) {
	size_t i = 0;
	while (i < line.size() && (line[i] == ' '))
		i++;
	const size_t n0 = i;
	while (i < line.size() && (isalnum(static_cast<unsigned char>(line[i])) || line[i] == '_'))
		i++;
	if (i == n0)
		return false;
	const size_t n1 = i;
	while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
		i++;
	if (i < line.size() && (line[i] == ':' || line[i] == '+' || line[i] == '?'))
		i++;
	if (i >= line.size() || line[i] != '=')
		return false;
	i++;
	while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
		i++;
	*name = line.substr(n0, n1 - n0);
	*valueAt = i;
	return true;
}

/* The SDK makefile an include line names, or "". */
std::string IncludedKind(const std::string &line) {
	const std::string t = Trim(line);
	if (t.compare(0, 7, "include") != 0 && t.compare(0, 8, "-include") != 0)
		return std::string();
	for (const char *kind : { "CUtil", "CApp", "CModule", "CLibrary" }) {
		const std::string tail = std::string("/Makefiles/") + kind;
		if (t.size() >= tail.size() && t.compare(t.size() - tail.size(), tail.size(), tail) == 0)
			return kind;
	}
	return std::string();
}

const char *const editable[] = { "OBJS", "LIBS", "CFLAGS", "LDFLAGS", "LINK_TYPE" };

std::string Lower(std::string s) {
	for (char &c : s)
		c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
	return s;
}
std::string Upper(std::string s) {
	for (char &c : s)
		c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
	return s;
}

void ReplaceAll(std::string &s, const std::string &from, const std::string &to) {
	for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size()))
		s.replace(at, from.size(), to);
}

/* --- the boxes' icons ------------------------------------------------------------ */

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

void Load() {
	if (loaded)
		return;
	loaded = true;
	projectWin = LoadTemplate("Project");
	newWin = LoadTemplate("NewProject");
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
	if (text.compare(0, std::string::npos, at, strnlen(at, static_cast<size_t>(size))) == 0)
		return;
	snprintf(at, static_cast<size_t>(size), "%s", text.c_str());
	const int32_t state[4] = { win, icon, 0, 0 };
	(void)_swix(Wimp_SetIconState, _IN(1), state);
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
	if (win != 0 && On(win, icon) != on)
		(void)_swix(Wimp_SetIconState, _IN(1), state);
}

void Shade(int32_t win, int icon, bool shade) {
	const int32_t state[4] = { win, icon, shade ? 1 << 22 : 0, 1 << 22 };
	if (win != 0)
		(void)_swix(Wimp_SetIconState, _IN(1), state);
}

/* A box that stays until it is answered: over the middle of !Studio's
 * window the first time, where it was left after that; the caret in its
 * first field. */
void OpenBox(int32_t win, int caretIcon) {
	if (win == 0)
		return;
	int32_t b[23] = { win };
	if (_swix(Wimp_GetWindowInfo, _IN(1), reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(b) | 1)) != nullptr)
		return;
	if ((b[8] & (1 << 16)) == 0) {
		wimp::State f {};
		const int w = b[3] - b[1], h = b[4] - b[2];
		if (wimp::GetState(studio_frame_window(), f) && wimp::IsOpen(studio_frame_window())) {
			b[1] = (f.x0 + f.x1 - w) / 2;
			b[4] = std::min((f.y0 + f.y1 + h) / 2, f.y1 - 40);
			b[3] = b[1] + w;
			b[2] = b[4] - h;
		}
	}
	b[7] = -1;
	(void)_swix(Wimp_OpenWindow, _IN(1), b);
	if (!shell::testNoCaret && caretIcon >= 0)
		(void)_swix(Wimp_SetCaretPosition, _INR(0, 5), static_cast<long>(win), static_cast<long>(caretIcon), 0L, 0L, -1L,
			    static_cast<long>(Get(win, caretIcon).size()));
}

/* A template window's title (indirected, with the room mkapp gave it),
 * before the box is opened. */
void SetBoxTitle(int32_t win, const std::string &title) {
	int32_t b[23] = { win };
	if (win == 0 || _swix(Wimp_GetWindowInfo, _IN(1), reinterpret_cast<int32_t *>(reinterpret_cast<uintptr_t>(b) | 1)) != nullptr)
		return;
	if ((static_cast<uint32_t>(b[15]) & 0x100) == 0 || b[21] < 2)
		return;
	snprintf(reinterpret_cast<char *>(static_cast<uintptr_t>(static_cast<uint32_t>(b[19]))), static_cast<size_t>(b[21]), "%s",
		 title.c_str());
}

void CloseBox(int32_t win) {
	wimp::Close(win);
	frame::Focus();
}

/* --- the Project box ------------------------------------------------------------- */

std::string MakefileOf(const std::string &folder) { return folder + ".Makefile"; }

void ShowCommand() {
	/* what is typed in the project's folder to do what Build does */
	Set(projectWin, PJ_COMMAND, std::string("make PROFILE=") + (On(projectWin, PJ_DEBUG) ? "debug" : "release"));
}

void FillProject(const Info &i) {
	Set(projectWin, PJ_NAME, i.Value("COMPONENT"));
	Set(projectWin, PJ_KIND, KindWords(i.kind));
	Set(projectWin, PJ_SOURCES, i.Has("OBJS") ? i.Value("OBJS") : i.Value("COMPONENT"));
	Set(projectWin, PJ_LIBS, i.Value("LIBS"));
	Set(projectWin, PJ_CFLAGS, i.Value("CFLAGS"));
	Set(projectWin, PJ_LDFLAGS, i.Value("LDFLAGS"));
	SetOn(projectWin, PJ_CXX, i.Value("LINK_TYPE") == "C++");
	/* a module is C and a library is not linked: nothing to choose */
	const bool links = i.kind == "CUtil" || i.kind == "CApp";
	Shade(projectWin, PJ_CXX, !links);
	Shade(projectWin, PJ_LIBS, !links);
	Shade(projectWin, PJ_LDFLAGS, !links);
	for (const char *name : editable)
		if (i.complex.count(name) != 0) {
			const int icon = strcmp(name, "OBJS") == 0 ? PJ_SOURCES : strcmp(name, "LIBS") == 0 ? PJ_LIBS
					 : strcmp(name, "CFLAGS") == 0 ? PJ_CFLAGS : strcmp(name, "LDFLAGS") == 0 ? PJ_LDFLAGS : PJ_CXX;
			Shade(projectWin, icon, true);
		}
	SetOn(projectWin, PJ_DEBUG, settings.profile == "debug");
	SetOn(projectWin, PJ_RELEASE, settings.profile != "debug");
	ShowCommand();
}

bool SaveProject() {
	const std::string file = MakefileOf(boxFolder);
	std::string text;
	int type = 0xFFF;
	if (!FileRead(file, text, &type)) {
		wimp::Report("The project's Makefile could not be read");
		return false;
	}
	if (frame::IsModified(file)) {
		wimp::Report("The Makefile has changes in its tab that are not saved: save or revert it first");
		return false;
	}
	Info i = Parse(text);
	i.vars["OBJS"] = Trim(Get(projectWin, PJ_SOURCES));
	i.vars["LIBS"] = Trim(Get(projectWin, PJ_LIBS));
	i.vars["CFLAGS"] = Trim(Get(projectWin, PJ_CFLAGS));
	i.vars["LDFLAGS"] = Trim(Get(projectWin, PJ_LDFLAGS));
	if (i.kind == "CUtil" || i.kind == "CApp")
		i.vars["LINK_TYPE"] = On(projectWin, PJ_CXX) ? "C++" : "";
	const std::string made = Apply(text, i);
	if (made != text) {
		if (!FileWrite(file, made, type < 0 ? 0xFFF : type)) {
			const _kernel_oserror *e = _kernel_last_oserror();
			wimp::Report(e != nullptr ? e->errmess : "The Makefile could not be written");
			return false;
		}
		frame::Reload(file);
	}
	const std::string profile = On(projectWin, PJ_DEBUG) ? "debug" : "release";
	if (profile != settings.profile) {
		settings.profile = profile;
		SettingsSave();
	}
	knownValid = false;
	frame::Status(made != text ? "The project's Makefile is saved" : "The project is as it was");
	frame::StatusChanged();
	return true;
}

/* A source dragged to the box: its name goes into Sources if it is one
 * of the project's (in its c, c++, cpp or s). */
bool DroppedOnProject(const std::string &path) {
	const std::string dir = Parent(path), top = Parent(dir);
	const std::string in = Leaf(dir), leaf = Leaf(path);
	static const char *const sources[] = { "c", "c++", "cpp", "s" };
	bool isSource = false;
	for (const char *s : sources)
		isSource = isSource || strcasecmp(in.c_str(), s) == 0;
	if (!isSource || strcasecmp(top.c_str(), boxFolder.c_str()) != 0) {
		wimp::Report(("Sources are the files in the project's c, c++ and s folders: copy " + leaf + " into one of them first").c_str());
		return true;
	}
	std::string list = Trim(Get(projectWin, PJ_SOURCES));
	size_t at = 0;
	while (at < list.size()) {
		size_t e = list.find(' ', at);
		if (e == std::string::npos)
			e = list.size();
		if (list.compare(at, e - at, leaf) == 0)
			return true;                           /* there already */
		at = e + 1;
	}
	Set(projectWin, PJ_SOURCES, list.empty() ? leaf : list + " " + leaf);
	return true;
}

/* --- the New project box --------------------------------------------------------- */

const char *const skeletonOf[4] = { "Program", "Application", "Module", "Library" };

int NewKind() {
	for (int k = 0; k < 4; k++)
		if (On(newWin, NP_KIND0 + k))
			return k;
	return 0;
}

bool MakeDir(const std::string &path) {
	return _swix(OS_File, _INR(0, 1) | _IN(4), 8L, path.c_str(), 0L) == nullptr;
}

bool IsText(const std::string &data) { return data.find('\0') == std::string::npos; }

bool CopyTree(const std::string &from, const std::string &to, const std::string &name) {
	if (!MakeDir(to))
		return false;
	for (const DirEntry &e : DirRead(from)) {
		const std::string src = from + "." + e.name, dst = to + "." + Renamed(e.name, name);
		if (e.dir) {
			if (!CopyTree(src, dst, name))
				return false;
			continue;
		}
		std::string data;
		int type = 0xFFF;
		if (!FileRead(src, data, &type))
			return false;
		if (type == 0xFF9)
			data = RenamedSprites(data, name);
		else if (type != 0xFEC && IsText(data))
			data = Renamed(data, name);
		if (!FileWrite(dst, data, type < 0 ? 0xFFF : type))
			return false;
	}
	return true;
}

/* Make the project at a full name; the folder then opens. */
bool Create(const std::string &dest) {
	const std::string name = Leaf(dest);
	std::string why;
	const int kind = NewKind();
	if (!ValidName(name, kind == 1, &why)) {
		wimp::Report(why.c_str());
		return false;
	}
	int type = 0;
	if (FileInfo(dest, &type, nullptr, nullptr) && type != 0) {
		wimp::Report(("There is already something called " + name + " there").c_str());
		return false;
	}
	const std::string from = SdkDir() + ".Skeletons." + skeletonOf[kind];
	if (!FileInfo(from, &type, nullptr, nullptr) || type != 2) {
		wimp::Report("The RiscOS-64 SDK's skeletons were not found: open the SDK's folder (RiscOS64SDK) so that it is known, and try again");
		return false;
	}
	if (!CopyTree(from, dest, name)) {
		const _kernel_oserror *e = _kernel_last_oserror();
		wimp::Report(e != nullptr ? e->errmess : "The project could not be made there");
		return false;
	}
	wimp::Close(newWin);
	frame::OpenFolder(dest);
	frame::Show();
	const std::string source = dest + ".c." + Lower(name);
	if (FileInfo(source, &type, nullptr, nullptr) && type == 1)
		frame::OpenFile(source);
	frame::Status("Project " + name + " is made: Tools > Build builds it");
	return true;
}

void CreateTyped() {
	const std::string name = Trim(Get(newWin, NP_NAME));
	if (name.find('.') == std::string::npos && name.find(':') == std::string::npos) {
		std::string why;
		if (!ValidName(name, NewKind() == 1, &why))
			wimp::Report(why.c_str());
		else
			wimp::Report("To make the project, drag the folder to a directory display");
		return;
	}
	(void)Create(name);
}

void NewDragStart() {
	int32_t ic[10] = { newWin, NP_FOLDER };
	wimp::State s {};
	if (!wimp::GetState(newWin, s) || _swix(Wimp_GetIconState, _IN(1), ic) != nullptr)
		return;
	const int ox = s.x0 - s.sx, oy = s.y1 - s.sy;
	int32_t drag[10] = { newWin, 5, ox + ic[2], oy + ic[3], ox + ic[4], oy + ic[5], -0x7FFFFFF, -0x7FFFFFF, 0x7FFFFFF, 0x7FFFFFF };
	newDragging = _swix(Wimp_DragBox, _IN(1), drag) == nullptr;
}

/* The drag has ended: ask whoever is under the pointer where that is,
 * as a save does (the Filer answers with the directory's name). */
void NewDragEnd() {
	int32_t ptr[5] = {};
	static int32_t m[64];
	newDragging = false;
	if (_swix(Wimp_GetPointerInfo, _IN(1), ptr) != nullptr || ptr[3] == newWin)
		return;
	const std::string name = Leaf(Trim(Get(newWin, NP_NAME)));
	std::string why;
	if (!ValidName(name, NewKind() == 1, &why)) {
		wimp::Report(why.c_str());
		return;
	}
	memset(m, 0, sizeof m);
	m[0] = 256;
	m[4] = M_DATASAVE;
	m[5] = ptr[3];
	m[6] = ptr[4];
	m[7] = ptr[0];
	m[8] = ptr[1];
	m[9] = 0;
	m[10] = 0x1000;                                 /* a directory */
	snprintf(reinterpret_cast<char *>(m + 11), 200, "%s", name.c_str());
	if (_swix(Wimp_SendMessage, _INR(0, 3), 18L, m, static_cast<long>(ptr[3]), static_cast<long>(ptr[4])) == nullptr)
		newRef = m[2];
}

void Watch(int what, const char *) {
	if (what == STUDIO_FOLDER || what == STUDIO_SAVED)
		knownValid = false;
}

bool Verb(const std::vector<std::string> &w, std::string &report);

}

/* --- what the Makefile says ------------------------------------------------------ */

std::string Info::Value(const char *name) const {
	const auto at = vars.find(name);
	return at == vars.end() ? std::string() : at->second;
}

bool Info::Has(const char *name) const { return vars.count(name) != 0; }

const char *KindWords(const std::string &kind) {
	if (kind == "CUtil") return "A command-line program";
	if (kind == "CApp") return "A desktop application";
	if (kind == "CModule") return "A relocatable module";
	if (kind == "CLibrary") return "A library";
	return "";
}

Info Parse(const std::string &text) {
	Info i;
	i.found = true;
	for (const std::string &line : Lines(text)) {
		const std::string kind = IncludedKind(line);
		if (!kind.empty()) {
			i.kind = kind;
			break;                                 /* what follows is the project's own rules */
		}
		std::string name;
		size_t at = 0;
		if (line.empty() || line[0] == '#' || line[0] == '\t' || !Assignment(line, &name, &at))
			continue;
		if (i.vars.count(name) != 0) {
			i.complex.insert(name);                /* set twice: not ours to rewrite */
			continue;
		}
		std::string value = Trim(line.substr(at));
		if (!value.empty() && value.back() == '\\')
			i.complex.insert(name);                /* goes on over lines */
		i.vars[name] = value;
	}
	return i;
}

std::string Apply(const std::string &text, const Info &i) {
	std::vector<std::string> lines = Lines(text);
	std::set<std::string> done;
	size_t includeAt = lines.size();
	bool seen[5] = {};
	for (size_t n = 0; n < lines.size(); n++) {
		if (!IncludedKind(lines[n]).empty()) {
			includeAt = n;
			break;
		}
		std::string name;
		size_t at = 0;
		if (lines[n].empty() || lines[n][0] == '#' || lines[n][0] == '\t' || !Assignment(lines[n], &name, &at))
			continue;
		for (size_t k = 0; k < 5; k++)
			if (name == editable[k] && !seen[k] && i.complex.count(name) == 0 && i.vars.count(name) != 0) {
				seen[k] = true;
				std::string head = lines[n].substr(0, at);
				const std::string value = i.Value(editable[k]);
				if (value.empty())
					while (!head.empty() && head.back() == ' ')
						head.pop_back();
				else if (head.back() == '=')
					head += ' ';
				lines[n] = head + value;
			}
	}
	/* what the Makefile did not have, before its include */
	std::vector<std::string> added;
	for (size_t k = 0; k < 5; k++)
		if (!seen[k] && i.complex.count(editable[k]) == 0 && !i.Value(editable[k]).empty() &&
		    !(strcmp(editable[k], "OBJS") == 0 && i.Value("OBJS") == i.Value("COMPONENT")))
			added.push_back(std::string(editable[k]) + std::string(10 - std::min<size_t>(9, strlen(editable[k])), ' ') + "= " +
					i.Value(editable[k]));
	if (!added.empty()) {
		size_t at = includeAt;
		/* above the blank line that sets the include apart, if there is one */
		if (at > 0 && at <= lines.size() && Trim(lines[at - 1]).empty())
			at--;
		lines.insert(lines.begin() + static_cast<long>(at), added.begin(), added.end());
	}
	std::string out;
	for (const std::string &l : lines)
		out += l + "\n";
	if (!text.empty() && text.back() != '\n' && !out.empty())
		out.pop_back();
	return out;
}

bool ValidName(const std::string &name, bool application, std::string *why) {
	const size_t most = application ? 9 : 32;
	if (name.empty()) {
		*why = "Give the project a name";
		return false;
	}
	if (!isalpha(static_cast<unsigned char>(name[0]))) {
		*why = "A project's name starts with a letter";
		return false;
	}
	for (char c : name)
		if (!isalnum(static_cast<unsigned char>(c))) {
			*why = "A project's name is letters and digits only: it names the program, its sources and what is in them";
			return false;
		}
	if (name.size() > most) {
		*why = application ? "An application's name is at most 9 characters: its sprite is named after it"
				   : "A project's name is at most 32 characters";
		return false;
	}
	return true;
}

std::string Renamed(const std::string &text, const std::string &name) {
	std::string out = text;
	ReplaceAll(out, "Skeleton", name);
	ReplaceAll(out, "skeleton", Lower(name));
	ReplaceAll(out, "SKELETON", Upper(name));
	return out;
}

std::string RenamedSprites(const std::string &data, const std::string &name) {
	std::string out = data;
	if (out.size() < 12)
		return out;
	uint32_t head[3];
	memcpy(head, out.data(), sizeof head);
	size_t at = head[1] >= 4 ? head[1] - 4 : 12;
	const std::string low = Lower(name);
	for (uint32_t n = 0; n < head[0] && at + 16 <= out.size(); n++) {
		uint32_t next = 0;
		memcpy(&next, out.data() + at, 4);
		char was[13] = {};
		memcpy(was, out.data() + at + 4, 12);
		std::string now = was;
		ReplaceAll(now, "skeleton", low);
		if (now != was && now.size() <= 12) {
			char bytes[12] = {};
			memcpy(bytes, now.data(), now.size());
			memcpy(out.data() + at + 4, bytes, 12);
		}
		if (next < 16)
			break;
		at += next;
	}
	return out;
}

std::string SdkDir() {
	if (!sdkDirForTest.empty())
		return sdkDirForTest;
	return Var("RiscOS64SDK$Dir");
}

void Forget() {
	knownValid = false;
}

bool IsProject() {
	const std::string folder = frame::Folder();
	if (folder.empty())
		return false;
	if (!knownValid || knownFolder != folder) {
		std::string text;
		knownFolder = folder;
		knownValid = true;
		knownIs = FileRead(MakefileOf(folder), text, nullptr) && !Parse(text).kind.empty();
	}
	return knownIs;
}

std::string PosixName(const std::string &riscos) {
	char posix[1024];
	if (!riscos.empty() && git_name_to_posix(riscos.c_str(), posix, sizeof posix))
		return posix;
	return riscos;
}

std::string Command(const std::string &folder, const char *target) {
	/* make is GNU's and takes the folder's POSIX name
	 * (/ADFS/HardDisc/Work/Clock), in quotes for the spaces a hard
	 * space in a RISC OS name may have become */
	const std::string posix = PosixName(folder);
	std::string c = "make -C " + (posix.find(' ') != std::string::npos ? "'" + posix + "'" : posix);
	if (IsProject())
		c += std::string(" PROFILE=") + (settings.profile == "debug" ? "debug" : "release");
	if (target != nullptr && *target != 0)
		c += std::string(" ") + target;
	return c;
}

void SetProfile(const std::string &profile) {
	settings.profile = profile == "debug" ? "debug" : "release";
	SettingsSave();
	if (wimp::IsOpen(projectWin)) {
		SetOn(projectWin, PJ_DEBUG, settings.profile == "debug");
		SetOn(projectWin, PJ_RELEASE, settings.profile != "debug");
		ShowCommand();
	}
	frame::Status(settings.profile == "debug" ? "Debug: the next build is for debugging (-Og -g)"
						  : "Release: the next build is optimised (-Otime)");
	frame::StatusChanged();
}

std::vector<std::string> GuideChapters() {
	std::vector<std::string> out;
	const std::string sdk = SdkDir();
	if (sdk.empty())
		return out;
	for (const DirEntry &e : DirRead(sdk + ".Docs"))
		if (!e.dir)
			out.push_back(e.name);
	std::sort(out.begin(), out.end());
	/* ReadMe is the contents page: first */
	const auto readme = std::find(out.begin(), out.end(), "ReadMe");
	if (readme != out.end())
		std::rotate(out.begin(), readme, readme + 1);
	return out;
}

/* --- the boxes ------------------------------------------------------------------- */

void Options() {
	const std::string folder = frame::Folder();
	std::string text;
	if (folder.empty()) {
		frame::Status("Open a folder first: a project is a folder with a Makefile");
		return;
	}
	if (!FileRead(MakefileOf(folder), text, nullptr)) {
		frame::Status("The folder has no Makefile: Tools > New project... makes a project");
		return;
	}
	const Info i = Parse(text);
	if (i.kind.empty()) {
		frame::OpenFile(MakefileOf(folder));
		frame::Status("This Makefile is not one of the SDK's four kinds: it is edited as text");
		return;
	}
	Load();
	if (projectWin == 0) {
		frame::OpenFile(MakefileOf(folder));
		return;
	}
	boxFolder = folder;
	SetBoxTitle(projectWin, "Project: " + Leaf(folder));
	FillProject(i);
	OpenBox(projectWin, PJ_SOURCES);
}

void New() {
	Load();
	if (newWin == 0)
		return;
	if (SdkDir().empty()) {
		wimp::Report("The RiscOS-64 SDK is not known yet: open its folder (RiscOS64SDK) in a directory display, and try again");
		return;
	}
	if (!wimp::IsOpen(newWin)) {
		Set(newWin, NP_NAME, "MyProject");
		for (int k = 0; k < 4; k++)
			SetOn(newWin, NP_KIND0 + k, k == 0);
	}
	OpenBox(newWin, NP_NAME);
}

bool Event(int reason, int32_t *b) {
	if (reason == 7 && newDragging) {
		NewDragEnd();
		return true;
	}
	const int32_t win = reason == 6 ? b[3] : b[0];
	if (win == 0 || (win != projectWin && win != newWin))
		return false;
	switch (reason) {
	case 2:
		(void)_swix(Wimp_OpenWindow, _IN(1), b);
		return true;
	case 3:
		CloseBox(win);
		return true;
	case 8:
		if (b[6] == 13) {
			if (win == projectWin) {
				if (SaveProject())
					CloseBox(projectWin);
			} else
				CreateTyped();
		} else if (b[6] == 27)
			CloseBox(win);
		else
			(void)_swix(Wimp_ProcessKey, _IN(0), static_cast<long>(b[6]));
		return true;
	case 6: {
		const int icon = b[4];
		const bool adjust = (b[2] & 1) != 0;
		if (win == projectWin) {
			if (b[2] & 2)
				return true;
			if (icon == PJ_CANCEL)
				CloseBox(projectWin);
			else if (icon == PJ_SAVE) {
				if (SaveProject() && !adjust)      /* Adjust leaves the box open (SG p23) */
					CloseBox(projectWin);
			} else if (icon == PJ_RELEASE || icon == PJ_DEBUG) {
				/* a radio button is never left with none on (Adjust would) */
				if (!On(projectWin, PJ_RELEASE) && !On(projectWin, PJ_DEBUG))
					SetOn(projectWin, icon, true);
				ShowCommand();
			}
			return true;
		}
		if (icon == NP_FOLDER && (b[2] & 0x50))
			NewDragStart();
		else if (b[2] & 2)
			return true;
		else if (icon == NP_CANCEL)
			CloseBox(newWin);
		else if (icon == NP_CREATE)
			CreateTyped();
		else if (icon >= NP_KIND0 && icon < NP_KIND0 + 4 && NewKind() == 0 && !On(newWin, NP_KIND0))
			SetOn(newWin, icon, true);
		return true;
	}
	default:
		return false;
	}
}

bool Message(int reason, int32_t *b) {
	if (reason == 19)
		return false;
	if (b[4] == M_DATASAVEACK && newRef != 0 && b[3] == newRef) {
		newRef = 0;
		const std::string path = reinterpret_cast<const char *>(b + 11);
		if (b[9] == -1) {
			wimp::Report("A project is made in a directory: drag the folder to a directory display");
			return true;
		}
		if (Create(path)) {
			b[3] = b[2];
			b[4] = M_DATALOAD;
			(void)_swix(Wimp_SendMessage, _INR(0, 2), 18L, b, static_cast<long>(b[1]));
		}
		return true;
	}
	if (b[4] == M_DATALOAD && projectWin != 0 && b[5] == projectWin) {
		(void)DroppedOnProject(reinterpret_cast<const char *>(b + 11));
		b[3] = b[2];
		b[4] = M_DATALOADACK;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(b[1]));
		return true;
	}
	if (b[4] == M_DATALOAD && newWin != 0 && b[5] == newWin) {
		/* nothing is loaded into this box: taken, so that no tab opens */
		b[3] = b[2];
		b[4] = M_DATALOADACK;
		(void)_swix(Wimp_SendMessage, _INR(0, 2), 17L, b, static_cast<long>(b[1]));
		return true;
	}
	return false;
}

namespace {

/* The script's: "project box <icon> click [adjust]|text <words>|on <0|1>|read",
 * the same for "project new", "project state", "project create <full name>". */
bool Verb(const std::vector<std::string> &w, std::string &report) {
	if (w.empty() || w[0] != "project")
		return false;
	auto arg = [&](size_t i) { return i < w.size() ? w[i] : std::string(); };
	auto num = [&](size_t i) { return atoi(arg(i).c_str()); };
	if (arg(1) == "state") {
		report = std::string("project: box ") + (wimp::IsOpen(projectWin) ? "open" : "closed") + ", new " +
			 (wimp::IsOpen(newWin) ? "open" : "closed") + ", is project " + (IsProject() ? "yes" : "no") + ", profile " +
			 settings.profile + ", sdk '" + SdkDir() + "', set up '" + Var("RiscOS64SDK$Dir") + "'";
		if (wimp::IsOpen(projectWin))
			report += ", name '" + Get(projectWin, PJ_NAME) + "' kind '" + Get(projectWin, PJ_KIND) + "' sources '" +
				  Get(projectWin, PJ_SOURCES) + "' command '" + Get(projectWin, PJ_COMMAND) + "'";
		return true;
	}
	if (arg(1) == "create") {
		Load();
		report = std::string("project create: ") + (Create(arg(2)) ? "made" : "not made");
		return true;
	}
	if (arg(1) != "box" && arg(1) != "new") {
		report = "project: not understood: " + arg(1);
		return true;
	}
	const int32_t win = arg(1) == "box" ? projectWin : newWin;
	if (!wimp::IsOpen(win)) {
		report = "project " + arg(1) + ": it is not open";
		return true;
	}
	const int icon = num(2);
	if (arg(3) == "click") {
		int32_t st[10] = { win, icon };
		wimp::State s {};
		(void)_swix(Wimp_GetIconState, _IN(1), st);
		if (wimp::GetState(win, s)) {
			int32_t click[8] = { s.x0 - s.sx + (st[2] + st[4]) / 2, s.y1 - s.sy + (st[3] + st[5]) / 2,
					     arg(4) == "adjust" ? 1 : 4, win, icon, 0, 0, 0 };
			/* as the Wimp does before it tells us of a click on a radio
			 * or option button: its state is changed first */
			const int buttonType = (st[6] >> 12) & 15, esg = (st[6] >> 16) & 31;
			if (buttonType == 11) {
				if (esg != 0) {
					for (int k = 0; k < 64; k++) {
						int32_t o[10] = { win, k };
						if (_swix(Wimp_GetIconState, _IN(1), o) != nullptr)
							break;
						if (((o[6] >> 16) & 31) == esg && ((o[6] >> 12) & 15) == 11)
							SetOn(win, k, k == icon);
					}
				} else
					SetOn(win, icon, !On(win, icon));
			}
			(void)_swix(Wimp_SendMessage, _INR(0, 2), 6L, click, static_cast<long>(win));
		}
	} else if (arg(3) == "text") {
		std::string text;
		for (size_t i = 4; i < w.size(); i++)
			text += (i > 4 ? " " : "") + w[i];
		Set(win, icon, text);
	} else if (arg(3) == "on")
		SetOn(win, icon, num(4) != 0);
	else if (arg(3) == "read")
		report = "project " + arg(1) + " icon " + arg(2) + ": '" + Get(win, icon) + "'" + (On(win, icon) ? " (on)" : "");
	else
		report = "project: not understood: " + arg(3);
	return true;
}

}

/* The SDK's commands are on Run$Path once its !SDKSetup has been seen
 * (the Filer does that when its folder is opened).  If it has not, and
 * we are in the SDK's Apps folder (RiscOS64SDK.Apps.!Studio), its set-up
 * is run now; an older !Studio kept in Developer beside the SDK is also
 * looked after. */
bool SdkReady() {
	if (!Var("RiscOS64SDK$Dir").empty()) {
		if (settings.sdkDir != Var("RiscOS64SDK$Dir")) {
			settings.sdkDir = Var("RiscOS64SDK$Dir");
			SettingsSave();
		}
		return true;
	}
	/* not set since the computer started: run the SDK's !SDKSetup, found beside !Studio (it is
	 * in the SDK's Apps), where the SDK was last seen, or where it is installed by default */
	const std::string candidates[4] = {studioDir + ".^.^.!SDKSetup.!Boot",
	                                   studioDir + ".^.RiscOS64SDK.!SDKSetup.!Boot",
	                                   settings.sdkDir + ".!SDKSetup.!Boot",
	                                   "ADFS::HardDisc.$.Developer.RiscOS64SDK.!SDKSetup.!Boot"};
	for (const std::string &beside : candidates) {
		int type = 0;
		if (beside.compare(0, 1, ".") != 0 && FileInfo(beside, &type, nullptr, nullptr) && type == 1) {
			(void)_swix(Wimp_StartTask, _IN(0), ("Run " + beside).c_str());
			/* the task has ended or polled when this returns; give it a moment all the same */
			for (int i = 0; i < 50 && Var("RiscOS64SDK$Dir").empty(); i++) {
				long t = 0, now = 0;
				(void)_swix(OS_ReadMonotonicTime, _OUT(0), &t);
				do
					(void)_swix(OS_ReadMonotonicTime, _OUT(0), &now);
				while (now - t < 10);
			}
			if (!Var("RiscOS64SDK$Dir").empty())
				break;
		}
	}
	return !Var("RiscOS64SDK$Dir").empty();
}

void Start() {
	studio_watch(Watch);
	script::Register(Verb);
	(void)SdkReady();
}

}
