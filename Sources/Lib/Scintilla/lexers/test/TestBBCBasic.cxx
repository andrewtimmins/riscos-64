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

// Host tests for the BBC BASIC tokeniser and detokeniser (BBCBasic.h).
//
//   TestBBCBasic                    the built-in checks
//   TestBBCBasic <file or dir>...   and a round trip of every tokenised
//                                   program found: detokenise, tokenise,
//                                   compare with the file byte for byte
//
// The round trip is the real test (memory: "Test against the original's
// files"): the files were tokenised by BASIC itself, so our tokeniser
// agreeing with them proves more than agreeing with our detokeniser.

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "BBCBasic.h"

using namespace BBCBasic;
using namespace std::string_literals;

namespace {

int failures = 0;
int checks = 0;

std::string Hex(std::string_view s) {
	std::string out;
	char buf[4];
	for (const char c : s) {
		std::snprintf(buf, sizeof buf, "%02X ", static_cast<unsigned char>(c));
		out += buf;
	}
	return out;
}

void Check(bool ok, const std::string &what) {
	checks++;
	if (!ok) {
		failures++;
		std::cout << "FAIL " << what << "\n";
	}
}

void CheckLine(std::string_view text, const std::string &expected, bool lineNumber = false) {
	const std::string got = TokeniseLine(text, lineNumber);
	checks++;
	if (got != expected) {
		failures++;
		std::cout << "FAIL tokenise \"" << text << "\"\n  got  " << Hex(got) << "\n  want " << Hex(expected) << "\n";
	}
	// and back, where the text is in the form LIST gives (no abbreviations)
	if (text.find('.') == std::string_view::npos && text.find("COLOR") == std::string_view::npos) {
		const std::string back = DetokeniseLine(lineNumber ? std::string_view(got).substr(4) : std::string_view(got));
		const std::string_view want = lineNumber ? text.substr(text.find_first_not_of("0123456789")) : text;
		checks++;
		if (back != want) {
			failures++;
			std::cout << "FAIL detokenise of \"" << text << "\" gave \"" << back << "\"\n";
		}
	}
}

void BuiltIn() {
	// Values as hdr/Tokens gives them, by way of BBCBasicTokens.h.
	CheckLine("PRINT \"Hello\"", "\xF1 \"Hello\"");
	CheckLine("REM PRINT stays", "\xF4 PRINT stays");
	CheckLine("SYS \"OS_Write0\",a$", "\xC8\x99 \"OS_Write0\",a$");
	CheckLine("PRINT SUM(a())", "\xF1 \xC6\x8E(a())");
	CheckLine("IF A%=1 THEN PRINT \"IF\" ELSE END", "\xE7 A%=1 \x8C \xF1 \"IF\" \x8B \xE0");
	CheckLine("PROCdraw_FOR(1):ENDPROC", "\xF2""draw_FOR(1):\xE1");
	CheckLine("DEF FNmax(a,b)=a", "\xDD \xA4max(a,b)=a");
	CheckLine("DATA PRINT,FOR", "\xDC PRINT,FOR");
	CheckLine("*FX 15 PRINT", "*FX 15 PRINT");
	CheckLine("A=2*PI", "A=2*\xAF");
	CheckLine("x=&FOR", "x=&F\x84");			// &F is the number, then OR
	CheckLine("x=&ffEOR 1", "x=&ffE\x84 1");		// E is a hex digit: &ffE OR 1
	CheckLine("x=&ff EOR 1", "x=&ff \x82 1");
	CheckLine("TOTAL=1", "\xB8TAL=1");			// TO has no "word follows" bit
	CheckLine("total%=TRUE", "total%=\xB9");
	CheckLine("TRUEtype=1", "TRUEtype=1");			// TRUE has it
	CheckLine("A$=LEFT$(B$,1)+MID$(B$,2)", "A$=\xC0""B$,1)+\xC1""B$,2)");
	CheckLine("x=INSTR(a$,b$)", "x=\xA7""a$,b$)");
	// polymorphics: statement on the left, function on the right (s/Lexical:322-326)
	CheckLine("TIME=TIME+1", "\xD1=\x91+1");
	CheckLine("PTR#f=EXT#f", "\xCF#f=\xA2#f");
	CheckLine("HIMEM=LOMEM", "\xD3=\x92");
	// abbreviations (s/Lexical:277-278)
	CheckLine("P.\"x\"", "\xF1\"x\"");
	CheckLine("E.", "\xE1");				// first E in the table is ENDPROC
	// line number constants (s/Lexical:105-118)
	CheckLine("GOTO 100", "\xE5 \x8D\x44\x64\x40");
	CheckLine("ON x GOSUB 10,20 ELSE 30", "\xEE x \xE4 \x8D\x54\x4A\x40,\x8D\x54\x54\x40 \x8B \x8D\x54\x5E\x40");
	CheckLine("IF x THEN 65279", "\xE7 x \x8C \x8D\x68\x7F\x7E");
	CheckLine("GOTO 65280", "\xE5 65280");		// too big to be one
	CheckLine("GOTO x+10", "\xE5 x+10");
	CheckLine("RESTORE 500:x=500", "\xF7 \x8D\x64\x74\x41:x=500");
	CheckLine("10 PRINT 10", "\x8D\x54\x4A\x40 \xF1 10", true);
	CheckLine("10 PRINT 10", "10 \xF1 10", false);
	CheckLine("TRACE 10", "\xFC \x8D\x54\x4A\x40");
	CheckLine("x=TRACE 10", "x=\xFC 10");			// s/Lexical:285-287
	// Tests/Match/TokVDUP in the BASIC source: only "VDUP." is the opcode
	CheckLine("[VDUP.S16 D5,D0[1]", "[\xEFP.S16 D5,D0[1]");
	CheckLine("[VDU P.S16", "[\xEF \xF1S16");
	CheckLine("[VD.P.S16", "[\xEF\xF1S16");
	CheckLine("LIST 10,20", "\xC7\x94 \x8D\x54\x4A\x40,\x8D\x54\x54\x40");

	// every line number there is, there and back
	bool all = true;
	for (unsigned n = 0; n <= 65279 && all; n++) {
		const std::string text = "GOTO " + std::to_string(n);
		const std::string tokens = TokeniseLine(text, false);
		bool uses = false;
		all = tokens.size() == 6 && static_cast<unsigned char>(tokens[2]) == 0x8D &&
			DetokeniseLine(tokens, &uses) == text && uses;
		for (int k = 3; k < 6 && all; k++)	// the bytes are printable: 40-7F
			all = (tokens[k] & 0xC0) == 0x40;
	}
	Check(all, "line number constants 0..65279 round trip");

	// every keyword tokenises to its value and lists as RTABLE has it
	for (const Keyword &kw : keywords) {
		const std::string text = std::string(kw.text) + ((kw.job & 128) ? "" : " ");
		const std::string tokens = TokeniseLine(text, false);
		const std::string back = DetokeniseLine(tokens);
		const bool us = text == "COLOR ";	// lists as COLOUR
		Check(static_cast<unsigned char>(tokens[0]) >= 0x7F && (us ? back == "COLOUR " : back == text),
			"keyword "s + kw.text + " gave " + Hex(tokens) + "and back \"" + back + "\"");
	}

	// whole programs
	const std::string program = "10 REM > Test\n20 FOR I%=1 TO 10\n30   PRINT I%\n40 NEXT\n50 GOTO 20\n";
	const TokeniseResult t = Tokenise(program, true);
	Check(t.ok && t.lines == 5 && IsTokenised(t.file), "program tokenises");
	Check(t.file.substr(0, 14) == "\x0D\x00\x0A\x0D \xF4 > Test\x0D"s.substr(0, 14), "line layout: " + Hex(t.file.substr(0, 14)));
	DetokeniseResult d = Detokenise(t.file, Numbers::automatic);
	Check(d.ok && d.numbered && d.usesLineNumbers && d.text == program, "numbers kept when GOTO uses them: " + d.text);
	const std::string plain = "REM > Test\nPRINT \"1\"\n\n  END\n";
	const TokeniseResult t2 = Tokenise(plain, false);
	d = Detokenise(t2.file, Numbers::automatic);
	Check(t2.ok && d.ok && !d.numbered && d.text == plain, "numbers stripped when nothing uses them");
	d = Detokenise(t2.file, Numbers::keep);
	Check(d.text == "10REM > Test\n20PRINT \"1\"\n30\n40  END\n", "numbers added 10 by 10: " + d.text);
	Check(Tokenise(d.text, true).file == t2.file, "and read back");
	Check(Tokenise("20 B\r\n10 A\r20 C", true).file == "\x0D\x00\x14\x06 B\x0D\x00\x0A\x06 A\x0D\x00\x14\x06 C\x0D\xFF"s, "lines stay in text order; CRLF and CR");
	Check(Tokenise("PRINT 1  ", false).file == "\x0D\x00\x0A\x09\xF1 1  \x0D\xFF"s, "spaces at the end stay");
	Check(Detokenise("\x0D\x00\x0A\x08\xE7""a\x8C\xE0\x0D\xFF"s).changedOnSave == 1 && Detokenise(t.file).changedOnSave == 0, "a crunched line is counted");
	Check(Tokenise("  ELSE x=1 ELSE", false).file == "\x0D\x00\x0A\x0D  \xCC x=1 \x8B\x0D\xFF"s, "ELSE first on a line is &CC");
	Check(!Tokenise("REM " + std::string(260, 'x'), false).ok, "line too long refused");
	Check(Tokenise("REM " + std::string(249, 'x'), false).ok, "251 bytes of line is the most");
	Check(!Tokenise("REM " + std::string(250, 'x'), false).ok, "252 is too many");
	Check(!Tokenise("65279 A\nB\n", true).ok, "line number past 65279 refused");
	Check(!IsTokenised("PRINT 1\n") && !Detokenise("PRINT 1\n").ok, "text is not a tokenised program");
	Check(IsTokenised("\x0D\xFF"s) && Detokenise("\x0D\xFF"s).text.empty(), "the empty program");
	Check(!IsTokenised("\x0D\x00\x0A\x03\x0D\xFF"s), "a length under 4 is not a program");
	Check(!IsTokenised("\x0D\x00\x0A\x08\xF1"s), "a cut off program is not a program");
	size_t bad = 0;
	Check(DetokeniseLine("\xC8\x01", nullptr, &bad) == "\xC8\x01" && bad == 1, "a second byte BASIC has not is kept and counted");
}

// A program there and back.  The same bytes is the aim.  Where they differ
// (a crunched program, a tokeniser that was not BASIC's: see changedOnSave)
// the two must still list the same, or it is our fault.
struct Corpus { int tried = 0, same = 0, listSame = 0, wrong = 0, numbered = 0; size_t lines = 0; };

void RoundTrip(const std::filesystem::path &path, Corpus &c) {
	std::ifstream in(path, std::ios::binary);
	std::ostringstream ss;
	ss << in.rdbuf();
	std::string file = ss.str();
	if (!IsTokenised(file))
		return;
	c.tried++;
	// what follows the 0D FF is not program
	size_t at = 0;
	while (static_cast<unsigned char>(file[at + 1]) != 0xFF)
		at += static_cast<unsigned char>(file[at + 3]);
	file.resize(at + 2);
	const DetokeniseResult d = Detokenise(file, Numbers::keep);
	const TokeniseResult t = Tokenise(d.text, true);
	c.lines += d.lines;
	c.numbered += d.usesLineNumbers;
	if (d.ok && t.ok && t.file == file && d.changedOnSave == 0) {
		c.same++;
		// and without numbers: the same lines, numbered afresh
		const DetokeniseResult plain = Detokenise(file, Numbers::strip);
		const TokeniseResult again = Tokenise(plain.text, false);
		if (!again.ok || Detokenise(again.file, Numbers::strip).text != plain.text) {
			c.wrong++;
			std::cout << "FAIL without numbers " << path.string() << "\n";
		}
		return;
	}
	const DetokeniseResult d2 = t.ok ? Detokenise(t.file, Numbers::keep) : DetokeniseResult{};
	if (t.ok && d2.ok && d2.text == d.text && d.changedOnSave != 0) {
		c.listSame++;
		return;
	}
	c.wrong++;
	std::cout << "FAIL round trip " << path.string() << ": " << (t.ok ? "differs" : t.error + " at text line " + std::to_string(t.errorLine)) << "\n";
}

}

int main(int argc, char **argv) {
	BuiltIn();
	std::cout << checks << " built-in checks, " << failures << " failed\n";
	Corpus c;
	for (int i = 1; i < argc; i++) {
		const std::filesystem::path arg = argv[i];
		std::error_code ec;
		if (std::filesystem::is_directory(arg, ec)) {
			std::vector<std::filesystem::path> found;
			for (auto it = std::filesystem::recursive_directory_iterator(arg, std::filesystem::directory_options::skip_permission_denied, ec);
				it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
				const std::string name = it->path().filename().string();
				if (it->is_regular_file(ec) && name.size() > 4 && name.compare(name.size() - 4, 4, ",ffb") == 0 && name[0] != '.')
					found.push_back(it->path());
			}
			for (const std::filesystem::path &path : found)
				RoundTrip(path, c);
		} else {
			RoundTrip(arg, c);
		}
	}
	if (argc > 1)
		std::cout << c.tried << " tokenised programs (" << c.lines << " lines, " << c.numbered << " using line numbers): "
			<< c.same << " byte for byte, " << c.listSame << " list the same, " << c.wrong << " wrong\n";
	return (failures || c.wrong) ? 1 : 0;
}
