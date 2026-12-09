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

/* theme.cxx: theme files (Doc.Plans.DevTools 10.5).  A theme is a text
 * file of "name: value" lines:
 *
 *   name: Dark                     as the Choices window lists it
 *   dark: yes                      which of the desktop's looks it suits
 *   background: #1E1E1E            the editor's own colours (colNames)
 *   token comment: #6A9955 italic  a token kind's colour, bold, italic
 *   [C]                            from here on, overrides for a language
 *   token keyword: #C586C0 bold
 *
 * Lines starting with # or | are comments.  What a file does not say
 * stays as the built-in light theme has it. */

#include "studio.h"

const char *const tokNames[T_COUNT] = { "default", "comment", "keyword", "type", "string", "number",
					"preprocessor", "operator", "identifier", "swi", "label", "error" };

const char *const colNames[C_COUNT] = {
	"background", "text", "selection", "currentline", "linenumbers", "margin", "caret", "guide",
	"brace", "findmark", "bookmark", "sidebar", "sidebartext", "sidebarselection", "tabbar", "tab",
	"tabactive", "tabtext", "tabactivetext", "status", "statustext", "panel", "paneltext",
	"border", "accent", "toolbar", "scrollbar", "minimap", "input" };

Theme::Theme() {
	static const uint32_t light[C_COUNT] = {
		0xFFFFFF, 0x1F2328, 0xB6D7FF, 0xF2F4F7, 0x5F6B76, 0xF6F8FA, 0x000000, 0xD0D7DE,
		0xFFD866, 0xFFF2A8, 0x1F5FC4, 0xF0F2F4, 0x1F2328, 0xD0E4FF, 0xE4E7EB, 0xE4E7EB,
		0xFFFFFF, 0x4A5158, 0x1F2328, 0xF6F8FA, 0x4A5158, 0xF6F8FA, 0x1F2328,
		0xC8CDD3, 0x1F5FC4, 0, 0, 0, 0 };
	for (int i = 0; i < C_TOOLBAR; i++)
		col[i] = light[i];
	ThemeDerive(*this);
	static const struct { Tok t; uint32_t fg; bool bold, italic; } toks[] = {
		{ T_DEFAULT, 0x1F2328, false, false }, { T_COMMENT, 0x5F6B76, false, true },
		{ T_KEYWORD, 0xB3261E, true, false }, { T_TYPE, 0x6639BA, false, false },
		{ T_STRING, 0x0A5C36, false, false }, { T_NUMBER, 0x0550AE, false, false },
		{ T_PREPROC, 0x8A4600, false, false }, { T_OPERATOR, 0x1F2328, false, false },
		{ T_IDENT, 0x1F2328, false, false }, { T_SWI, 0x0B5CAD, true, false },
		{ T_LABEL, 0x6639BA, false, false }, { T_ERROR, 0xB3261E, false, false } };
	for (const auto &k : toks) {
		tok[k.t].fg = k.fg;
		tok[k.t].bold = k.bold;
		tok[k.t].italic = k.italic;
		tok[k.t].set = true;
	}
}

namespace {

std::string Trim(const std::string &s) {
	size_t a = 0, b = s.size();
	while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r'))
		a++;
	while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r'))
		b--;
	return s.substr(a, b - a);
}

std::string Lower(std::string s) {
	for (char &c : s)
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c + 32);
	return s;
}

bool ParseColour(const std::string &s, uint32_t &out) {
	if (s.size() != 7 || s[0] != '#')
		return false;
	uint32_t v = 0;
	for (size_t i = 1; i < 7; i++) {
		const char c = s[i];
		int d;
		if (c >= '0' && c <= '9') d = c - '0';
		else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
		else return false;
		v = (v << 4) | static_cast<uint32_t>(d);
	}
	out = v;
	return true;
}

double Luminance(uint32_t c) {
	double l = 0;
	const double weight[3] = { 0.2126, 0.7152, 0.0722 };
	for (int i = 0; i < 3; i++) {
		const double v = ((c >> (16 - 8 * i)) & 0xFF) / 255.0;
		l += weight[i] * (v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4));
	}
	return l;
}

}

/* What a theme did not say for itself (studio.h). */
void ThemeDerive(Theme &t) {
	auto mix = [](uint32_t a, uint32_t b, int percent) {
		uint32_t out = 0;
		for (int shift = 0; shift < 24; shift += 8)
			out |= ((((a >> shift) & 255) * static_cast<uint32_t>(100 - percent) + ((b >> shift) & 255) * static_cast<uint32_t>(percent) + 50) / 100) << shift;
		return out;
	};
	if (!t.given[C_TOOLBAR])
		t.col[C_TOOLBAR] = t.col[C_PANEL];
	if (!t.given[C_SCROLLBAR])
		t.col[C_SCROLLBAR] = mix(t.col[C_BACK], t.col[C_TEXT], 28);
	if (!t.given[C_MINIMAP])
		t.col[C_MINIMAP] = t.col[C_SELECTION];
	if (!t.given[C_INPUT])
		t.col[C_INPUT] = t.col[C_BACK];
}

double ContrastRatio(uint32_t a, uint32_t b) {
	const double la = Luminance(a), lb = Luminance(b);
	return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

bool ThemeParse(Theme &t, const std::string &text, int *badLine) {
	std::string section;
	int line = 0;
	size_t at = 0;
	while (at < text.size()) {
		size_t end = text.find('\n', at);
		if (end == std::string::npos)
			end = text.size();
		const std::string l = Trim(text.substr(at, end - at));
		at = end + 1;
		line++;
		if (l.empty() || l[0] == '#' || l[0] == '|')
			continue;
		if (l[0] == '[' && l.back() == ']') {
			section = Lower(Trim(l.substr(1, l.size() - 2)));
			continue;
		}
		const size_t colon = l.find(':');
		if (colon == std::string::npos) {
			if (badLine) *badLine = line;
			return false;
		}
		const std::string key = Lower(Trim(l.substr(0, colon)));
		const std::string value = Trim(l.substr(colon + 1));
		if (key.compare(0, 6, "token ") == 0) {
			const std::string kind = Trim(key.substr(6));
			int k = -1;
			for (int i = 0; i < T_COUNT; i++)
				if (kind == tokNames[i])
					k = i;
			TokStyle st;
			st.set = true;
			bool ok = k >= 0;
			size_t p = 0;
			bool first = true;
			while (ok && p < value.size()) {
				size_t q = value.find(' ', p);
				if (q == std::string::npos)
					q = value.size();
				const std::string word = Lower(value.substr(p, q - p));
				p = q + 1;
				if (word.empty())
					continue;
				if (first)
					ok = ParseColour(word, st.fg);
				else if (word == "bold")
					st.bold = true;
				else if (word == "italic")
					st.italic = true;
				else
					ok = false;
				first = false;
			}
			if (!ok || first) {
				if (badLine) *badLine = line;
				return false;
			}
			if (section.empty())
				t.tok[k] = st;
			else
				t.lang[section][static_cast<size_t>(k)] = st;
			continue;
		}
		if (!section.empty()) {
			if (badLine) *badLine = line;
			return false;
		}
		if (key == "name") {
			t.name = value;
			continue;
		}
		if (key == "dark") {
			t.dark = Lower(value) == "yes";
			continue;
		}
		int c = -1;
		for (int i = 0; i < C_COUNT; i++)
			if (key == colNames[i])
				c = i;
		if (c < 0 || !ParseColour(value, t.col[c])) {
			if (badLine) *badLine = line;
			return false;
		}
		t.given[c] = true;
	}
	ThemeDerive(t);
	return true;
}
