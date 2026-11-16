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
#
# MimeMap, MimeMap_Translate and *MimeMap and *ReadMimeMap, ported from
# 32-bit RISC OS's Networking.MimeMap: a module with its Messages in
# ResourceFS (Tools.mk.resources/mk).
#
#   gmake          build work/MimeMap
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := mime
OBJECTS  := $(OBJ)/MimeMapHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/MimeMap

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/MimeMapHdr.s $(OBJ)/MimeMapHdr.h &: cmhg/MimeMapHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/MimeMapHdr.s -d $(OBJ)/MimeMapHdr.h cmhg/MimeMapHdr

$(OBJ)/MimeMapHdr.o: $(OBJ)/MimeMapHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/mime $(OBJ)/MimeMapHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/MimeMap.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/MimeMap: $(WORK)/MimeMap.elf | tools
	$(BIN)/modlink -o $@ $<

# The module's Messages: the original's, with the * commands' help
# (CmdHelp) after them, as its ROM build merges them.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := MimeMap
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.MimeMap.Messages
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
