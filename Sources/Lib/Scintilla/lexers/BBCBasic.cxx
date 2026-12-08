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

// BBC BASIC tokeniser and detokeniser: see BBCBasic.h.  The line references
// are to the BASIC module's source in the 32-bit tree, Sources/Programmer/
// BASIC.  This is our code written from reading that source; the token
// values and the keyword table are generated from it (mkbbctokens).

#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "BBCBasic.h"

namespace BBCBasic {

namespace {

constexpr bool IsDigit(unsigned char c) noexcept { return c >= '0' && c <= '9'; }

constexpr unsigned maxLineNumber = 65279;	// s/Lexical:226 (65280 is "maximum constant plus 1")
constexpr size_t maxLineLength = 255;		// s/Basic:1558-1559 (256 and over is "Line too long")

// The three bytes after TCONST (s/Lexical:105-118 CONSTI).
void PutConstant(std::string &out, unsigned n) {
	out.push_back(static_cast<char>((((n >> 12) & 0x0C) | ((n & 0xC0) >> 2)) ^ 0x54));
	out.push_back(static_cast<char>((n & 0x3F) | 0x40));
	out.push_back(static_cast<char>(((n >> 8) & 0x3F) | 0x40));
}

// And back (s/Lexical:23-32 SPGETN).
constexpr unsigned GetConstant(unsigned char b1, unsigned char b2, unsigned char b3) noexcept {
	const unsigned lo = ((b1 << 2) & 0xC0) ^ b2;
	const unsigned hi = (b3 ^ (b1 << 4)) & 0xFF;
	return lo | (hi << 8);
}

}

KeywordMatch MatchKeyword(std::string_view text, size_t pos) noexcept {
	if (pos >= text.size())
		return {};
	const char first = text[pos];
	if (first < 'A' || first > 'W')		// s/Lexical:261-264: "not worth bothering"
		return {};
	for (const Keyword &kw : keywords) {
		if (kw.text[0] != first)
			continue;
		size_t i = pos + 1;
		const char *t = kw.text + 1;
		bool matched = true;
		bool abbreviated = false;
		for (; *t; t++, i++) {
			const char c = (i < text.size()) ? text[i] : '\r';
			if (c == *t)
				continue;
			if (c == '.') {			// s/Lexical:277-278
				abbreviated = true;
				i++;
			} else {
				matched = false;
			}
			break;
		}
		if (!matched)
			continue;
		// s/Lexical:303-310: bit 0, ignore if the next character is a word
		// character; the search stops there, it does not try later entries.
		if ((kw.job & 1) && i < text.size() && IsWordChar(static_cast<unsigned char>(text[i])))
			return {};
		return {&kw, i - pos, abbreviated};
	}
	return {};
}

std::string TokeniseLine(std::string_view src, bool lineNumber) {
	std::string out;
	out.reserve(src.size());
	size_t i = 0;
	const auto peek = [&](size_t at) -> unsigned char {
		return (at < src.size()) ? static_cast<unsigned char>(src[at]) : 13;
	};
	unsigned smode = 0;		// bit 0 in a string, bit 2 given up (REM, DATA, *)
	int mode = 0;			// 0 left (start of a statement), 1 right (in an expression)
	bool consta = lineNumber;	// a number here is a line number
	unsigned char c = 0;

	for (;;) {
		c = peek(i++);			// s/Lexical:153-154
		out.push_back(static_cast<char>(c));
	examine:				// s/Lexical:155
		if (c == ' ')
			continue;
		if (c == 13 || c == 10) {
			out.pop_back();
			return out;
		}
		if (c == '"')
			smode ^= 1;
		if (smode & 255)
			continue;
		if (c == '&') {			// s/Lexical:171-184: a hex number is copied
			bool again = false;
			for (;;) {
				c = peek(i++);
				out.push_back(static_cast<char>(c));
				if (IsDigit(c))
					continue;
				if (c < 'A') {
					again = true;
					break;
				}
				if (c < 'G')
					continue;
				if (c < 'a')
					break;
				if (c < 'g')
					continue;
				break;
			}
			if (again)
				goto examine;
		}
		if (c == ':') {			// s/Lexical:185-186: start of a statement
			consta = false;
			mode = 0;
			continue;
		}
		if (c == ',')
			continue;
		if (c == '*') {			// s/Lexical:189-196
			if (mode == 0) {
				smode |= 4;	// a * command: the rest is not ours
				continue;
			}
			consta = false;
			mode = 1;
			continue;
		}
		bool number = false;
		if (c == '.') {
			number = true;
		} else if (IsDigit(c)) {
			number = true;
			if (consta) {		// s/Lexical:203-215, 232-238: a line number
				size_t j = i;
				unsigned value = c & 15;
				bool fits = true;
				unsigned char d;
				for (;;) {
					d = peek(j++);
					if (!IsDigit(d))
						break;
					value = value * 10 + (d & 15);
					if (value > maxLineNumber) {
						fits = false;
						break;
					}
				}
				if (fits) {
					out.back() = static_cast<char>(TCONST);
					PutConstant(out, value);
					out.push_back(static_cast<char>(d));
					i = j;
					c = d;
					goto examine;
				}
			}
		}
		if (number) {			// s/Lexical:220-226 MATCHZ, MATCHY
			do {
				c = peek(i++);
				out.push_back(static_cast<char>(c));
			} while (IsDigit(c) || c == '.');
			consta = false;
			mode = 1;
			goto examine;
		}
		if (c < 'A' || (c > 'W' && !IsWordChar(c))) {	// s/Lexical:260-261, 239-240: YMATCH
			consta = false;
			mode = 1;
			continue;
		}
		const KeywordMatch m = (c <= 'W') ? MatchKeyword(src, i - 1) : KeywordMatch{};
		if (!m.keyword) {		// s/Lexical:242-247 MATCHH: a name
			do {
				c = peek(i++);
				out.push_back(static_cast<char>(c));
			} while (IsWordChar(c));
			consta = false;
			mode = 1;
			goto examine;
		}
		i = i - 1 + m.length;
		unsigned job = m.keyword->job;
		unsigned char token = m.keyword->token;
		if (mode == 1 && token == TTRACE)	// s/Lexical:285-287
			job &= ~16u;
		// s/Lexical:289-301: "VDUP." is the VFP opcode, not VDU PRINT.
		if (mode == 1 && token == TPRINT && m.abbreviated && m.length == 2 && out.size() >= 2 &&
			static_cast<unsigned char>(out[out.size() - 2]) == TVDU && i >= 3 && src[i - 3] == 'U') {
			out.push_back('.');
			consta = false;
			mode = 0;
			continue;
		}
		if (job & 8) {			// s/Lexical:311-321: two bytes
			unsigned char prefix = TESCCOM;
			if (job & 64)
				prefix = TESCSTMT;
			if (job & 4) {
				prefix = TESCFN;
				job &= ~4u;
			}
			out.back() = static_cast<char>(prefix);
			out.push_back(static_cast<char>(token));
		} else {			// s/Lexical:322-326
			if ((job & 64) && mode == 0)
				token = static_cast<unsigned char>(token + (TPTR2 - TPTR));
			out.back() = static_cast<char>(token);
		}
		if (job & 2) {			// s/Lexical:327-332
			mode = 1;
			consta = false;
		}
		if (job & 4) {
			mode = 0;
			consta = false;
		}
		if (token == TFN || token == TPROC) {	// s/Lexical:333-341: the name is copied
			while (IsWordChar(peek(i)))
				out.push_back(src[i++]);
		}
		if (job & 16)			// s/Lexical:342-343
			consta = true;
		if (job & 32)			// s/Lexical:344, 347
			smode |= 4;
	}
}

std::string DetokeniseLine(std::string_view tokens, bool *usesLineNumbers, size_t *unlistable) {
	std::string out;
	out.reserve(tokens.size() * 2);
	unsigned expand = 0;			// R4 of LISTLINE: zero while tokens are expanded
	for (size_t i = 0; i < tokens.size();) {
		const unsigned char c = static_cast<unsigned char>(tokens[i++]);
		if (c == '"')			// s/Command:637-638
			expand ^= 1;
		if (expand != 0 || c < 0x7F) {	// s/Command:639-644
			out.push_back(static_cast<char>(c));
			continue;
		}
		if (c == TCONST) {		// s/Command:645-648
			if (i + 3 > tokens.size()) {
				if (unlistable)
					(*unlistable)++;
				out.push_back(static_cast<char>(c));
				continue;
			}
			const unsigned n = GetConstant(static_cast<unsigned char>(tokens[i]),
				static_cast<unsigned char>(tokens[i + 1]), static_cast<unsigned char>(tokens[i + 2]));
			i += 3;
			out += std::to_string(n);
			if (usesLineNumbers)
				*usesLineNumbers = true;
			expand = 0;
			continue;
		}
		if (c == TREM)			// s/Command:654-655: no more expansion
			expand = 4;
		// s/Lexical:394-411 TOKENADDR
		const char *name = nullptr;
		if (c == TESCFN || c == TESCCOM || c == TESCSTMT) {
			const size_t second = (i < tokens.size()) ? static_cast<unsigned char>(tokens[i]) : 0;
			const size_t index = second - 0x8E;
			if (c == TESCFN && second >= 0x8E && index < std::size(listFunction))
				name = listFunction[index];
			else if (c == TESCCOM && second >= 0x8E && index < std::size(listCommand))
				name = listCommand[index];
			else if (c == TESCSTMT && second >= 0x8E && index < std::size(listStatement))
				name = listStatement[index];
			if (name)
				i++;
		} else {
			name = listOne[c - 0x7F];
		}
		if (name) {
			out += name;
		} else {			// not a token BASIC has: kept as it is, and counted
			out.push_back(static_cast<char>(c));
			if (unlistable)
				(*unlistable)++;
		}
	}
	return out;
}

bool IsTokenised(std::string_view file) noexcept {
	size_t at = 0;
	for (;;) {
		if (at + 1 >= file.size() || file[at] != 13)
			return false;
		if (static_cast<unsigned char>(file[at + 1]) == 0xFF)
			return true;
		if (at + 3 >= file.size())
			return false;
		const unsigned length = static_cast<unsigned char>(file[at + 3]);
		if (length < 4)
			return false;
		at += length;
	}
}

DetokeniseResult Detokenise(std::string_view file, Numbers numbers) {
	DetokeniseResult r;
	if (!IsTokenised(file)) {
		r.error = "Not a tokenised BBC BASIC program";
		return r;
	}
	struct Line { unsigned number; std::string_view tokens; std::string text; };
	std::vector<Line> lines;
	for (size_t at = 0; static_cast<unsigned char>(file[at + 1]) != 0xFF;) {
		// 0D, number high, number low, length, text (s/Basic:1569-1572)
		const unsigned number = (static_cast<unsigned char>(file[at + 1]) << 8) | static_cast<unsigned char>(file[at + 2]);
		const unsigned length = static_cast<unsigned char>(file[at + 3]);
		const std::string_view tokens = file.substr(at + 4, length - 4);
		lines.push_back({number, tokens, DetokeniseLine(tokens, &r.usesLineNumbers, &r.unlistable)});
		at += length;
	}
	for (const Line &line : lines) {
		std::string back = TokeniseLine(line.text, false);
		const size_t firstToken = back.find_first_not_of(' ');
		if (firstToken != std::string::npos && static_cast<unsigned char>(back[firstToken]) == TELSE)
			back[firstToken] = static_cast<char>(TELSE2);
		if (back != line.tokens)
			r.changedOnSave++;
	}
	r.numbered = numbers == Numbers::keep || (numbers == Numbers::automatic && r.usesLineNumbers);
	for (const Line &line : lines) {
		if (r.numbered)
			r.text += std::to_string(line.number);
		r.text += line.text;
		r.text.push_back('\n');
	}
	r.lines = lines.size();
	r.ok = true;
	return r;
}

TokeniseResult Tokenise(std::string_view text, bool numbered, unsigned start, unsigned step) {
	TokeniseResult r;
	struct Line { unsigned number; std::string tokens; };
	std::vector<Line> lines;
	bool first = true;
	unsigned last = 0;
	size_t textLine = 0;
	for (size_t at = 0; at < text.size();) {
		size_t end = at;
		while (end < text.size() && text[end] != '\n' && text[end] != '\r')
			end++;
		const std::string_view source = text.substr(at, end - at);
		at = end;
		if (at < text.size())
			at += (text[at] == '\r' && at + 1 < text.size() && text[at + 1] == '\n') ? 2 : 1;
		textLine++;

		std::string tokens = TokeniseLine(source, numbered);
		// Has it a number?  Spaces, then a constant (s/Lexical:18-22 SPTSTN).
		size_t lead = 0;
		while (lead < tokens.size() && tokens[lead] == ' ')
			lead++;
		unsigned number;
		if (numbered && lead + 3 < tokens.size() && static_cast<unsigned char>(tokens[lead]) == TCONST) {
			number = GetConstant(static_cast<unsigned char>(tokens[lead + 1]),
				static_cast<unsigned char>(tokens[lead + 2]), static_cast<unsigned char>(tokens[lead + 3]));
			tokens.erase(0, lead + 4);
		} else {
			number = first ? start : last + step;
		}
		if (number > maxLineNumber) {
			r.error = "Line number too big";
			r.errorLine = textLine;
			return r;
		}
		// Spaces at the end stay.  BASIC takes them off a line typed or
		// loaded as text (s/Basic:1550-1555 TRALSP), but programs saved by
		// other editors have them, and loading and saving a program must
		// not change it.
		// ELSE first on a line is its own token (s/Basic:1573-1581 INSLP1).
		const size_t firstToken = tokens.find_first_not_of(' ');
		if (firstToken != std::string::npos && static_cast<unsigned char>(tokens[firstToken]) == TELSE)
			tokens[firstToken] = static_cast<char>(TELSE2);
		if (tokens.size() + 4 > maxLineLength) {
			r.error = "Line too long";
			r.errorLine = textLine;
			return r;
		}
		// The lines stay in the order of the text, whatever their numbers:
		// programs made by other tools have every line numbered 0, and an
		// editor must not move or drop what it was given.  (BASIC itself,
		// s/Basic:1533-1541 INSRT, would sort them, let the later of two of
		// a number win, and drop a numbered line with nothing on it.)
		lines.push_back({number, std::move(tokens)});
		last = number;
		first = false;
	}
	for (const Line &line : lines) {
		r.file.push_back(13);
		r.file.push_back(static_cast<char>(line.number >> 8));
		r.file.push_back(static_cast<char>(line.number & 0xFF));
		r.file.push_back(static_cast<char>(line.tokens.size() + 4));
		r.file += line.tokens;
	}
	r.file.push_back(13);
	r.file.push_back(static_cast<char>(0xFF));
	r.lines = lines.size();
	r.ok = true;
	return r;
}

}
