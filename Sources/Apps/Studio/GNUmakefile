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
#                   Templates, sprites, themes, fonts
#   gmake hosttest  on this computer: the theme files, the languages and
#                   the settings (test/logic), and the whole program run
#                   against a Wimp that is not there (test/headless)
#
# parts/parts.def names the parts built in; each is parts/<name>/, every
# c and cxx file in it.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

CXX      := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),/opt/aarch64-elf/bin/$(CROSS)g++)
HOSTCXX  ?= g++
WORK     := work
OBJ      := $(WORK)/o
APP      := $(WORK)/!Studio
SCIDIR   := ../../Lib/Scintilla
SCI      := $(SCIDIR)/upstream/scintilla
LEX      := $(SCIDIR)/upstream/lexilla
CFG      := ../../SystemRes/DesktopBoot/Configure
SCILIBS  := $(SCIDIR)/work/libscintilla.a $(SCIDIR)/work/liblexilla.a

PARTS    := $(shell sed -n 's/^PART(\([A-Za-z0-9_]*\)).*/\1/p' parts/parts.def)
SOURCES  := $(wildcard src/*.cxx) $(foreach p,$(PARTS),$(wildcard parts/$(p)/*.cxx))
CSOURCES := $(foreach p,$(PARTS),$(wildcard parts/$(p)/*.c))
OBJECTS  := $(patsubst %.cxx,$(OBJ)/%.o,$(SOURCES)) $(patsubst %.c,$(OBJ)/%.o,$(CSOURCES))

INC      := -I$(SCI)/include -I$(SCI)/src -I$(LEX)/include -I$(SCIDIR)/riscos64 -Isrc -Iparts
CXXFLAGS := $(SDK_FLAGS) -std=c++20 -O2 -g -MMD -MP -DNDEBUG -Wall -Wextra -Werror -Wno-unused-parameter

THEMES   := $(wildcard Resources/Themes/*)
FONTS    := $(wildcard Resources/Fonts/*)

.PHONY: all scintilla hosttest clean
.SECONDARY:

all: $(APP)/!RunImage,e1f $(APP)/Choices,e1f $(APP)/Templates,fec $(APP)/resources

scintilla:
	@$(MAKE) -s -C $(SCIDIR)

$(SCILIBS): | scintilla ;

$(OBJ)/%.o: %.cxx $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INC) -c -o $@ $<

$(OBJ)/%.o: %.c $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CC) $(SDK_CFLAGS) -Iparts -c -o $@ $<

# Lexilla's catalogue names every lexer, so the archive's order does not
# matter; the C++ runtime is the SDK's static one.
$(WORK)/Studio.elf: $(OBJECTS) $(SCILIBS) $(SDK_LIBS)
	$(CXX) $(SDK_LDFLAGS) -o $@ $(OBJECTS) $(SCILIBS)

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
$(APP)/Templates,fec: mkapp ../../../Tools/mk/wimpgrid.py
	@mkdir -p $(APP)
	python3 mkapp $(APP)/Templates,fec $(APP)/!Sprites22,ff9 $(APP)/!Sprites,ff9 $(WORK)/icons.png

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
