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
# Scintilla 5.7.0 and Lexilla 5.6.0 (upstream/, the releases as they came:
# ReadMe has where from and their sha256) with our RISC OS platform layer
# (riscos64/), for !Studio (Doc.Plans.DevTools 1.2, 10.7).  Static
# libraries on the SDK's C++ (Sources.Lib.CLib, "gmake cxx"), C++20 as
# Scintilla 5.7 needs.
#
#   gmake           work/libscintilla.a (the core and riscos64/) and
#                   work/liblexilla.a (every lexer and Lexilla's catalogue)
#   gmake hosttest  on this computer: Lexilla's own TestLexers over its
#                   examples, and our key table (test/keys)

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

CXX      := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(dir $(realpath $(shell command -v $(CROSS)gcc 2>/dev/null)))$(CROSS)g++)
HOSTCXX  ?= g++
WORK     := work
OBJ      := $(WORK)/o
SCI      := upstream/scintilla
LEX      := upstream/lexilla

SCI_SRC  := $(wildcard $(SCI)/src/*.cxx) $(wildcard riscos64/*.cxx)
LEX_SRC  := $(LEX)/src/Lexilla.cxx $(wildcard $(LEX)/lexlib/*.cxx) $(wildcard $(LEX)/lexers/*.cxx)

# -DNDEBUG: Scintilla's PLATFORM_ASSERTs are off, as in its release builds.
CXXFLAGS := $(SDK_FLAGS) -std=c++20 -O2 -g -MMD -MP -DNDEBUG -Wall -Wno-unused-parameter
SCI_INC  := -I$(SCI)/include -I$(SCI)/src -Iriscos64
LEX_INC  := -I$(LEX)/include -I$(LEX)/lexlib -I$(SCI)/include

SCI_OBJS := $(patsubst %.cxx,$(OBJ)/%.o,$(SCI_SRC))
LEX_OBJS := $(patsubst %.cxx,$(OBJ)/%.o,$(LEX_SRC))

.PHONY: all hosttest clean
.SECONDARY:

all: $(WORK)/libscintilla.a $(WORK)/liblexilla.a

$(OBJ)/$(SCI)/%.o: $(SCI)/%.cxx $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SCI_INC) -c -o $@ $<

$(OBJ)/riscos64/%.o: riscos64/%.cxx $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -Wextra -Werror $(SCI_INC) -c -o $@ $<

$(OBJ)/$(LEX)/%.o: $(LEX)/%.cxx $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(LEX_INC) -c -o $@ $<

$(WORK)/libscintilla.a: $(SCI_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

$(WORK)/liblexilla.a: $(LEX_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

# --- on the host ----------------------------------------------------------------
HOST     := $(WORK)/host

$(HOST)/TestLexers: $(LEX)/test/TestLexers.cxx $(LEX)/test/TestDocument.cxx $(LEX)/access/LexillaAccess.cxx $(LEX_SRC)
	@mkdir -p $(HOST)
	$(HOSTCXX) -std=c++20 -O1 -DNDEBUG -DLEXILLA_STATIC $(LEX_INC) -I$(LEX)/access -I$(LEX)/test -o $@ $^

$(HOST)/keys: test/keys riscos64/RiscOSKeys.cxx riscos64/RiscOSKeys.h
	@mkdir -p $(HOST)
	$(HOSTCXX) -std=c++20 -O1 -Wall -Wextra -Werror -I$(SCI)/include -Iriscos64 -x c++ -o $@ test/keys -x c++ riscos64/RiscOSKeys.cxx

hosttest: $(HOST)/TestLexers $(HOST)/keys
	$(HOST)/keys
	cd $(LEX)/test && $(abspath $(HOST))/TestLexers

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)

clean:
	rm -rf $(WORK)
