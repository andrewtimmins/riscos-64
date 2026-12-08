// Copyright 2026 RISC OS Developments Ltd
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Lexer for RISC OS Obey (&FEB) and Command (&FFE) files: "obey".
//
// A line is a * command: leading spaces and stars, the command, what it is
// given.  A line whose first character (after those) is | is a comment.
// <Name> is a system variable, %0 to %9 and %*0 to %*9 an Obey file's
// parameters, |x a GSTrans escape.  Set, SetMacro, SetEval and Unset are
// followed by a variable's name; If ... Then ... Else each start a command
// again.  Every line stands alone: there is no state from line to line.

#include <cstdlib>
#include <cassert>
#include <cstring>

#include <string>
#include <string_view>
#include <vector>
#include <algorithm>
#include <iterator>

#include "ILexer.h"
#include "Scintilla.h"
#include "SciLexer.h"

#include "WordList.h"
#include "LexAccessor.h"
#include "Accessor.h"
#include "LexerModule.h"

#include "RiscOSLexers.h"

using namespace Lexilla;

namespace {

constexpr bool IsDigit(unsigned char c) noexcept { return c >= '0' && c <= '9'; }
constexpr bool IsHex(unsigned char c) noexcept {
	return IsDigit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}
constexpr bool IsSpace(unsigned char c) noexcept { return c == ' ' || c == '\t'; }
constexpr char Lower(char c) noexcept { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

// Commands shown as keywords unless word list 0 says otherwise: the ones a
// boot or run file is made of (the kernel's, the Obey module's and the
// desktop's), lower case, sorted.
constexpr std::string_view obeyKeywords[] = {
	"access", "addapp", "alias", "appsize", "basic", "cdir", "changedynamicarea", "close", "configure", "copy",
	"create", "delete", "desktop", "dir", "do", "echo", "else", "error", "eval", "ex", "exec", "filer_boot",
	"filer_closedir", "filer_opendir", "filer_run", "fx", "go", "gos", "iconsprites", "if", "ifthere", "ignore",
	"key", "load", "loadmodefile", "obey", "pin", "quit", "remove", "rename", "repeat", "rmensure", "rmfaster",
	"rminsert", "rmkill", "rmload", "rmreinit", "rmrun", "rmtidy", "run", "save", "set", "seteval", "setmacro",
	"settype", "show", "spool", "spoolon", "stamp", "status", "then", "time", "toolsprites", "type", "unalias",
	"unset", "wimpmode", "wimpslot", "wimptask", "wipe", "x",
};

bool IsKeyword(const WordList &given, std::string_view word) {
	std::string lower(word);
	std::transform(lower.begin(), lower.end(), lower.begin(), Lower);
	return (given.Length() > 0) ? given.InList(lower) :
		std::binary_search(std::begin(obeyKeywords), std::end(obeyKeywords), std::string_view(lower));
}

bool Same(std::string_view word, std::string_view lower) noexcept {
	return word.size() == lower.size() && std::equal(word.begin(), word.end(), lower.begin(),
		[](char a, char b) { return Lower(a) == b; });
}

void StyleLine(std::string_view text, std::vector<char> &styles, const WordList &keywords) {
	const size_t n = text.size();
	styles.assign(n, SCE_OBEY_DEFAULT);
	const auto at = [&](size_t i) -> unsigned char { return (i < n) ? static_cast<unsigned char>(text[i]) : 0; };
	const auto set = [&](size_t from, size_t to, int style) {
		std::fill(styles.begin() + from, styles.begin() + std::min(to, n), static_cast<char>(style));
	};
	size_t i = 0;
	while (IsSpace(at(i)) || at(i) == '*') {
		if (at(i) == '*')
			set(i, i + 1, SCE_OBEY_OPERATOR);
		i++;
	}
	if (at(i) == '|') {
		set(i, n, SCE_OBEY_COMMENT);
		return;
	}
	enum class Next { command, varName, argument };
	Next expect = Next::command;
	bool inIf = false;		// Then and Else are words of this line
	bool inString = false;
	int thenCommand = 0;		// RMEnsure: a command after this many more words

	while (i < n) {
		const unsigned char c = at(i);
		const size_t start = i;
		const int base = inString ? SCE_OBEY_STRING : SCE_OBEY_DEFAULT;
		if (c == '"') {
			set(start, ++i, SCE_OBEY_STRING);
			inString = !inString;
			if (!inString && expect == Next::command)
				expect = Next::argument;
			continue;
		}
		if (c == '<') {			// <Name>, <65>, <&41>: no spaces, something in it
			size_t end = i + 1;
			while (end < n && text[end] != '>' && text[end] != '<' && text[end] != '"' && !IsSpace(at(end)))
				end++;
			if (end < n && text[end] == '>' && end > i + 1) {
				i = end + 1;
				set(start, i, SCE_OBEY_VARIABLE);
				continue;
			}
		}
		if (c == '%' && at(i + 1) == '%') {	// a % for whoever reads the line next
			i += 2;
			set(start, i, SCE_OBEY_ESCAPE);
			continue;
		}
		if (c == '%') {
			size_t end = i + 1;
			if (at(end) == '*')
				end++;
			if (IsDigit(at(end))) {
				i = end + 1;
				set(start, i, SCE_OBEY_PARAMETER);
				continue;
			}
		}
		if (c == '|' && i + 1 < n) {	// GSTrans: |M, |", ||, |<, |!
			i += (at(i + 1) == '!' && i + 2 < n) ? 3 : 2;
			set(start, i, SCE_OBEY_ESCAPE);
			continue;
		}
		if (inString || IsSpace(c)) {
			set(start, ++i, base);
			continue;
		}
		// a word: to the next space, quote, variable, parameter or operator
		size_t end = i;
		while (end < n && !IsSpace(at(end)) && !std::strchr("\"<>%|=(){},;+", text[end]))
			end++;
		if (end == i) {
			set(start, ++i, SCE_OBEY_OPERATOR);
			if (expect == Next::command && c != '<' && c != '%')
				expect = Next::argument;
			continue;
		}
		const std::string_view word = text.substr(i, end - i);
		i = end;
		// A word runs on into a variable or parameter (<Obey$Dir>.!RunImage, Alias$@RunType_%0).
		const bool joined = at(end) == '<' || at(end) == '%' || (start > 0 && (text[start - 1] == '>' || IsDigit(at(start - 1))) &&
			(styles[start - 1] == SCE_OBEY_VARIABLE || styles[start - 1] == SCE_OBEY_PARAMETER));
		if (expect == Next::varName) {
			set(start, end, SCE_OBEY_VARNAME);
			if (at(end) != '<' && at(end) != '%')
				expect = Next::argument;
			continue;
		}
		if (inIf && (Same(word, "then") || Same(word, "else"))) {
			set(start, end, SCE_OBEY_KEYWORD);
			expect = Next::command;
			continue;
		}
		if (expect == Next::command) {
			const bool keyword = !joined && IsKeyword(keywords, word);
			set(start, end, keyword ? SCE_OBEY_KEYWORD : SCE_OBEY_COMMAND);
			if (at(end) == '<' || at(end) == '%')
				continue;		// the command's name is not finished
			expect = Next::argument;
			if (keyword) {
				if (Same(word, "set") || Same(word, "setmacro") || Same(word, "seteval") || Same(word, "unset"))
					expect = Next::varName;
				else if (Same(word, "if") || Same(word, "ifthere"))
					inIf = true;
				else if (Same(word, "rmensure"))
					thenCommand = 2;	// RMEnsure <module> <version> <command>
				else if (Same(word, "x") || Same(word, "do") || Same(word, "repeat") || Same(word, "wimptask"))
					expect = Next::command;	// what follows is a command itself
			}
			continue;
		}
		if (thenCommand > 0 && --thenCommand == 0)
			expect = Next::command;
		// numbers: 10, 3.10, 32K, &FFB
		const auto digitOrDot = [](char ch) { return IsDigit(ch) || ch == '.'; };
		bool number = false;
		if (word[0] == '&' && word.size() > 1)
			number = std::all_of(word.begin() + 1, word.end(), IsHex);
		else if (IsDigit(word[0]))
			number = std::all_of(word.begin(), word.end() - 1, digitOrDot) &&
				(IsDigit(word.back()) || word.back() == 'K' || word.back() == 'k' || word.back() == 'M' || word.back() == 'G');
		set(start, end, (number && !joined) ? SCE_OBEY_NUMBER : SCE_OBEY_DEFAULT);
	}
}

void ColouriseObeyDoc(Sci_PositionU startPos, Sci_Position length, int, WordList *keywordlists[], Accessor &styler) {
	const Sci_Position endPos = static_cast<Sci_Position>(startPos) + length;
	Sci_Position line = styler.GetLine(startPos);
	Sci_Position startOfLine = styler.LineStart(line);
	styler.StartAt(startOfLine);
	styler.StartSegment(startOfLine);
	std::string text;
	std::vector<char> styles;
	while (startOfLine < endPos) {
		const Sci_Position endLine = styler.LineStart(line + 1);
		styler.GetRange(startOfLine, endLine, text);
		size_t used = text.size();
		while (used > 0 && (text[used - 1] == '\n' || text[used - 1] == '\r'))
			used--;
		StyleLine(std::string_view(text).substr(0, used), styles, *keywordlists[0]);
		styles.resize(text.size(), SCE_OBEY_DEFAULT);
		for (size_t i = 1; i <= styles.size(); i++) {
			if (i == styles.size() || styles[i] != styles[i - 1])
				styler.ColourTo(startOfLine + static_cast<Sci_Position>(i) - 1, styles[i - 1]);
		}
		line++;
		startOfLine = endLine;
	}
}

const char *const obeyWordLists[] = {
	"Commands shown as keywords",
	nullptr,
};

}

extern const LexerModule lmObey(SCLEX_OBEY, ColouriseObeyDoc, "obey", nullptr, obeyWordLists);
