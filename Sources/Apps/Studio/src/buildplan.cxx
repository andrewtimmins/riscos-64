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

/* buildplan.cxx: what the tab in front is, and what Build, Run, Clean and Check
 * 64-bit port do for it.
 *
 * What a file is comes from its type (BASIC &FFB, Obey &FEB, Command &FFE),
 * its language (the extension, or the directory it is in: c.main), and the
 * Makefile above it: the folder it is in, then the ones above, up to the
 * open folder (or at most a few levels).  A Makefile makes it part of a
 * project; make runs in the folder that has it.  A BASIC or Obey file is
 * never part of a C project, whatever folder it is in.
 *
 * Run is for what Build made: an application is started, a program is run in
 * a Terminal tab, a module is loaded.  BASIC and Obey files are run as they
 * are.  Check 64-bit port reads C and assembler sources only. */

#include "studio.h"
#include "project.h"
#include "buildplan.h"

#include <cstring>

namespace buildplan {

namespace {

constexpr int FT_BASIC = 0xFFB, FT_OBEY = 0xFEB, FT_COMMAND = 0xFFE;

std::string Lower(std::string s) {
	for (char &c : s)
		c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
	return s;
}

bool StartsWith(const std::string &s, const std::string &prefix) {
	return !prefix.empty() && s.size() >= prefix.size() && strncasecmp(s.c_str(), prefix.c_str(), prefix.size()) == 0;
}

bool Same(const std::string &a, const std::string &b) {
	return a.size() == b.size() && strncasecmp(a.c_str(), b.c_str(), a.size()) == 0;
}

bool IsFile(const std::string &path) {
	int type = 0;
	return FileInfo(path, &type, nullptr, nullptr) && (type == 1 || type == 3);
}

bool IsDir(const std::string &path) {
	int type = 0;
	return FileInfo(path, &type, nullptr, nullptr) && (type == 2 || type == 3);
}

/* The folder with the Makefile: dir itself, or the nearest above it, no higher than stop (when the file is
 * inside it) and never the disc's root. */
std::string FindRoot(std::string dir, const std::string &stop) {
	for (int level = 0; level < 10 && !dir.empty(); level++) {
		if (IsFile(dir + ".Makefile"))
			return dir;
		if (Same(dir, stop) || dir.back() == '$' || dir.find('.') == std::string::npos)
			break;
		dir = Parent(dir);
	}
	return std::string();
}

bool IsCDir(const std::string &leaf) {
	const std::string l = Lower(leaf);
	return l == "c" || l == "h" || l == "s" || l == "cc" || l == "cpp" || l == "c++" || l == "hdr";
}

bool IsSourceName(const std::string &leaf) {
	const size_t dot = leaf.rfind('.'), slash = leaf.rfind('/');
	const std::string ext = Lower(slash != std::string::npos ? leaf.substr(slash + 1) : dot != std::string::npos ? leaf.substr(dot + 1) : "");
	return ext == "c" || ext == "h" || ext == "cpp" || ext == "cc" || ext == "cxx" || ext == "hpp" || ext == "s";
}

/* Any C or assembler source in the folder, or one level down (the c, h and s folders and
 * their kin, or .c files on a foreign name). */
bool HasSources(const std::string &folder, int depth = 0) {
	int seen = 0;
	for (const DirEntry &e : DirRead(folder)) {
		if (++seen > 400)
			break;
		if (e.dir) {
			if (IsCDir(e.name)) {
				if (!DirRead(folder + "." + e.name).empty())
					return true;
			} else if (depth < 1 && e.name[0] != '!' && HasSources(folder + "." + e.name, depth + 1))
				return true;
		} else if (IsSourceName(e.name))
			return true;
	}
	return false;
}

/* The SDK's own files (headers, tools, makefiles): not a person's to build or to check. */
bool InSdkOwn(const std::string &path) {
	const std::string sdk = project::SdkDir();
	if (sdk.empty() || !StartsWith(path, sdk + "."))
		return false;
	return !StartsWith(path, sdk + ".Examples.") && !StartsWith(path, sdk + ".Skeletons.") &&
	       !Same(path, sdk + ".Examples") && !Same(path, sdk + ".Skeletons");
}

std::string KindLabel(const std::string &kind) {
	if (kind == "CApp") return "C desktop application";
	if (kind == "CUtil") return "C command-line program";
	if (kind == "CModule") return "C module";
	if (kind == "CLibrary") return "C library";
	return "Makefile project";
}

std::string LeafOf(const std::string &path) { return Leaf(path); }

/* Where a lone C file's program goes: beside the c folder it is in (c.hello -> hello),
 * or beside the file with its extension off. */
std::string LoneOut(const std::string &path) {
	std::string leaf = Leaf(path);
	const size_t slash = leaf.rfind('/');
	if (slash != std::string::npos)
		leaf = leaf.substr(0, slash);
	const std::string dir = Parent(path);
	if (!dir.empty() && IsCDir(Leaf(dir)) && Leaf(dir).size() <= 3) {
		const std::string up = Parent(dir);
		return (up.empty() ? std::string() : up + ".") + leaf;
	}
	return (dir.empty() ? std::string() : dir + ".") + leaf;
}

void FillProject(Plan &p, const std::string &root) {
	p.root = root;
	p.buildKind = B_MAKE;
	p.build = p.clean = true;
	std::string text;
	project::Info info;
	if (FileRead(root + ".Makefile", text, nullptr))
		info = project::Parse(text);
	p.makefileKind = info.kind;
	p.label = KindLabel(info.kind);
	std::string component = info.Value("COMPONENT");
	while (!component.empty() && (component.back() == ' ' || component.back() == '\r'))
		component.pop_back();
	if (info.kind == "CApp") {
		std::string app = info.Value("APP");
		if (app.empty() || app.find('$') != std::string::npos)
			app = "!" + component;
		p.runKind = R_APP;
		p.runPath = root + "." + app;
		p.run = !component.empty();
		if (!p.run)
			p.runWhy = "The Makefile does not say what the application is called (COMPONENT)";
	} else if (info.kind == "CUtil") {
		p.runKind = R_PROGRAM;
		p.runPath = root + "." + component;
		p.run = !component.empty();
		if (!p.run)
			p.runWhy = "The Makefile does not say what the program is called (COMPONENT)";
	} else if (info.kind == "CModule") {
		p.runKind = R_MODULE;
		p.runPath = root + "." + component;
		p.run = !component.empty();
		if (!p.run)
			p.runWhy = "The Makefile does not say what the module is called (COMPONENT)";
	} else if (info.kind == "CLibrary") {
		p.run = false;
		p.runWhy = "A library is not run: link it into a program";
	} else {
		p.runKind = R_MAKE;
		p.run = true;
	}
	p.summary = p.label + ": Build runs make in " + LeafOf(root);
	p.badge = std::string(info.kind == "CApp" ? "C application" : info.kind == "CUtil" ? "C program" :
			      info.kind == "CModule" ? "C module" : info.kind == "CLibrary" ? "C library" : "Makefile") + ": make";
	if (InSdkOwn(root)) {
		p.build = p.clean = p.run = p.check = false;
		p.buildWhy = p.cleanWhy = p.runWhy = p.checkWhy = "These are the SDK's own files: copy an example or a skeleton out to build it";
		p.summary = "The SDK's own files: nothing to build here";
		p.badge = "SDK files";
		return;
	}
	if (HasSources(root)) {
		p.check = true;
		p.checkPath = root;
	} else
		p.checkWhy = "No C sources here: there is nothing for the 64-bit check to read";
}

}

Plan For(const std::string &path, int filetype, const std::string &language, const std::string &folder) {
	Plan p;
	const std::string lang = language;
	const bool basic = lang == "BBC BASIC" || (lang.empty() && filetype == FT_BASIC);
	const bool obey = lang == "Obey" || lang == "Command" || (lang.empty() && (filetype == FT_OBEY || filetype == FT_COMMAND));
	if (path.empty() && folder.empty()) {
		p.summary = "Nothing open: open a folder, or a file";
		p.badge = "Nothing open";
		p.buildWhy = p.runWhy = p.cleanWhy = p.checkWhy = "Nothing is open: open a folder or a file first";
		return p;
	}
	p.subject = path.empty() ? folder : path;
	/* the file in front, if there is one: a BASIC or Obey file is its own kind of thing */
	if (!path.empty() && basic) {
		p.kind = K_BASIC;
		p.label = "BBC BASIC program";
		p.summary = "BASIC program: Run runs it. It is not built";
		p.badge = "BBC BASIC: Run only";
		p.buildWhy = "A BASIC program is not built: Run runs it";
		p.cleanWhy = "A BASIC program has nothing to clean";
		p.checkWhy = "The 64-bit check reads C and assembler, not BASIC";
		const std::string dir = Parent(path);
		if (!dir.empty() && Leaf(dir)[0] == '!' && IsDir(dir)) {
			/* !MyApp.!RunImage: Run starts the application */
			p.runKind = R_APP;
			p.runPath = dir;
			p.run = true;
			p.summary = "BASIC program in " + Leaf(dir) + ": Run starts the application";
		} else if (filetype == FT_BASIC || filetype < 0) {
			p.runKind = R_BASIC;
			p.runPath = path;
			p.run = true;
		} else
			p.runWhy = "This BASIC is kept as text: save it as a BASIC program (type &FFB) to run it";
		return p;
	}
	if (!path.empty() && obey) {
		p.kind = K_OBEY;
		p.label = "Obey file";
		p.summary = "Obey file: Run runs it. It is not built";
		p.badge = "Obey: Run only";
		p.buildWhy = "An Obey file is not built: Run runs it";
		p.cleanWhy = "An Obey file has nothing to clean";
		p.checkWhy = "The 64-bit check reads C and assembler, not Obey files";
		p.runKind = R_OBEY;
		p.runPath = path;
		p.run = true;
		return p;
	}
	const std::string dir = path.empty() ? folder : Parent(path);
	const std::string stop = (!folder.empty() && (path.empty() || StartsWith(path, folder + "."))) ? folder : std::string();
	const std::string root = FindRoot(dir, stop);
	const bool isC = lang == "C" || lang == "C++" || lang == "Assembler" || IsCDir(Leaf(dir)) || IsSourceName(path);
	if (!root.empty()) {
		p.kind = K_PROJECT;
		FillProject(p, root);
		return p;
	}
	if (!path.empty() && isC && !InSdkOwn(path)) {
		p.kind = K_CFILE;
		p.label = lang == "Assembler" ? "Assembler file" : lang == "C++" ? "C++ file" : "C file";
		p.badge = p.label + ": no Makefile";
		p.root = dir;
		p.buildKind = B_LONE;
		p.loneOut = LoneOut(path);
		p.build = lang != "Assembler" && !(StartsWith(Leaf(dir), "h") && Leaf(dir).size() == 1);
		if (p.build) {
			p.run = true;
			p.runKind = R_PROGRAM;
			p.runPath = p.loneOut;
			p.summary = p.label + " with no Makefile: Build compiles it alone into " + Leaf(p.loneOut);
		} else {
			p.buildWhy = "A header or assembler file is not built on its own: it needs a Makefile or a C file that uses it";
			p.runWhy = p.buildWhy;
			p.summary = p.label + " with no Makefile: nothing to build";
		}
		p.cleanWhy = "No Makefile here, so there is nothing for make clean to do";
		p.check = true;
		p.checkPath = path;
		return p;
	}
	if (!path.empty()) {
		p.kind = K_OTHER;
		p.label = lang.empty() ? "File" : lang + " file";
		p.summary = p.label + ": nothing to build (no Makefile here or above)";
		p.badge = "No Makefile";
		p.buildWhy = p.runWhy = p.cleanWhy = "There is no Makefile in this file's folder or the ones above it: a project is a folder with a Makefile (Tools > New project...)";
		p.checkWhy = isC ? "These are the SDK's own files: the 64-bit check is for your sources" : "The 64-bit check reads C and assembler sources: this is not one";
		return p;
	}
	p.kind = K_FOLDER;
	p.label = "Folder";
	p.summary = "Folder with no Makefile: nothing to build";
	p.badge = "No Makefile";
	p.buildWhy = p.runWhy = p.cleanWhy = "This folder has no Makefile: a project is a folder with a Makefile (Tools > New project...)";
	if (InSdkOwn(folder))
		p.checkWhy = "These are the SDK's own files: the 64-bit check is for your sources";
	else if (HasSources(folder)) {
		p.check = true;
		p.checkPath = folder;
	} else
		p.checkWhy = "No C sources here: there is nothing for the 64-bit check to read";
	return p;
}

namespace {
Plan current;
std::string key;
bool valid = false;
}

const Plan &Current() {
	int ft = 0;
	const std::string path = frame::ActivePath(&ft);
	const std::string k = path + "|" + std::to_string(ft) + "|" + frame::ActiveLanguage() + "|" + frame::Folder() + "|" + project::SdkDir();
	if (!valid || k != key) {
		current = For(path, ft, frame::ActiveLanguage(), frame::Folder());
		key = k;
		valid = true;
	}
	return current;
}

void Invalidate() { valid = false; }

std::string BuildCommand(const Plan &p, const char *profile) {
	auto quoted = [](const std::string &posix) { return posix.find(' ') != std::string::npos ? "'" + posix + "'" : posix; };
	if (p.buildKind == B_MAKE) {
		std::string c = "make -C " + quoted(project::PosixName(p.root));
		if (p.makefileKind.size() != 0 && profile != nullptr)
			c += std::string(" PROFILE=") + profile;
		return c;
	}
	if (p.buildKind == B_LONE)
		/* the Debug profile as the SDK's makefiles have it (SDKTools: -Og -g -DDEBUG) */
		return std::string("cc -Wall -Wextra ") +
		       (profile != nullptr && strcmp(profile, "debug") == 0 ? "-Og -g -DDEBUG" : "-Otime") + " -o " +
		       quoted(project::PosixName(p.loneOut)) + " " + quoted(project::PosixName(p.subject));
	return std::string();
}

std::string CleanCommand(const Plan &p) {
	if (p.buildKind != B_MAKE)
		return std::string();
	return "make -C " + (project::PosixName(p.root).find(' ') != std::string::npos ? "'" + project::PosixName(p.root) + "'" : project::PosixName(p.root)) + " clean";
}

std::string CheckCommand(const Plan &p) {
	if (p.checkPath.empty())
		return std::string();
	const std::string posix = project::PosixName(p.checkPath);
	return "portcheck -fix " + (posix.find(' ') != std::string::npos ? "'" + posix + "'" : posix);
}

bool SdkReady() { return project::SdkReady(); }

}
