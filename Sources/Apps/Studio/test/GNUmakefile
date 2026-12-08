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
# !Studio's tests on this computer (gmake hosttest): the whole program,
# Scintilla, Lexilla and our platform layer built for the host against
# host/fakeos (a Wimp, a Font Manager and a filing system that only keep
# the books), and driven by headless.cxx.  What it cannot prove (how it
# looks, how fast it is) is the board's to say.

HOSTCXX  ?= g++
WORK     := work
OBJ      := $(WORK)/o
SCIDIR   := ../../../Lib/Scintilla
SCI      := $(SCIDIR)/upstream/scintilla
LEX      := $(SCIDIR)/upstream/lexilla
SDKINC   := ../../../Lib/CLib/work/sdk/riscos64/include

LEXERS   := $(SCIDIR)/lexers
TREE     := ../../../..
PINC     := $(WORK)/pinc
HOSTCC   ?= gcc

APP_SRC  := $(filter-out ../src/main.cxx,$(wildcard ../src/*.cxx))
SOURCES  := $(wildcard $(SCI)/src/*.cxx) $(wildcard $(SCIDIR)/riscos64/*.cxx) $(LEX)/src/Lexilla.cxx \
            $(wildcard $(LEX)/lexlib/*.cxx) $(wildcard $(LEX)/lexers/*.cxx) $(APP_SRC) \
            $(addprefix $(LEXERS)/,BBCBasic.cxx LexBBCBasic.cxx LexObey.cxx RiscOSLexers.cxx) \
            host/fakeos.cxx headless.cxx
# The parts' C, as !Studio links it, but for term's c.riscos and git's
# c.gitnames, which are the real desktop's and CLib's (headless.cxx has
# what stands in for them).
PARTC    := $(addprefix ../parts/term/c/,vt session problems throwback build) \
            $(addprefix ../parts/git/c/,git gitparse gitpath gitexec) ../parts/diff/c/diff \
            $(addprefix ../parts/designer/c/,tfile model export designer)
PARTH    := $(wildcard ../parts/*/h/*)
OBJECTS  := $(patsubst %.cxx,$(OBJ)/%.o,$(subst ../,up/,$(SOURCES))) $(patsubst %,$(OBJ)/%.o,$(subst ../,up/,$(PARTC)))

# host/ first: its kernel.h, swis.h, osthread.h and appspace.h stand in for
# the SDK's; the SWI numbers are the SDK's own files, linked into work/inc.
INC      := -Ihost -I$(WORK)/inc -I. -I../src -I../parts -I$(SCI)/include -I$(SCI)/src -I$(LEX)/include \
            -I$(LEX)/lexlib -I$(SCIDIR)/riscos64 -I$(LEXERS) -I$(PINC)
CXXFLAGS := -std=c++20 -O1 -g -MMD -MP -DNDEBUG -Wall -Wno-unused-parameter

.PHONY: hosttest clean
.SECONDARY:

hosttest: $(WORK)/headless $(WORK)/APIIndex
	$(WORK)/headless ../Resources/Themes $(WORK)/APIIndex ../parts/git/test/recorded

# The index !Studio ships, made as its makefile makes it.
$(WORK)/APIIndex: $(TREE)/Tools/studio/mkapiindex $(SDKINC)/swis.h
	@mkdir -p $(WORK)
	python3 -I $(TREE)/Tools/studio/mkapiindex -o $@

$(PINC)/.done: $(PARTH)
	@mkdir -p $(PINC)
	@for h in $(PARTH); do ln -sf $(abspath .)/$$h $(PINC)/$$(basename $$h).h; done
	@touch $@

$(WORK)/inc/swinums.h:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath $(SDKINC)/swinums.h) $(WORK)/inc/swinums.h
	ln -sf $(abspath $(SDKINC)/swinums_os.h) $(WORK)/inc/swinums_os.h

.SECONDEXPANSION:
$(OBJ)/%.o: $$(subst up/,../,%.cxx) $(WORK)/inc/swinums.h $(PINC)/.done
	@mkdir -p $(dir $@)
	$(HOSTCXX) $(CXXFLAGS) $(INC) -c -o $@ $<

$(OBJ)/up/parts/%.o: ../parts/% $(PARTH) $(WORK)/inc/swinums.h $(PINC)/.done
	@mkdir -p $(dir $@)
	$(HOSTCC) -std=gnu11 -D_GNU_SOURCE -DTERM_HOST -O1 -g -MMD -MP -Wall -Ihost -I$(WORK)/inc -I$(PINC) -x c -c -o $@ $<

$(WORK)/headless: $(OBJECTS)
	$(HOSTCXX) -o $@ $(OBJECTS)

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)

clean:
	rm -rf work
