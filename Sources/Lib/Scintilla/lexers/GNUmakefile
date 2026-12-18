# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# Our Lexilla lexers (BBC BASIC, Obey) and the BBC BASIC tokeniser, for
# !Studio (Doc.Plans.DevTools 2.3).  ReadMe has the files.
#
#   gmake           work/libriscoslexers.a, for the board (the SDK's C++)
#   gmake hosttest  on this computer: Lexilla's TestLexers over
#                   test/examples with our lexers in its catalogue, the
#                   tokeniser's checks, and a round trip of every tokenised
#                   program under $(CORPUS) (test/programs and, where it is
#                   there, the 32-bit RISC OS tree)
#   gmake tokens    BBCBasicTokens.h again from the BASIC module's source
#                   (RISCOS32=<the 32-bit tree>, default RiscOS beside
#                   this tree)

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

CXX      := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(dir $(realpath $(shell command -v $(CROSS)gcc 2>/dev/null)))$(CROSS)g++)
HOSTCXX  ?= g++
WORK     := work
OBJ      := $(WORK)/o
HOST     := $(WORK)/host
SCI      := ../upstream/scintilla
LEX      := ../upstream/lexilla
RISCOS32 ?= $(abspath ../../../../..)/RiscOS
CORPUS   ?= test/programs $(wildcard $(RISCOS32)/Sources) $(wildcard $(RISCOS32)/Library) $(wildcard $(RISCOS32)/Apps)

SRC      := BBCBasic.cxx LexBBCBasic.cxx LexObey.cxx RiscOSLexers.cxx
INC      := -I. -I$(LEX)/include -I$(LEX)/lexlib -I$(SCI)/include
CXXFLAGS := $(SDK_FLAGS) -std=c++20 -O2 -g -MMD -MP -DNDEBUG -Wall -Wextra -Werror
OBJS     := $(patsubst %.cxx,$(OBJ)/%.o,$(SRC))

.PHONY: all hosttest tokens clean
.SECONDARY:

all: $(WORK)/libriscoslexers.a

$(OBJ)/%.o: %.cxx $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INC) -c -o $@ $<

$(WORK)/libriscoslexers.a: $(OBJS)
	rm -f $@
	$(AR) rcs $@ $^

# --- on the host ----------------------------------------------------------------
HOSTFLAGS := -std=c++20 -O1 -Wall -Wextra -Werror
LEX_SRC   := $(LEX)/src/Lexilla.cxx $(wildcard $(LEX)/lexlib/*.cxx) $(wildcard $(LEX)/lexers/*.cxx)

$(HOST)/lexilla.a: $(LEX_SRC) $(LEX)/test/TestLexers.cxx $(LEX)/test/TestDocument.cxx $(LEX)/access/LexillaAccess.cxx
	@mkdir -p $(HOST)/o
	cd $(HOST)/o && $(HOSTCXX) -std=c++20 -O1 -DNDEBUG -DLEXILLA_STATIC $(addprefix -I../../../,$(LEX)/include $(LEX)/lexlib $(SCI)/include $(LEX)/access $(LEX)/test) \
		-c $(addprefix ../../../,$(LEX_SRC) $(LEX)/test/TestDocument.cxx $(LEX)/access/LexillaAccess.cxx) && \
		$(HOSTCXX) -std=c++20 -O1 -DNDEBUG -DLEXILLA_STATIC -Dmain=TestLexersMain $(addprefix -I../../../,$(LEX)/include $(LEX)/lexlib $(SCI)/include $(LEX)/access $(LEX)/test) \
		-c ../../../$(LEX)/test/TestLexers.cxx
	rm -f $@
	ar rcs $@ $(HOST)/o/*.o

$(HOST)/TestLexers: test/TestMain.cxx LexBBCBasic.cxx LexObey.cxx RiscOSLexers.cxx BBCBasic.cxx BBCBasic.h BBCBasicTokens.h RiscOSLexers.h $(HOST)/lexilla.a
	$(HOSTCXX) $(HOSTFLAGS) -DLEXILLA_STATIC $(INC) -o $@ $(filter %.cxx,$^) $(HOST)/lexilla.a

$(HOST)/TestBBCBasic: test/TestBBCBasic.cxx BBCBasic.cxx BBCBasic.h BBCBasicTokens.h
	@mkdir -p $(HOST)
	$(HOSTCXX) $(HOSTFLAGS) -I. -o $@ $(filter %.cxx,$^)

hosttest: $(HOST)/TestLexers $(HOST)/TestBBCBasic
	$(HOST)/TestBBCBasic $(CORPUS)
	cd $(LEX)/test && $(abspath $(HOST))/TestLexers $(abspath test/examples)

tokens:
	python3 -I mkbbctokens $(RISCOS32)/Sources/Programmer/BASIC > BBCBasicTokens.h

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)

clean:
	rm -rf $(WORK)
