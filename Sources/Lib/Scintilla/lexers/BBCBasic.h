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

// BBC BASIC program files (file type &FFB): the tokeniser, the detokeniser
// and the keyword matcher the lexer shares with them.  Plain C++, no
// Scintilla: !Studio calls Detokenise on load and Tokenise on save
// (Doc.Plans.DevTools 2.3).
//
// Everything here follows the BASIC module's own source, in the 32-bit tree
// at Sources/Programmer/BASIC (Apache-2.0): s/Lexical MATCH for text to
// tokens, s/Command LISTLINE for tokens to text, s/Basic INSRT for the line
// layout, hdr/Tokens for the values (BBCBasicTokens.h, generated).
//
// Bytes in, bytes out: a program's characters are RISC OS Latin-1 and are
// not touched.  A caller that edits in UTF-8 converts on its own side.

#ifndef BBCBASIC_H
#define BBCBASIC_H

#include <cstddef>
#include <string>
#include <string_view>

#include "BBCBasicTokens.h"

namespace BBCBasic {

// A word character as BASIC has it: A-Z a-z 0-9 _ and ` (s/Lexical:88 WORDCQ).
constexpr bool IsWordChar(unsigned char c) noexcept {
	return (c >= '_' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

struct KeywordMatch {
	const Keyword *keyword = nullptr;	// null: no keyword starts here
	size_t length = 0;			// characters of text it takes, a closing '.' included
	bool abbreviated = false;
};

// Does a keyword start at text[pos]?  The table search of MATCH
// (s/Lexical:261-310): entries in table order, a '.' abbreviates, and an
// entry whose action has bit 0 fails when a word character follows.
KeywordMatch MatchKeyword(std::string_view text, size_t pos) noexcept;

// True when the file is in internal (tokenised) form, by the test BASIC
// itself makes on loading (s/Command:229-238 LOADFILEINCORE).
bool IsTokenised(std::string_view file) noexcept;

enum class Numbers {
	keep,		// every line starts with its number
	strip,		// no numbers in the text
	automatic,	// strip unless the program refers to line numbers (GOTO 100)
};

struct DetokeniseResult {
	bool ok = false;
	std::string error;		// when !ok
	std::string text;		// one line per program line, LF ended
	bool numbered = false;		// the text's lines start with their numbers
	bool usesLineNumbers = false;	// some line holds a line number constant
	size_t lines = 0;
	size_t unlistable = 0;		// bytes LIST would show as " unlistable token "
	// Lines whose text does not tokenise back to the same bytes: a crunched
	// program (IFa%THEN lists as it is and reads back as a name), or one
	// from a tokeniser that is not BASIC's.  They list the same after a
	// save; the bytes differ.  For a warning before the first save.
	size_t changedOnSave = 0;
};

DetokeniseResult Detokenise(std::string_view file, Numbers numbers = Numbers::automatic);

struct TokeniseResult {
	bool ok = false;
	std::string error;		// when !ok
	size_t errorLine = 0;		// the text line (from 1) at fault
	std::string file;		// the program, 0D FF ended
	size_t lines = 0;
};

// numbered: the text's lines start with their numbers (a line without one
// takes the last number plus step).  Not numbered: every line is given a
// number, from start by step, and a leading number is part of the line.
// Lines end LF, CR or CRLF, and stay in the order of the text.  Spaces at
// the end of a line are kept (BASIC drops them; see the .cxx).
TokeniseResult Tokenise(std::string_view text, bool numbered, unsigned start = 10, unsigned step = 10);

// One line of text to its tokens (no line header, no closing CR): MATCH.
// lineNumber: a number at the start becomes a line number constant, as
// when the line is typed at the prompt.
std::string TokeniseLine(std::string_view line, bool lineNumber);

// One line's tokens to text: LISTLINE with LISTO 0.
std::string DetokeniseLine(std::string_view tokens, bool *usesLineNumbers = nullptr, size_t *unlistable = nullptr);

}

#endif
