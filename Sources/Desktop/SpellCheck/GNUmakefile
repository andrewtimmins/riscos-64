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
# SpellCheck: the desktop's spell-checking service (Doc.Plans.SpellCheck).
#
#   gmake          build work/SpellCheck (in both ROMs)
#   gmake test     the engine on this computer against the real Hunspell
#                  library and the dictionaries in !Dictionaries
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module engine
OBJECTS  := $(OBJ)/SpellCheckHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))
DICTS    := ../../SystemRes/DesktopBoot/Dictionaries/!Dictionaries

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/SpellCheck

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SpellCheckHdr.s $(OBJ)/SpellCheckHdr.h &: cmhg/SpellCheckHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SpellCheckHdr.s -d $(OBJ)/SpellCheckHdr.h cmhg/SpellCheckHdr

$(OBJ)/SpellCheckHdr.o: $(OBJ)/SpellCheckHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.h: h/%
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/SpellCheckHdr.h $(OBJ)/spellcheck.h $(OBJ)/engine.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/SpellCheck.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/SpellCheck: $(WORK)/SpellCheck.elf | tools
	$(BIN)/modlink -o $@ $<

# The host test: c.engine built for this computer, compared with the real
# Hunspell library (libhunspell-1.7, a test-only dependency) on the same
# dictionaries, words from this tree's own documents.
HOSTCC   ?= cc
HUNSPELL := $(firstword $(wildcard /usr/lib/x86_64-linux-gnu/libhunspell-1.7.so.0 /usr/lib/aarch64-linux-gnu/libhunspell-1.7.so.0 /usr/lib/libhunspell-1.7.so.0))
TEXTS    := ../../../Doc/Plans/ModernGaps ../../../Doc/Plans/Users2 ../../../Doc/Plans/Network

$(WORK)/host/enginetest: test/enginetest.c c/engine h/engine
	@mkdir -p $(WORK)/host
	cp h/engine $(WORK)/host/engine.h
	$(HOSTCC) -O2 -Wall -Wextra -I$(WORK)/host -x c -c -o $(WORK)/host/engine.o c/engine
	$(HOSTCC) -O2 -Wall -I$(WORK)/host -o $@ test/enginetest.c $(WORK)/host/engine.o $(HUNSPELL)

test: $(WORK)/host/enginetest
	@test -n "$(HUNSPELL)" || { echo "test: libhunspell-1.7 is not installed here"; exit 1; }
	$(WORK)/host/enginetest $(DICTS) en_GB $(TEXTS)
	$(WORK)/host/enginetest $(DICTS) en_US $(TEXTS)

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
