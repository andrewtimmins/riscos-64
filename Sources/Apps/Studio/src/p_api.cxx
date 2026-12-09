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

/* p_api.cxx: auto-complete level 2 (Doc.Plans.DevTools 10.1): the API
 * index, <Studio$Dir>.APIIndex, made by Tools.studio.mkapiindex when
 * !Studio is built (the format: Doc.Studio.APIIndex).  The file is read
 * once and kept as it is; its entries are sorted by name, so a prefix is
 * found by binary search and nothing is built on a keystroke.
 *
 * C and C++ are offered functions, macros, types, enum constants and
 * SWI names; BBC BASIC the SWI names and its keywords.  A call tip is a
 * function's prototype, or a SWI's registers: as SYS takes them in
 * BASIC, as a list in C. */

#include "studio.h"
#include "../parts/tabkind.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::string text;
std::vector<uint32_t> lines;            /* where each entry starts */
std::string tip;

struct Entry {
	std::string_view name, kind, signature, header, description;
};

Entry At(size_t i) {
	const size_t start = lines[i];
	size_t end = text.find('\n', start);
	if (end == std::string::npos)
		end = text.size();
	std::string_view l(text.data() + start, end - start);
	Entry e;
	std::string_view *field[5] = { &e.name, &e.kind, &e.signature, &e.header, &e.description };
	for (int k = 0; k < 5; k++) {
		const size_t tab = l.find('\t');
		*field[k] = l.substr(0, tab);
		if (tab == std::string_view::npos)
			break;
		l.remove_prefix(tab + 1);
	}
	return e;
}

size_t LowerBound(std::string_view name) {
	size_t lo = 0, hi = lines.size();
	while (lo < hi) {
		const size_t mid = (lo + hi) / 2;
		if (At(mid).name.compare(name) < 0)
			lo = mid + 1;
		else
			hi = mid;
	}
	return lo;
}

bool Basic(const char *language) { return strncmp(language, "BBC BASIC", 9) == 0; }
bool CLike(const char *language) { return strcmp(language, "C") == 0 || strcmp(language, "C++") == 0; }

bool Offered(const char *language, std::string_view kind) {
	if (kind.empty())
		return false;
	if (Basic(language))
		return kind[0] == 'S' || kind[0] == 'k';
	if (CLike(language))
		return kind[0] != 'k' && kind[0] != 'r';
	return false;
}

int Complete(void *, const char *language, const char *, const char *prefix, char *out, size_t size) {
	const std::string_view p(prefix);
	int n = 0;
	size_t used = 0;
	std::string_view last;
	if (lines.empty() || p.size() < 2 || size < 2)
		return 0;
	out[0] = 0;
	for (size_t i = LowerBound(p); i < lines.size() && n < 300; i++) {
		const Entry e = At(i);
		if (e.name.compare(0, p.size(), p) != 0)
			break;
		if (!Offered(language, e.kind) || e.name == last || e.name.size() == p.size())
			continue;
		if (used + e.name.size() + 2 > size)
			break;
		memcpy(out + used, e.name.data(), e.name.size());
		used += e.name.size();
		out[used++] = '\n';
		out[used] = 0;
		last = e.name;
		n++;
	}
	return n;
}

/* "&400C7; in R0 bits32 mask; in R1 pointer block; out R0 handle event" */
struct Reg {
	int n;
	std::string type, what;
};

void Registers(std::string_view signature, std::string &number, std::vector<Reg> &in, std::vector<Reg> &out) {
	size_t at = 0;
	bool first = true;
	while (at <= signature.size()) {
		size_t end = signature.find("; ", at);
		if (end == std::string_view::npos)
			end = signature.size();
		const std::string part(signature.substr(at, end - at));
		at = end + 2;
		if (first) {
			number = part;
			first = false;
			continue;
		}
		char dir[8] = "", type[32] = "";
		int r = -1, used = 0;
		if (sscanf(part.c_str(), "%7s R%d %31s%n", dir, &r, type, &used) < 3)
			continue;
		std::string what = part.substr(static_cast<size_t>(used));
		while (!what.empty() && what[0] == ' ')
			what.erase(0, 1);
		(strcmp(dir, "out") == 0 ? out : in).push_back({ r, type, what.empty() ? std::string(type) : what });
	}
}

/* The registers as SYS takes them: in order, a place left empty for one
 * that is not passed. */
std::string SysList(const std::vector<Reg> &regs) {
	std::vector<std::string> place;
	for (const Reg &r : regs) {
		if (r.n < 0 || r.n > 9)
			continue;
		if (place.size() <= static_cast<size_t>(r.n))
			place.resize(static_cast<size_t>(r.n) + 1);
		place[static_cast<size_t>(r.n)] = r.what;
	}
	std::string s;
	for (size_t i = 0; i < place.size(); i++)
		s += (i ? "," : "") + place[i];
	return s;
}

const char *CallTip(void *, const char *language, const char *word) {
	if (lines.empty())
		return nullptr;
	const std::string_view w(word);
	const bool basic = Basic(language);
	if (!basic && !CLike(language))
		return nullptr;
	for (size_t i = LowerBound(w); i < lines.size(); i++) {
		const Entry e = At(i);
		if (e.name != w)
			break;
		if (e.kind == "S") {
			std::string number;
			std::vector<Reg> in, out;
			Registers(e.signature, number, in, out);
			if (basic) {
				tip = "SYS \"" + std::string(e.name) + "\"";
				if (!in.empty())
					tip += "," + SysList(in);
				if (!out.empty())
					tip += " TO " + SysList(out);
			} else {
				tip = std::string(e.name) + " " + number;
				for (const Reg &r : in)
					tip += "\n  in  R" + std::to_string(r.n) + "  " + r.type + (r.what != r.type ? " " + r.what : "");
				for (const Reg &r : out)
					tip += "\n  out R" + std::to_string(r.n) + "  " + r.type + (r.what != r.type ? " " + r.what : "");
			}
			if (!e.description.empty())
				tip += "\n" + std::string(e.description);
			return tip.c_str();
		}
		if (!basic && (e.kind == "f" || (e.kind == "m" && e.signature.find('(') != std::string_view::npos))) {
			tip = std::string(e.signature);
			if (!e.header.empty())
				tip += "\n<" + std::string(e.header) + ">";
			if (!e.description.empty())
				tip += "\n" + std::string(e.description);
			return tip.c_str();
		}
	}
	return nullptr;
}

/* The header a name comes from is all the index knows of where it is
 * defined: said in the status bar, and no file is opened. */
bool Definition(void *, const char *language, const char *word, char *, size_t, int *) {
	if (lines.empty() || !CLike(language))
		return false;
	const std::string_view w(word);
	const size_t i = LowerBound(w);
	if (i < lines.size() && At(i).name == w && !At(i).header.empty())
		studio_status((std::string(w) + " is declared in <" + std::string(At(i).header) + ">").c_str());
	return false;
}

const studio_completion source = { nullptr, Complete, CallTip, Definition };

bool Load(const std::string &path) {
	text.clear();
	if (!FileRead(path, text, nullptr))
		return false;
	/* a reader refuses a format it does not know */
	if (text.compare(0, 31, "# RiscOS-64 API index, format 1") != 0 || (text.size() > 31 && text[31] != '\n')) {
		text.clear();
		return false;
	}
	lines.clear();
	for (size_t at = 0; at < text.size();) {
		if (text[at] != '#' && text[at] != '\n')
			lines.push_back(static_cast<uint32_t>(at));
		const size_t end = text.find('\n', at);
		if (end == std::string::npos)
			break;
		at = end + 1;
	}
	return !lines.empty();
}

}

/* The index's entries, for the tests; and reading one from another place. */
extern "C" size_t studio_api_load(const char *path) {
	return Load(path) ? lines.size() : 0;
}

extern "C" void studio_part_api_init(void) {
	if (lines.empty())
		(void)Load(std::string(studio_dir()) + ".APIIndex");
	studio_completion_register(&source);
}
