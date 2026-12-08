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

// Lexilla's own TestLexers (upstream/lexilla/test), unchanged, with our
// lexers in the catalogue: the makefile compiles TestLexers.cxx with its
// main renamed and this calls it.  Run from upstream/lexilla/test (it looks
// for Lexilla's directory from where it stands) with our examples
// directory as the argument.

#include "RiscOSLexers.h"

int TestLexersMain(int argc, char **argv);

int main(int argc, char **argv) {
	RiscOSLexersRegister();
	return TestLexersMain(argc, argv);
}
