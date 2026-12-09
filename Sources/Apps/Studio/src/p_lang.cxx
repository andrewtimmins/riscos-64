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

/* p_lang.cxx: BBC BASIC and Obey, from Sources.Lib.Scintilla.lexers
 * (Doc.Plans.DevTools 2.3, 10.6 "Languages").  The lexers join Lexilla's
 * catalogue, so they are named as Lexilla's own are.  A BASIC program is
 * tokenised on the disc (type &FFB) and text in the editor: detokenised
 * when it is opened and tokenised when it is saved; a BASIC program kept
 * as text (a "bas" directory or extension, any other type) is left as
 * text both ways. */

#include "../parts/tabkind.h"
#include "BBCBasic.h"
#include "RiscOSLexers.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

char *Block(const std::string &s, size_t *length) {
	char *out = static_cast<char *>(malloc(s.size() + 1));
	if (out == nullptr)
		return nullptr;
	memcpy(out, s.data(), s.size());
	out[s.size()] = 0;
	*length = s.size();
	return out;
}

char *BasicToText(const char *file, size_t length, size_t *textLength) {
	const std::string_view in(file, length);
	if (!BBCBasic::IsTokenised(in))
		return Block(std::string(in), textLength);
	const BBCBasic::DetokeniseResult r = BBCBasic::Detokenise(in);
	if (!r.ok) {
		studio_status(("BASIC: " + r.error + "; shown as it is on the disc").c_str());
		return Block(std::string(in), textLength);
	}
	if (r.changedOnSave != 0) {
		/* crunched, or not BASIC's own tokeniser: said before the first
		 * save, since the bytes will not be the same again */
		char text[160];
		snprintf(text, sizeof text, "BASIC: %lu line%s will be tokenised differently when this is saved (it lists the same)",
			 static_cast<unsigned long>(r.changedOnSave), r.changedOnSave == 1 ? "" : "s");
		studio_status(text);
	} else if (r.unlistable != 0)
		studio_status("BASIC: this program has tokens that cannot be listed");
	return Block(r.text, textLength);
}

/* Numbered if the first line that says anything starts with a number, as
 * Detokenise leaves them when the program uses line numbers. */
char *BasicFromText(const char *text, size_t length, size_t *fileLength) {
	const std::string_view in(text, length);
	size_t at = 0;
	while (at < in.size() && (in[at] == ' ' || in[at] == '\n' || in[at] == '\r'))
		at++;
	const bool numbered = at < in.size() && in[at] >= '0' && in[at] <= '9';
	const BBCBasic::TokeniseResult r = BBCBasic::Tokenise(in, numbered);
	if (!r.ok) {
		char why[200];
		snprintf(why, sizeof why, "BASIC: line %lu: %s", static_cast<unsigned long>(r.errorLine), r.error.c_str());
		studio_status(why);
		return nullptr;
	}
	return Block(r.file, fileLength);
}

const studio_language basic = {
	"BBC BASIC", "bbcbasic", nullptr, "bas bbc basic", "", 0xFFB, { nullptr, nullptr, nullptr },
	"1=label 2=comment 3=keyword 4=type 5=string 6=error 7=number 8=number 9=number 10=operator 11=identifier "
	"12=swi 13=preprocessor 14=string 15=keyword 16=preprocessor 17=type 18=label 19=comment",
	"REM ", BasicToText, BasicFromText
};

const studio_language obey = {
	"Obey", "obey", nullptr, "obey", "!Run !Boot", 0xFEB, { nullptr, nullptr, nullptr },
	"1=comment 2=identifier 3=keyword 4=swi 5=preprocessor 6=string 7=number 8=operator 9=type 10=label", "| ",
	nullptr, nullptr
};

/* Command files (&FFE) are Obey's language with another type. */
const studio_language command = {
	"Command", "obey", nullptr, "", "", 0xFFE, { nullptr, nullptr, nullptr },
	"1=comment 2=identifier 3=keyword 4=swi 5=preprocessor 6=string 7=number 8=operator 9=type 10=label", "| ",
	nullptr, nullptr
};

}

extern "C" void studio_part_lang_init(void) {
	RiscOSLexersRegister();
	studio_language_register(&command);
	studio_language_register(&obey);
	studio_language_register(&basic);
}
