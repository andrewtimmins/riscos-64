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
# InternationalKeyboard: the keyboard layouts as files and the characters
# each key gives (Doc.Interface.Keyboard): a module, built as any module is
# (cmhg, KernelLib, GNU ld with Tools.mk.module/ld, then modlink), with the
# layouts in its ResourceFS files (Resources.IntKey.Layouts).
#
#   gmake          build work/InternationalKeyboard
#   gmake test     c.layout and every layout against its source, on the host
#   gmake layouts  the layout files made again from their sources
#                  (tools.convert530, tools.convertxkb) and c.compose
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module layout compose
OBJECTS  := $(OBJ)/IntKeyHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o
# The 32-bit tree's IntKey (RISCOS32, default RiscOS beside this tree).
RISC_OS_530 ?= $(or $(RISCOS32),$(abspath $(TOOLS)/../..)/RiscOS)/Sources/Internat/IntKey

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test layouts FORCE
.SECONDARY:

all: $(WORK)/InternationalKeyboard

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/IntKeyHdr.s $(OBJ)/IntKeyHdr.h &: cmhg/IntKeyHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/IntKeyHdr.s -d $(OBJ)/IntKeyHdr.h cmhg/IntKeyHdr

$(OBJ)/IntKeyHdr.o: $(OBJ)/IntKeyHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/layout $(OBJ)/IntKeyHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

LAYOUTS  := $(notdir $(wildcard Resources/UK/Layouts/*))
RES_NAME  := IntKey
RES_FILES :=
RES_EXTRA := $(foreach l,$(LAYOUTS),Resources/UK/Layouts/$(l) Resources.IntKey.Layouts.$(l))
include $(TOOLS)/mk/resources.mk

$(WORK)/InternationalKeyboard.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/InternationalKeyboard: $(WORK)/InternationalKeyboard.elf | tools
	$(BIN)/modlink -o $@ $<

layouts:
	python3 -I tools/convert530.py $(RISC_OS_530) Resources/UK/Layouts
	python3 -I tools/convertxkb.py test/xkb Resources/UK/Layouts
	python3 -I tools/mkcompose.py $(RISC_OS_530)/Source/Accents tools/header > c/compose

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
