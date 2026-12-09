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

// Our lexers into Lexilla's catalogue: see RiscOSLexers.h.

#include <string>
#include <string_view>

#include "ILexer.h"
#include "Lexilla.h"
#include "LexerModule.h"

#include "RiscOSLexers.h"

extern const Lexilla::LexerModule lmBBCBasic;
extern const Lexilla::LexerModule lmObey;

void RiscOSLexersRegister() {
	static bool done = false;
	if (done)
		return;
	done = true;
	AddStaticLexerModule(&lmBBCBasic);
	AddStaticLexerModule(&lmObey);
}
