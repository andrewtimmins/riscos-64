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
# PDumperSupport: RISC OS 5.30's PDumper support SWIs in C, for the 32-bit
# PDumpers the older-printer back end drives (Doc.Plans.Printing 4.1), and
# 5.30's printer palettes in ResourceFS.
#
#   gmake          build work/PDumperSpt (in both ROMs)
#   gmake test     c.pdspt on this computer: test/striptest against the
#                  palettes, every strip type
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module pdspt
OBJECTS   := $(OBJ)/PDumperSptHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o
HEADERS   := $(OBJ)/PDumperSptHdr.h $(OBJ)/pdspt.h

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

PALETTES  := 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 20

.PHONY: all libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/PDumperSpt

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PDumperSptHdr.s $(OBJ)/PDumperSptHdr.h &: cmhg/PDumperSptHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PDumperSptHdr.s -d $(OBJ)/PDumperSptHdr.h cmhg/PDumperSptHdr

$(OBJ)/PDumperSptHdr.o: $(OBJ)/PDumperSptHdr.s
	$(AS) -o $@ $<

$(OBJ)/pdspt.h: h/pdspt
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(HEADERS) | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := Printers
RES_FILES :=
RES_EXTRA := $(foreach p,$(PALETTES),Resources/Palettes/$(p) Resources.Printers.Palettes.$(p))
include $(TOOLS)/mk/resources.mk

$(WORK)/PDumperSpt.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) $(LIBGCC)

$(WORK)/PDumperSpt: $(WORK)/PDumperSpt.elf | tools
	$(BIN)/modlink -o $@ $<

# The host test: c.pdspt built for this computer, test/striptest.c
HOSTCC   ?= cc

$(WORK)/host/striptest: test/striptest.c c/pdspt h/pdspt
	@mkdir -p $(WORK)/host
	cp h/pdspt $(WORK)/host/pdspt.h
	$(HOSTCC) -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined \
	    -I$(WORK)/host -o $@ test/striptest.c -x c c/pdspt

test: $(WORK)/host/striptest
	$(WORK)/host/striptest Resources/Palettes

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
