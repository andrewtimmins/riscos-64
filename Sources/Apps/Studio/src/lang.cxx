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

/* lang.cxx: the languages (Doc.Plans.DevTools 10.6, "Languages at first
 * release").  A file is the language its extension says ("main/c",
 * "main.c" on a foreign disc), or the directory it is in ("c.main", the
 * RISC OS way), or its whole leaf name (Makefile), or its file type.
 * BBC BASIC, Obey and ObjAsm come as parts (parts/tabkind.h,
 * studio_language): their lexers are not Lexilla's.  Every other Lexilla
 * lexer colours through the tags it gives its own styles. */

#include "studio.h"

namespace {

const char cKeywords[] =
	"alignas alignof auto break case const constexpr continue default do else enum extern for goto if "
	"inline register restrict return sizeof static static_assert struct switch thread_local typedef "
	"typeof union volatile while _Alignas _Alignof _Atomic _Generic _Noreturn _Static_assert "
	"_Thread_local true false nullptr NULL";
const char cTypes[] =
	"bool char double float int long short signed unsigned void size_t ssize_t ptrdiff_t intptr_t "
	"uintptr_t int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t wchar_t FILE va_list "
	"_Bool _Complex _kernel_oserror _kernel_swi_regs";
const char cppKeywords[] =
	"alignas alignof and and_eq asm auto bitand bitor break case catch class compl concept const "
	"consteval constexpr constinit const_cast continue co_await co_return co_yield decltype default "
	"delete do dynamic_cast else enum explicit export extern false final for friend goto if inline "
	"mutable namespace new noexcept not not_eq nullptr operator or or_eq override private protected "
	"public register reinterpret_cast requires return sizeof static static_assert static_cast struct "
	"switch template this thread_local throw true try typedef typeid typename union using virtual "
	"volatile while xor xor_eq NULL";
const char pyKeywords[] =
	"False None True and as assert async await break class continue def del elif else except finally "
	"for from global if import in is lambda nonlocal not or pass raise return try while with yield "
	"match case";
const char shKeywords[] =
	"if then else elif fi case esac for while until do done in function select time return exit break "
	"continue local export readonly declare unset shift echo printf read cd test source alias set";
const char luaKeywords[] =
	"and break do else elseif end false for function goto if in local nil not or repeat return then "
	"true until while";
const char jsKeywords[] =
	"async await break case catch class const continue debugger default delete do else export extends "
	"false finally for function if import in instanceof let new null of return static super switch "
	"this throw true try typeof undefined var void while with yield";
const char makeKeywords[] = "";

}

std::vector<Language> languages = {
	{ "C", "cpp", "c h", "", -1, { cKeywords, cTypes, "" }, "19=swi", "//", 1 },
	{ "C++", "cpp", "cpp cxx cc c++ hpp hxx hh h++", "", -1, { cppKeywords, cTypes, "" }, "19=swi", "//", 1 },
	{ "Python", "python", "py", "", 0xA73, { pyKeywords, "", "" }, "", "#", 1 },
	{ "Shell", "bash", "sh bash", "", -1, { shKeywords, "", "" }, "", "#", 1 },
	{ "Makefile", "makefile", "mk mak", "Makefile makefile GNUmakefile", 0xFE1, { makeKeywords, "", "" },
	  "1=comment 2=preprocessor 3=type 4=operator 5=keyword 9=error", "#", 1 },
	{ "Lua", "lua", "lua", "", -1, { luaKeywords, "", "" },
	  "1=comment 2=comment 3=comment 4=number 5=keyword 6=string 7=string 8=string 9=preprocessor "
	  "10=operator 11=identifier 12=error 13=type 14=type 15=type 20=label", "--", 1 },
	{ "HTML", "hypertext", "html htm", "", 0xFAF, { "", "", "" }, "", "", 1 },
	{ "XML", "xml", "xml svg xsl", "", 0xF80, { "", "", "" }, "", "", 1 },
	{ "CSS", "css", "css", "", 0xF79, { "", "", "" },
	  "1=keyword 2=type 3=type 5=operator 6=identifier 8=string 9=comment 10=type 11=preprocessor "
	  "12=preprocessor 13=string 14=string 16=type", "", 1 },
	{ "JavaScript", "cpp", "js mjs ts", "", 0xF81, { jsKeywords, "", "" }, "", "//", 1 },
	{ "JSON", "json", "json", "", -1, { "true false null", "", "" },
	  "1=number 2=string 3=error 4=keyword 5=string 6=comment 7=comment 8=operator 9=string 11=type "
	  "12=type 13=error", "", 1 },
	{ "Markdown", "markdown", "md markdown", "", -1, { "", "", "" },
	  "2=keyword 3=keyword 4=type 5=type 6=keyword 7=keyword 8=keyword 9=keyword 10=keyword 11=keyword "
	  "13=operator 14=operator 15=comment 18=string 19=string 20=string 21=string", "", 1 },
	{ "Assembler", "asm", "s S asm", "", -1, { "", "", "" },
	  "1=comment 2=number 3=string 4=operator 5=identifier 6=keyword 7=keyword 8=type 9=preprocessor "
	  "10=preprocessor 11=comment 12=string 13=error 14=keyword 15=comment", "@", 1 },
	{ "Diff", "diff", "diff patch", "", -1, { "", "", "" },
	  "1=comment 2=keyword 3=type 4=label 5=error 6=string", "", 1 },
	{ "Text", "null", "txt", "", 0xFFF, { "", "", "" }, "", "", 1 },
};

namespace {

bool InList(const char *list, const std::string &word, bool anyCase) {
	const char *p = list;
	while (*p) {
		const char *q = p;
		while (*q && *q != ' ')
			q++;
		const size_t n = static_cast<size_t>(q - p);
		if (n == word.size()) {
			bool same = true;
			for (size_t i = 0; i < n && same; i++) {
				char a = p[i], b = word[i];
				if (anyCase) {
					if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + 32);
					if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + 32);
				}
				same = a == b;
			}
			if (same)
				return true;
		}
		p = *q ? q + 1 : q;
	}
	return false;
}

}

const Language *LanguageNamed(const std::string &name) {
	for (const Language &l : languages)
		if (name == l.name)
			return &l;
	return nullptr;
}

const Language *LanguageFor(const std::string &path, int filetype) {
	/* the leaf, and the directory it is in: after the last '.' (RISC OS)
	 * or '/' is not known here, since both are used as the separator and
	 * as the extension's mark; the leaf is what follows the last '.',
	 * unless that looks like an extension on a foreign name. */
	const size_t dot = path.rfind('.');
	const std::string leaf = dot == std::string::npos ? path : path.substr(dot + 1);
	std::string dir;
	if (dot != std::string::npos) {
		const size_t before = path.rfind('.', dot - 1);
		dir = path.substr(before == std::string::npos ? 0 : before + 1,
				  dot - (before == std::string::npos ? 0 : before + 1));
	}
	const size_t slash = leaf.rfind('/');
	const std::string ext = slash == std::string::npos ? std::string() : leaf.substr(slash + 1);
	for (const Language &l : languages)
		if (InList(l.leaves, leaf, false))
			return &l;
	if (!ext.empty())
		for (const Language &l : languages)
			if (InList(l.exts, ext, true))
				return &l;
	if (!dir.empty())
		for (const Language &l : languages)
			if (InList(l.exts, dir, true))
				return &l;
	if (filetype != 0xFFF && filetype >= 0)
		for (const Language &l : languages)
			if (l.filetype == filetype)
				return &l;
	return LanguageNamed("Text");
}

Tok TokOfTags(const char *tags) {
	if (tags == nullptr || *tags == 0)
		return T_DEFAULT;
	const std::string t = std::string(" ") + tags + " ";
	auto has = [&t](const char *w) { return t.find(std::string(" ") + w + " ") != std::string::npos; };
	if (has("error"))
		return T_ERROR;
	if (has("comment"))
		return T_COMMENT;
	if (has("preprocessor"))
		return T_PREPROC;
	if (has("keyword"))
		return T_KEYWORD;
	if (has("numeric"))
		return T_NUMBER;
	if (has("string") || has("literal") || has("regex"))
		return T_STRING;
	if (has("operator"))
		return T_OPERATOR;
	if (has("label"))
		return T_LABEL;
	if (has("tag") || has("attribute") || has("class"))
		return T_TYPE;
	if (has("identifier"))
		return T_IDENT;
	return T_DEFAULT;
}

Tok TokOfStyle(const Language *lang, int style, const char *tags) {
	if (lang != nullptr && lang->styles[0]) {
		char key[16];
		snprintf(key, sizeof key, " %d=", style);
		const std::string all = std::string(" ") + lang->styles + " ";
		const size_t at = all.find(key);
		if (at != std::string::npos) {
			const size_t a = at + strlen(key), b = all.find(' ', a);
			const std::string kind = all.substr(a, b - a);
			for (int i = 0; i < T_COUNT; i++)
				if (kind == tokNames[i])
					return static_cast<Tok>(i);
		}
	}
	/* "identifier" is what LexCPP calls its second keyword list too */
	if (lang != nullptr && strcmp(lang->lexer, "cpp") == 0 && style == SCE_C_WORD2)
		return T_TYPE;
	return TokOfTags(tags);
}
