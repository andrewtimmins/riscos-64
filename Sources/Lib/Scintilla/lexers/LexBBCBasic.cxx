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

// Lexer for BBC BASIC V/VI program text, as the detokeniser (BBCBasic.h)
// gives it and as people type it: "bbcbasic".
//
// Keywords are found exactly as BASIC finds them, with its own table
// (BBCBasicTokens.h, generated from the BASIC module's source) and its own
// rules (MatchKeyword, the state kept as MATCH keeps it): upper case only,
// abbreviations with a full stop, no space needed after most (TOTAL is TO
// and TAL), the left and right of a statement told apart.  So what is
// coloured as a keyword is what BASIC will take as one.
//
// Each line is lexed on its own.  The one thing carried from line to line
// is whether it is inside the assembler's [ ], in the line state.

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
#include "BBCBasic.h"

using namespace Lexilla;
using BBCBasic::IsWordChar;

namespace {

constexpr int stateInAssembler = 1;	// line state: the line ends inside [ ]

constexpr bool IsDigit(unsigned char c) noexcept { return c >= '0' && c <= '9'; }
constexpr bool IsHex(unsigned char c) noexcept {
	return IsDigit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}
constexpr bool IsSpace(unsigned char c) noexcept { return c == ' ' || c == '\t'; }
constexpr bool IsNameStart(unsigned char c) noexcept { return IsWordChar(c) && !IsDigit(c); }
constexpr char Lower(char c) noexcept { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

// The assembler's words.  These are the architecture's public instruction
// names (Arm ARM), sorted, not anybody's table.  ARM names are bases: the
// lexer takes a condition and the usual suffixes after them.
constexpr std::string_view armMnemonics[] = {
	"abs", "acs", "adc", "add", "adf", "adr", "and", "asl", "asn", "asr", "atn", "b", "bfc", "bfi", "bic", "bkpt",
	"bl", "blx", "bx", "bxj", "cdp", "cdp2", "clrex", "clz", "cmf", "cmfe", "cmn", "cmp", "cnf", "cnfe", "cos",
	"cps", "cpsid", "cpsie", "dbg", "dmb", "dsb", "dvf", "eor", "exp", "fdv", "fix", "flt", "fml", "frd", "isb",
	"ldc", "ldc2", "ldf", "ldm", "ldr", "ldrex", "lfm", "lgn", "log", "lsl", "lsr", "mcr", "mcr2", "mcrr", "mla",
	"mls", "mnf", "mov", "movt", "movw", "mrc", "mrc2", "mrrc", "mrs", "msr", "muf", "mul", "mvf", "mvn", "nop",
	"nrm", "orr", "pkhbt", "pkhtb", "pld", "pli", "pol", "pop", "pow", "push", "qadd", "qadd16", "qadd8",
	"qasx", "qdadd", "qdsub", "qsax", "qsub", "qsub16", "qsub8", "rbit", "rdf", "rev", "rev16", "revsh", "rfc",
	"rfe", "rfs", "rmf", "rnd", "ror", "rpw", "rrx", "rsb", "rsc", "rsf", "sadd16", "sadd8", "sasx", "sbc",
	"sbfx", "sdiv", "sel", "setend", "sev", "sfm", "shadd16", "shadd8", "shasx", "shsax", "shsub16", "shsub8",
	"sin", "smc", "smi", "smlabb", "smlabt", "smlad", "smlal", "smlald", "smlatb", "smlatt", "smlawb", "smlawt",
	"smlsd", "smlsld", "smmla", "smmls", "smmul", "smuad", "smulbb", "smulbt", "smull", "smultb", "smultt",
	"smulwb", "smulwt", "smusd", "sqt", "srs", "ssat", "ssat16", "ssax", "ssub16", "ssub8", "stc", "stc2", "stf",
	"stm", "str", "strex", "sub", "suf", "svc", "swi", "swp", "sxtab", "sxtab16", "sxtah", "sxtb", "sxtb16",
	"sxth", "tan", "teq", "tst", "uadd16", "uadd8", "uasx", "ubfx", "udf", "udiv", "uhadd16", "uhadd8", "uhasx",
	"uhsax", "uhsub16", "uhsub8", "umaal", "umlal", "umull", "uqadd16", "uqadd8", "uqasx", "uqsax", "uqsub16",
	"uqsub8", "urd", "usad8", "usada8", "usat", "usat16", "usax", "usub16", "usub8", "uxtab", "uxtab16", "uxtah",
	"uxtb", "uxtb16", "uxth", "vabs", "vadd", "vcmp", "vcmpe", "vcvt", "vcvtr", "vdiv", "vdup", "vfma", "vfms",
	"vfnma", "vfnms", "vldm", "vldmdb", "vldmia", "vldr", "vmla", "vmls", "vmov", "vmrs", "vmsr", "vmul", "vneg",
	"vnmla", "vnmls", "vnmul", "vpop", "vpush", "vsqrt", "vstm", "vstmdb", "vstmia", "vstr", "vsub", "wfc", "wfe",
	"wfi", "wfs", "yield",
};
constexpr std::string_view a64Mnemonics[] = {
	"adc", "adcs", "add", "adds", "adr", "adrp", "and", "ands", "asr", "b", "b.al", "b.cc", "b.cs", "b.eq", "b.ge",
	"b.gt", "b.hi", "b.hs", "b.le", "b.lo", "b.ls", "b.lt", "b.mi", "b.ne", "b.nv", "b.pl", "b.vc", "b.vs", "bfi",
	"bfm", "bfxil", "bic", "bics", "bl", "blr", "br", "brk", "cbnz", "cbz", "ccmn", "ccmp", "cinc", "cinv",
	"clrex", "cls", "clz", "cmn", "cmp", "cneg", "csel", "cset", "csetm", "csinc", "csinv", "csneg", "dmb",
	"dsb", "eon", "eor", "eret", "extr", "fabs", "fadd", "fccmp", "fcmp", "fcmpe", "fcsel", "fcvt", "fcvtzs",
	"fcvtzu", "fdiv", "fmadd", "fmax", "fmin", "fmov", "fmsub", "fmul", "fneg", "fnmadd", "fnmsub", "fnmul",
	"fsqrt", "fsub", "hlt", "hvc", "isb", "ldar", "ldaxr", "ldp", "ldpsw", "ldr", "ldrb", "ldrh", "ldrsb",
	"ldrsh", "ldrsw", "ldur", "ldurb", "ldurh", "ldursb", "ldursh", "ldursw", "ldxr", "lsl", "lsr", "madd",
	"mneg", "mov", "movk", "movn", "movz", "mrs", "msr", "msub", "mul", "mvn", "neg", "negs", "ngc", "ngcs",
	"nop", "orn", "orr", "prfm", "rbit", "ret", "rev", "rev16", "rev32", "ror", "sbc", "sbcs", "sbfiz", "sbfm",
	"sbfx", "scvtf", "sdiv", "smaddl", "smc", "smsubl", "smulh", "smull", "stlr", "stlxr", "stp", "str", "strb",
	"strh", "stur", "sturb", "sturh", "stxr", "sub", "subs", "svc", "sxtb", "sxth", "sxtw", "tbnz", "tbz", "tst",
	"ubfiz", "ubfm", "ubfx", "ucvtf", "udiv", "umaddl", "umsubl", "umulh", "umull", "uxtb", "uxth", "wfe", "wfi",
	"yield",
};
constexpr std::string_view asmDirectives[] = {
	"align", "dcb", "dcd", "dcfd", "dcfs", "dcq", "dcw", "equb", "equd", "equfd", "equfs", "equq", "equs", "equw", "opt",
};
constexpr std::string_view namedRegisters[] = {
	"apsr", "cpsr", "fp", "fpexc", "fpscr", "fpsid", "ip", "link", "lr", "pc", "sl", "sp", "spsr", "wsp", "wzr", "xzr",
};
constexpr std::string_view conditions[] = {
	"al", "cc", "cs", "eq", "ge", "gt", "hi", "hs", "le", "lo", "ls", "lt", "mi", "ne", "nv", "pl", "vc", "vs",
};
// In an operand: shifts, and AArch64's extends.
constexpr std::string_view shiftWords[] = {
	"asl", "asr", "lsl", "lsr", "ror", "rrx", "sxtb", "sxth", "sxtw", "sxtx", "uxtb", "uxth", "uxtw", "uxtx",
};
// After an ARM base, with or without a condition before or after: S, the
// load and store sizes, the stacking and block orders, FPA's precision and
// rounding letters.
constexpr std::string_view armSuffixes[] = {
	"b", "bt", "d", "da", "db", "dm", "dp", "dz", "e", "ea", "ed", "em", "ep", "ez", "fa", "fd", "h", "ia", "ib", "l",
	"m", "p", "s", "sb", "sh", "sm", "sp", "sz", "t", "z",
};

template <size_t N>
bool InSorted(const std::string_view (&list)[N], std::string_view word) noexcept {
	return std::binary_search(std::begin(list), std::end(list), word);
}

template <size_t N>
bool InWords(const WordList &given, const std::string_view (&builtIn)[N], const std::string &word) {
	return (given.Length() > 0) ? given.InList(word) : InSorted(builtIn, word);
}

bool IsArmTail(std::string_view tail) noexcept {
	if (tail.empty() || InSorted(armSuffixes, tail))
		return true;
	if (tail.size() >= 2 && InSorted(conditions, tail.substr(0, 2)) && (tail.size() == 2 || InSorted(armSuffixes, tail.substr(2))))
		return true;		// ADDEQS, LDREQB, STMNEFD
	return tail.size() > 2 && InSorted(conditions, tail.substr(tail.size() - 2)) &&
		InSorted(armSuffixes, tail.substr(0, tail.size() - 2));	// ADDSEQ, LDRBEQ
}

struct Words {
	const WordList &arm;
	const WordList &a64;
	const WordList &directives;
	const WordList &registers;
};

// word: lower case, and may have a full stop in it (b.eq, vadd.f32).
bool IsMnemonic(const Words &words, const std::string &word) {
	if (InWords(words.a64, a64Mnemonics, word))
		return true;
	const std::string name = word.substr(0, word.find('.'));	// VFP's .F32, .S16
	for (size_t base = name.size(); base >= 1; base--) {
		if (InWords(words.arm, armMnemonics, name.substr(0, base)) && IsArmTail(std::string_view(name).substr(base)))
			return true;
	}
	return false;
}

bool IsRegister(const Words &words, const std::string &word) {
	if (words.registers.Length() > 0)
		return words.registers.InList(word);
	if (InSorted(namedRegisters, word))
		return true;
	// R0-R15, X0-X30, W0-W30, V D S Q 0-31, F0-F7 (FPA), C and P 0-15 (coprocessors)
	if (word.size() < 2 || word.size() > 3 || !IsDigit(word[1]) || (word.size() == 3 && !IsDigit(word[2])))
		return false;
	const int n = std::atoi(word.c_str() + 1);
	switch (word[0]) {
	case 'r': case 'c': case 'p': return n <= 15;
	case 'x': case 'w': return n <= 30;
	case 'v': case 'd': case 's': case 'q': return n <= 31;
	case 'f': return n <= 7;
	default: return false;
	}
}

// One line: text without its line end, a style for each character, and
// whether it starts (and, on return, ends) inside the assembler.
void StyleLine(std::string_view text, std::vector<char> &styles, bool &inAsm, const Words &words) {
	const size_t n = text.size();
	styles.assign(n, SCE_BBCBASIC_DEFAULT);
	const auto at = [&](size_t i) -> unsigned char { return (i < n) ? static_cast<unsigned char>(text[i]) : 0; };
	const auto set = [&](size_t from, size_t to, int style) {
		std::fill(styles.begin() + from, styles.begin() + std::min(to, n), static_cast<char>(style));
	};
	size_t i = 0;
	while (IsSpace(at(i)))
		i++;
	if (IsDigit(at(i))) {			// the line's number
		const size_t start = i;
		while (IsDigit(at(i)))
			i++;
		set(start, i, SCE_BBCBASIC_LINENUMBER);
	}
	// MATCH's state (s/Lexical:139-153): left of a statement or right, and
	// whether a number here would be a line number.
	bool left = true;
	bool consta = false;
	bool asmStart = true;			// in the assembler: nothing of the statement yet but a label

	while (i < n) {
		const unsigned char c = at(i);
		if (IsSpace(c)) {
			i++;
			continue;
		}
		const size_t start = i;
		if (c == '"') {
			i++;
			while (i < n && text[i] != '"')
				i++;
			const bool closed = i < n;
			if (closed)
				i++;
			set(start, i, closed ? SCE_BBCBASIC_STRING : SCE_BBCBASIC_STRINGEOL);
			left = consta = asmStart = false;
			continue;
		}
		if (c == ':') {
			set(start, ++i, SCE_BBCBASIC_OPERATOR);
			left = true;
			consta = false;
			asmStart = true;
			continue;
		}
		if (inAsm) {
			if (c == ';' || c == '\\') {	// s/Assembler:44-47, 3784-3788: to the colon or the end
				while (i < n && text[i] != ':')
					i++;
				set(start, i, SCE_BBCBASIC_ASM_COMMENT);
				continue;
			}
			if (c == '.' && asmStart && IsNameStart(at(i + 1))) {	// s/Assembler:24-37
				i++;
				while (IsWordChar(at(i)))
					i++;
				if (at(i) == '%')
					i++;
				set(start, i, SCE_BBCBASIC_ASM_LABEL);
				continue;
			}
			if (c == ']' && asmStart) {	// s/Assembler:38-39: only where a statement starts
				set(start, ++i, SCE_BBCBASIC_OPERATOR);
				inAsm = false;
				left = false;
				continue;
			}
			if (IsNameStart(c)) {
				size_t end = i;
				while (IsWordChar(at(end)) || (at(end) == '.' && IsWordChar(at(end + 1))))
					end++;
				std::string word(text.substr(i, end - i));
				std::transform(word.begin(), word.end(), word.begin(), Lower);
				int style = -1;
				if (asmStart) {
					if (word == "rem") {
						while (end < n && text[end] != ':')
							end++;
						style = SCE_BBCBASIC_ASM_COMMENT;
					} else if (InWords(words.directives, asmDirectives, word)) {
						style = SCE_BBCBASIC_ASM_DIRECTIVE;
					} else if (IsMnemonic(words, word)) {
						style = SCE_BBCBASIC_ASM_MNEMONIC;
					}
				} else if (IsRegister(words, word)) {
					style = SCE_BBCBASIC_ASM_REGISTER;
				} else if (InSorted(shiftWords, word)) {
					style = SCE_BBCBASIC_ASM_MNEMONIC;
				}
				if (style >= 0) {
					set(start, end, style);
					i = end;
					asmStart = false;
					left = false;
					continue;
				}
			}
			asmStart = false;
			left = false;		// no * commands and no line numbers in here
		}
		if (c == '&' && IsHex(at(i + 1))) {
			i++;
			while (IsHex(at(i)))
				i++;
			set(start, i, SCE_BBCBASIC_HEXNUMBER);
			left = consta = false;
			continue;
		}
		if (c == '%' && (at(i + 1) == '0' || at(i + 1) == '1')) {
			i++;
			while (at(i) == '0' || at(i) == '1')
				i++;
			set(start, i, SCE_BBCBASIC_BINNUMBER);
			left = consta = false;
			continue;
		}
		if (c == '*' && left) {		// s/Lexical:189-193: the rest is the command's
			set(start, n, SCE_BBCBASIC_STARCOMMAND);
			return;
		}
		if (c == '[' && left && !inAsm) {
			set(start, ++i, SCE_BBCBASIC_OPERATOR);
			inAsm = true;
			asmStart = true;
			left = false;
			continue;
		}
		if (c == ',') {			// s/Lexical:187-188: changes nothing (GOSUB 10,20)
			set(start, ++i, SCE_BBCBASIC_OPERATOR);
			continue;
		}
		if (IsDigit(c) && consta) {	// s/Lexical:203-215
			while (IsDigit(at(i)))
				i++;
			set(start, i, SCE_BBCBASIC_LINENUMBER);
			left = false;
			continue;
		}
		if (IsDigit(c) || (c == '.' && IsDigit(at(i + 1)))) {
			while (IsDigit(at(i)))
				i++;
			if (at(i) == '.') {
				i++;
				while (IsDigit(at(i)))
					i++;
			}
			if (at(i) == 'E' && (IsDigit(at(i + 1)) || ((at(i + 1) == '+' || at(i + 1) == '-') && IsDigit(at(i + 2))))) {
				i += 2;
				while (IsDigit(at(i)))
					i++;
			}
			set(start, i, SCE_BBCBASIC_NUMBER);
			left = consta = false;
			continue;
		}
		if (c >= 'A' && c <= 'W') {
			const BBCBasic::KeywordMatch m = BBCBasic::MatchKeyword(text, i);
			if (m.keyword) {
				const unsigned char token = m.keyword->token;
				unsigned job = m.keyword->job;
				const bool twoByte = job & 8;
				i += m.length;
				if (!twoByte && token == BBCBasic::TREM) {
					set(start, n, SCE_BBCBASIC_COMMENT);
					return;
				}
				// hdr/Tokens:40-94: &8F to &C5 are the functions and the
				// pseudo-variables; FN, TO and NOT sit among them.
				const bool function = twoByte ? ((job & 4) != 0) :
					(token >= BBCBasic::TPTR && token <= BBCBasic::TEOF &&
					token != BBCBasic::TFN && token != BBCBasic::TTO && token != BBCBasic::TNOT);
				set(start, i, function ? SCE_BBCBASIC_FUNCTION : SCE_BBCBASIC_KEYWORD);
				if (!twoByte && (token == BBCBasic::TFN || token == BBCBasic::TPROC)) {
					const size_t name = i;
					while (IsWordChar(at(i)))
						i++;
					set(name, i, SCE_BBCBASIC_PROCFN);
				}
				if (!twoByte && token == BBCBasic::TDATA) {
					set(i, n, SCE_BBCBASIC_DATA);
					return;
				}
				// s/Lexical:285-287, 311-343
				if (!left && !twoByte && token == BBCBasic::TTRACE)
					job &= ~16u;
				if (twoByte && (job & 4))
					job &= ~4u;
				if (job & 2)
					left = consta = false;
				if (job & 4) {
					left = true;
					consta = false;
				}
				if (job & 16)
					consta = true;
				continue;
			}
		}
		if (IsNameStart(c) || (c == '@' && (at(i + 1) == '%' || IsNameStart(at(i + 1))))) {
			i++;
			while (IsWordChar(at(i)))
				i++;
			if (at(i) == '%' || at(i) == '$' || at(i) == '#')
				i++;
			set(start, i, SCE_BBCBASIC_IDENTIFIER);
			left = consta = false;
			continue;
		}
		i++;
		if (c > ' ' && c < 0x7F)
			set(start, i, SCE_BBCBASIC_OPERATOR);
		left = consta = false;
	}
}

void ColouriseBBCBasicDoc(Sci_PositionU startPos, Sci_Position length, int, WordList *keywordlists[], Accessor &styler) {
	const Words words{*keywordlists[0], *keywordlists[1], *keywordlists[2], *keywordlists[3]};
	const Sci_Position endPos = static_cast<Sci_Position>(startPos) + length;
	Sci_Position line = styler.GetLine(startPos);
	Sci_Position startOfLine = styler.LineStart(line);
	styler.StartAt(startOfLine);
	styler.StartSegment(startOfLine);
	bool inAsm = line > 0 && (styler.GetLineState(line - 1) & stateInAssembler);
	std::string text;
	std::vector<char> styles;
	while (startOfLine < endPos) {
		const Sci_Position endLine = styler.LineStart(line + 1);
		styler.GetRange(startOfLine, endLine, text);
		size_t used = text.size();
		while (used > 0 && (text[used - 1] == '\n' || text[used - 1] == '\r'))
			used--;
		StyleLine(std::string_view(text).substr(0, used), styles, inAsm, words);
		styles.resize(text.size(), SCE_BBCBASIC_DEFAULT);
		for (size_t i = 1; i <= styles.size(); i++) {
			if (i == styles.size() || styles[i] != styles[i - 1])
				styler.ColourTo(startOfLine + static_cast<Sci_Position>(i) - 1, styles[i - 1]);
		}
		styler.SetLineState(line, inAsm ? stateInAssembler : 0);
		line++;
		startOfLine = endLine;
	}
}

// Folding.  A DEF line heads its procedure, which runs to the line before
// the next DEF; inside, FOR, REPEAT, WHILE, CASE and a THEN that ends its
// line open a level, NEXT, UNTIL, ENDWHILE, ENDCASE and ENDIF close one.
void FoldBBCBasicDoc(Sci_PositionU startPos, Sci_Position length, int, WordList *[], Accessor &styler) {
	const Sci_Position endPos = static_cast<Sci_Position>(startPos) + length;
	Sci_Position line = styler.GetLine(startPos);
	int level = SC_FOLDLEVELBASE;
	if (line > 0)
		level = styler.LevelAt(line - 1) >> 16;
	std::string text;
	for (Sci_Position startOfLine = styler.LineStart(line); startOfLine < endPos; line++) {
		const Sci_Position endLine = styler.LineStart(line + 1);
		styler.GetRange(startOfLine, endLine, text);
		int next = level;
		int lowest = level;
		bool def = false;
		bool blank = true;
		bool thenLast = false;
		for (size_t i = 0; i < text.size();) {
			const unsigned char c = static_cast<unsigned char>(text[i]);
			if (IsSpace(c) || c == '\r' || c == '\n') {
				i++;
				continue;
			}
			const int style = styler.StyleIndexAt(startOfLine + static_cast<Sci_Position>(i));
			if (style != SCE_BBCBASIC_LINENUMBER || !blank)
				blank = false;
			thenLast = false;
			if (style != SCE_BBCBASIC_KEYWORD) {
				i++;
				continue;
			}
			const BBCBasic::KeywordMatch m = BBCBasic::MatchKeyword(text, i);
			if (!m.keyword) {
				i++;
				continue;
			}
			i += m.length;
			const std::string_view word = m.keyword->text;
			if (word == "DEF") {
				def = true;
			} else if (word == "FOR" || word == "REPEAT" || word == "WHILE" || word == "CASE") {
				next++;
			} else if (word == "NEXT" || word == "UNTIL" || word == "ENDWHILE" || word == "ENDCASE" || word == "ENDIF") {
				next--;
				lowest = std::min(lowest, next);
			} else if (word == "THEN") {
				thenLast = true;
			}
		}
		if (thenLast)
			next++;
		int flags = 0;
		int current = std::max(lowest, static_cast<int>(SC_FOLDLEVELBASE));
		next = std::max(next, static_cast<int>(SC_FOLDLEVELBASE));
		if (def) {
			current = SC_FOLDLEVELBASE;
			next = SC_FOLDLEVELBASE + 1;
		}
		if (next > current)
			flags |= SC_FOLDLEVELHEADERFLAG;
		if (blank)
			flags |= SC_FOLDLEVELWHITEFLAG;
		styler.SetLevel(line, current | flags | (next << 16));
		level = next;
		startOfLine = endLine;
	}
}

const char *const bbcBasicWordLists[] = {
	"ARM mnemonics (bases)",
	"AArch64 mnemonics",
	"Assembler directives",
	"Registers",
	nullptr,
};

}

extern const LexerModule lmBBCBasic(SCLEX_BBCBASIC, ColouriseBBCBasicDoc, "bbcbasic", FoldBBCBasicDoc, bbcBasicWordLists);
