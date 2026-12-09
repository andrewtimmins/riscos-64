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

/* files.cxx: files and directories through OS_File and OS_GBPB (file
 * types are kept: a file saved has the type it was loaded with), and
 * Choices:Studio.Choices. */

#include "studio.h"
#include "wimp.h"

Settings settings;

std::string Leaf(const std::string &path) {
	const size_t dot = path.find_last_of(".:");
	return dot == std::string::npos ? path : path.substr(dot + 1);
}

std::string Parent(const std::string &path) {
	const size_t dot = path.rfind('.');
	return dot == std::string::npos ? std::string() : path.substr(0, dot);
}

bool FileInfo(const std::string &path, int *objType, long *size, int *filetype) {
	long type = 0, load = 0, exec = 0, length = 0, attr = 0;
	if (_swix(OS_File, _INR(0, 1) | _OUT(0) | _OUTR(2, 5), 5L, path.c_str(), &type, &load, &exec, &length, &attr) != nullptr)
		return false;
	if (objType)
		*objType = static_cast<int>(type);
	if (size)
		*size = length;
	if (filetype) {
		const uint32_t l = static_cast<uint32_t>(load);
		*filetype = (l & 0xFFF00000u) == 0xFFF00000u ? static_cast<int>((l >> 8) & 0xFFF) : -1;
	}
	return type != 0;
}

bool FileRead(const std::string &path, std::string &data, int *filetype) {
	int type = 0;
	long size = 0;
	if (!FileInfo(path, &type, &size, filetype) || (type != 1 && type != 3) || size < 0)
		return false;
	data.resize(static_cast<size_t>(size));
	if (size == 0)
		return true;
	return _swix(OS_File, _INR(0, 3), 255L, path.c_str(), data.data(), 0L) == nullptr;
}

bool FileWrite(const std::string &path, const std::string &data, int filetype) {
	const char *start = data.data();
	return _swix(OS_File, _INR(0, 2) | _INR(4, 5), 10L, path.c_str(), static_cast<long>(filetype < 0 ? 0xFFF : filetype),
		     start, start + data.size()) == nullptr;
}

std::vector<DirEntry> DirRead(const std::string &path) {
	std::vector<DirEntry> out;
	long offset = 0;
	/* OS_GBPB 10: load, exec, length, attributes, object type, then the
	 * name, each entry word aligned. */
	static uint32_t buffer[1024];
	while (offset != -1) {
		long read = 0, next = -1;
		if (_swix(OS_GBPB, _INR(0, 6) | _OUTR(3, 4), 10L, path.c_str(), buffer, 64L, offset,
			  static_cast<long>(sizeof buffer), 0L, &read, &next) != nullptr)
			break;
		const char *p = reinterpret_cast<const char *>(buffer);
		for (long i = 0; i < read; i++) {
			uint32_t w[5];
			memcpy(w, p, sizeof w);
			DirEntry e;
			e.name = p + 20;
			e.dir = w[4] == 2;
			e.size = static_cast<long>(w[2]);
			e.type = (w[0] & 0xFFF00000u) == 0xFFF00000u ? static_cast<int>((w[0] >> 8) & 0xFFF) : -1;
			if (w[4] == 3)
				e.dir = false;                     /* an image file is a file here */
			out.push_back(e);
			p += (20 + e.name.size() + 1 + 3) & ~static_cast<size_t>(3);
		}
		offset = static_cast<int32_t>(next);
		if (read == 0 && offset != -1 && next == 0)
			break;
	}
	std::sort(out.begin(), out.end(), [](const DirEntry &a, const DirEntry &b) {
		if (a.dir != b.dir)
			return a.dir;
		return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
	});
	return out;
}

std::string TypeSprite(const DirEntry &e, bool open, bool *half) {
	char name[16];
	*half = false;
	if (e.dir) {
		if (!e.name.empty() && e.name[0] == '!') {
			if (wimp::SpriteExists("small_app"))
				return "small_app";
			*half = true;
			return "application";
		}
		snprintf(name, sizeof name, "%s", open ? "small_diro" : "small_dir");
		if (wimp::SpriteExists(name))
			return name;
		*half = true;
		return "directory";
	}
	if (e.type < 0) {
		if (wimp::SpriteExists("small_xxx"))
			return "small_xxx";
		*half = true;
		return "file_xxx";
	}
	snprintf(name, sizeof name, "small_%03x", static_cast<unsigned>(e.type));
	if (wimp::SpriteExists(name))
		return name;
	snprintf(name, sizeof name, "file_%03x", static_cast<unsigned>(e.type));
	*half = true;
	if (wimp::SpriteExists(name))
		return name;
	if (wimp::SpriteExists("small_xxx")) {
		*half = false;
		return "small_xxx";
	}
	return "file_xxx";
}

/* --- Choices --------------------------------------------------------------------- */

namespace {

struct Item {
	const char *key;
	enum { STR, INT, BOOL } kind;
	void *at;
};

std::vector<Item> Items(Settings &s) {
	return {
		{ "theme", Item::STR, &s.theme }, { "font", Item::STR, &s.font },
		{ "fontsize", Item::INT, &s.fontSize }, { "keymap", Item::STR, &s.keymap },
		{ "linenumbers", Item::BOOL, &s.lineNumbers }, { "minimap", Item::BOOL, &s.minimap },
		{ "sidebar", Item::BOOL, &s.sidebar }, { "toolbar", Item::BOOL, &s.toolbar }, { "wrap", Item::BOOL, &s.wrap },
		{ "usetabs", Item::BOOL, &s.useTabs }, { "autocomplete", Item::BOOL, &s.autoComplete },
		{ "trimonsave", Item::BOOL, &s.trimOnSave }, { "finalnewline", Item::BOOL, &s.finalNewline },
		{ "whitespace", Item::BOOL, &s.whitespace }, { "autoclose", Item::BOOL, &s.autoClose },
		{ "highlightline", Item::BOOL, &s.highlightLine }, { "folding", Item::BOOL, &s.folding },
		{ "tabwidth", Item::INT, &s.tabWidth }, { "ruler", Item::INT, &s.ruler },
		{ "sidebarwidth", Item::INT, &s.sidebarWidth }, { "folder", Item::STR, &s.folder }, { "recent", Item::STR, &s.recent },
		{ "opentypes", Item::STR, &s.openTypes }, { "restoretabs", Item::BOOL, &s.restoreTabs },
		{ "buildcommand", Item::STR, &s.buildCommand }, { "runtarget", Item::STR, &s.runTarget }, { "sdkdir", Item::STR, &s.sdkDir },
		{ "profile", Item::STR, &s.profile }, { "stickyscroll", Item::BOOL, &s.stickyScroll },
		{ "bracketcolours", Item::BOOL, &s.bracketColours },
	};
}

}

void SettingsParse(Settings &s, const std::string &text) {
	const std::vector<Item> items = Items(s);
	size_t at = 0;
	while (at < text.size()) {
		size_t end = text.find('\n', at);
		if (end == std::string::npos)
			end = text.size();
		std::string l = text.substr(at, end - at);
		at = end + 1;
		while (!l.empty() && (l.back() == '\r' || l.back() == ' '))
			l.pop_back();
		const size_t colon = l.find(':');
		if (l.empty() || l[0] == '#' || l[0] == '|' || colon == std::string::npos)
			continue;
		const std::string key = l.substr(0, colon);
		size_t v = colon + 1;
		while (v < l.size() && l[v] == ' ')
			v++;
		const std::string value = l.substr(v);
		for (const Item &i : items) {
			if (key != i.key)
				continue;
			if (i.kind == Item::STR)
				*static_cast<std::string *>(i.at) = value;
			else if (i.kind == Item::INT)
				*static_cast<int *>(i.at) = atoi(value.c_str());
			else
				*static_cast<bool *>(i.at) = value == "yes";
		}
	}
	s.fontSize = std::clamp(s.fontSize, 6, 40);
	s.tabWidth = std::clamp(s.tabWidth, 1, 16);
	s.ruler = std::clamp(s.ruler, 0, 400);
	s.sidebarWidth = std::clamp(s.sidebarWidth, 200, 1200);
}

std::string SettingsText(const Settings &s) {
	Settings copy = s;
	std::string out = "| !Studio's choices (Choices:Studio.Choices)\n";
	for (const Item &i : Items(copy)) {
		out += i.key;
		out += ": ";
		if (i.kind == Item::STR)
			out += *static_cast<std::string *>(i.at);
		else if (i.kind == Item::INT)
			out += std::to_string(*static_cast<int *>(i.at));
		else
			out += *static_cast<bool *>(i.at) ? "yes" : "no";
		out += "\n";
	}
	return out;
}

std::string choicesFile;                 /* -choices <file>: instead of Choices: */
static std::string loadedText;
static long loadedStamp[2];

static void Stamp(long stamp[2]) {
	long type = 0;
	stamp[0] = stamp[1] = 0;
	const std::string file = choicesFile.empty() ? "Choices:Studio.Choices" : choicesFile;
	(void)_swix(OS_File, _INR(0, 1) | _OUT(0) | _OUTR(2, 3), 5L, file.c_str(), &type, &stamp[0], &stamp[1]);
}

/* The Choices window (a program of its own: c/choices) has saved since
 * this was read: the file's date stamp says so. */
bool SettingsChanged() {
	long now[2];
	Stamp(now);
	return now[0] != loadedStamp[0] || now[1] != loadedStamp[1];
}

void SettingsLoad() {
	std::string text;
	if (FileRead(choicesFile.empty() ? "Choices:Studio.Choices" : choicesFile, text, nullptr))
		SettingsParse(settings, text);
	loadedText = SettingsText(settings);
	Stamp(loadedStamp);
}

/* Written only if something has changed since it was read. */
void SettingsSave() {
	const std::string text = SettingsText(settings);
	if (text == loadedText)
		return;
	if (choicesFile.empty()) {
		(void)_swix(OS_File, _INR(0, 1) | _IN(4), 8L, "<Choices$Write>.Studio", 0L);
		(void)FileWrite("<Choices$Write>.Studio.Choices", text, 0xFFF);
	} else
		(void)FileWrite(choicesFile, text, 0xFFF);
	loadedText = text;
	Stamp(loadedStamp);
}
