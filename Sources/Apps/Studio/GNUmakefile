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
# !Studio (Doc.Plans.DevTools 9.1, 10): the code editor.  A static ELF on
# the SDK's C++ (no !Unix: readelf shows no INTERP and no NEEDED), with
# Scintilla and Lexilla from Sources.Lib.Scintilla.
#
#   gmake           work/!Studio: !RunImage, Choices (the Choices window, a
#                   Configure-style page: c/choices on Configure's c.plugin),
#                   Templates, sprites, themes, fonts, and APIIndex (the
#                   auto-complete's index: Tools.studio.mkapiindex over the
#                   SDK's headers and the SWI definitions, Doc.Studio.APIIndex)
#   gmake hosttest  on this computer: the theme files, the languages and
#                   the settings (test/logic), and the whole program run
#                   against a Wimp that is not there (test/headless)
#
# The parts (parts/parts.def): the terminal and build library, git, the
# line diff and the Designer are C under parts/<name>/c with their headers
# in h (linked into work/pinc as <name>.h); the BASIC and Obey lexers are
# Sources.Lib.Scintilla.lexers' library.  src/p_<part>.cxx puts each in
# the window.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

CXX      := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(dir $(realpath $(shell command -v $(CROSS)gcc 2>/dev/null)))$(CROSS)g++)
HOSTCXX  ?= g++
WORK     := work
OBJ      := $(WORK)/o
APP      := $(WORK)/!Studio
SCIDIR   := ../../Lib/Scintilla
SCI      := $(SCIDIR)/upstream/scintilla
LEX      := $(SCIDIR)/upstream/lexilla
CFG      := ../../SystemRes/DesktopBoot/Configure
LEXERS   := $(SCIDIR)/lexers
SCILIBS  := $(LEXERS)/work/libriscoslexers.a $(SCIDIR)/work/libscintilla.a $(SCIDIR)/work/liblexilla.a
TREE     := ../../..
DEBUGLIB := ../../Lib/DebugLib
PINC     := $(WORK)/pinc

SOURCES  := $(wildcard src/*.cxx)
PARTC    := $(addprefix parts/term/c/,vt session problems throwback build riscos) \
            $(addprefix parts/git/c/,git gitparse gitpath gitexec gitnames) parts/diff/c/diff \
            $(addprefix parts/designer/c/,tfile model export designer)
PARTH    := $(wildcard parts/*/h/*)
OBJECTS  := $(patsubst %.cxx,$(OBJ)/%.o,$(SOURCES)) $(patsubst %,$(OBJ)/%.o,$(PARTC))

INC      := -I$(DEBUGLIB)/work/pinc -I$(SCI)/include -I$(SCI)/src -I$(LEX)/include -I$(SCIDIR)/riscos64 -I$(LEXERS) -Isrc -Iparts -I$(PINC)
CXXFLAGS := $(SDK_FLAGS) -std=c++20 -O2 -g -MMD -MP -DNDEBUG -Wall -Wextra -Werror -Wno-unused-parameter

THEMES   := $(wildcard Resources/Themes/*)
FONTS    := $(wildcard Resources/Fonts/*)

.PHONY: all scintilla hosttest clean FORCE
.SECONDARY:

all: $(APP)/!RunImage,e1f $(APP)/Choices,e1f $(APP)/Templates,fec $(APP)/Tools,ff9 $(APP)/resources $(APP)/APIIndex,fff

scintilla:
	@$(MAKE) -s -C $(SCIDIR)
	@$(MAKE) -s -C $(LEXERS)

$(SCILIBS): | scintilla ;

# The parts' headers by the names their sources include them by.
$(PINC)/.done: $(PARTH)
	@mkdir -p $(PINC)
	@for h in $(PARTH); do ln -sf $(abspath .)/$$h $(PINC)/$$(basename $$h).h; done
	@touch $@

$(OBJ)/%.o: %.cxx $(SDK_LIBS) $(PINC)/.done $(DEBUGLIB)/work/libdebug.a
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INC) -c -o $@ $<

$(OBJ)/parts/%.o: parts/% $(PARTH) $(SDK_LIBS) $(PINC)/.done
	@mkdir -p $(dir $@)
	$(CC) $(SDK_CFLAGS) -I$(PINC) -Iparts -x c -c -o $@ $<

# The API index is made from what this tree's SDK has: again whenever the
# SDK's libraries, a SWI definition file or the tool changes.
SWIFILES := $(shell find $(TREE)/Sources -name SWIs -not -path '*/work/*' 2>/dev/null)
$(APP)/APIIndex,fff: $(TREE)/Tools/studio/mkapiindex $(SDK_LIBS) $(SWIFILES) $(LEXERS)/BBCBasicTokens.h
	@mkdir -p $(APP)
	python3 -I $(TREE)/Tools/studio/mkapiindex -o $@ --stats

# Lexilla's catalogue names every lexer, so the archive's order does not
# matter; the C++ runtime is the SDK's static one.
$(DEBUGLIB)/work/libdebug.a: FORCE
	@$(MAKE) -s -C $(DEBUGLIB)

FORCE:

$(WORK)/Studio.elf: $(OBJECTS) $(SCILIBS) $(SDK_LIBS) $(DEBUGLIB)/work/libdebug.a
	$(CXX) $(SDK_LDFLAGS) -o $@ $(OBJECTS) $(SCILIBS) $(DEBUGLIB)/work/libdebug.a

$(APP)/!RunImage,e1f: $(WORK)/Studio.elf
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

# --- the Choices window: a page as Configure's are (c.plugin) --------------------
$(WORK)/inc/.done:
	@mkdir -p $(WORK)/inc
	@ln -sf $(abspath $(CFG)/h/plugin) $(WORK)/inc/plugin.h
	@ln -sf $(abspath $(CFG)/h/uipage) $(WORK)/inc/uipage.h
	@touch $@

$(OBJ)/choices.o: c/choices $(CFG)/h/plugin $(SDK_LIBS) $(WORK)/inc/.done
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(OBJ)/plugin.o: $(CFG)/c/plugin $(CFG)/h/plugin $(SDK_LIBS) $(WORK)/inc/.done
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/Choices.elf: $(OBJ)/choices.o $(OBJ)/plugin.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/choices.o $(OBJ)/plugin.o

$(APP)/Choices,e1f: $(WORK)/Choices.elf
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

# --- Templates and sprites (mkapp), and what is copied ---------------------------
$(APP)/Templates,fec: mkapp ../../../Tools/mk/wimpgrid.py ../../SystemRes/DesktopBoot/Themes/mkpaper
	@mkdir -p $(APP)
	python3 mkapp $(APP)/Templates,fec $(APP)/!Sprites22,ff9 $(APP)/!Sprites,ff9 $(WORK)/icons.png

# The toolbars' pictures (src/toolbar.cxx), in a file of their own.
$(APP)/Tools,ff9: mktools
	@mkdir -p $(APP)
	python3 mktools $(APP)/Tools,ff9 $(APP)/Tools22,ff9 $(APP)/Tools11,ff9 $(WORK)/tools.png

$(APP)/resources: Resources/!Run,feb Resources/!Boot,feb Resources/!Help Resources/Messages $(THEMES) $(FONTS)
	@mkdir -p $(APP)/Themes $(APP)/Fonts
	cp Resources/!Run,feb Resources/!Boot,feb $(APP)/
	cp Resources/!Help $(APP)/!Help,fff
	cp Resources/Messages $(APP)/Messages,fff
	for t in $(THEMES); do cp $$t $(APP)/Themes/$$(basename $$t),fff || exit 1; done
	for f in $(FONTS); do cp "$$f" $(APP)/Fonts/ || exit 1; done
	@touch $@

hosttest:
	$(MAKE) -C test hosttest

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)

clean:
	rm -rf work
	$(MAKE) -C test clean
