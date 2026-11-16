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
# DrawFile, DrawFile_Render, DrawFile_BBox, DrawFile_DeclareFonts and
# *Render, ported from 32-bit RISC OS's Video.Render.DrawFile (1.62): a
# module with its Messages in ResourceFS (Tools.mk.resources/mk).  The
# original's objects, one for one (its Makefile, OBJS), less jc_trace,
# which is its debugging build's only, and with scan, the C library's
# sscanf for the text area reader (h.scan).
#
#   gmake          build work/DrawFile
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := bbox callback declare main render riscos scan textarea trfm verify
OBJECTS  := $(OBJ)/DrawFileHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

# Each file includes the others' headers by their C names (render.h), as
# the original's do, from work/inc, where h/<name> is linked as <name>.h
# (Tools.mk.base/mk, link_headers).
CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/DrawFile

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/DrawFileHdr.s $(OBJ)/DrawFileHdr.h &: cmhg/DrawFileHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DrawFileHdr.s -d $(OBJ)/DrawFileHdr.h cmhg/DrawFileHdr

$(OBJ)/DrawFileHdr.o: $(OBJ)/DrawFileHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/DrawFileHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/DrawFile.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/DrawFile: $(WORK)/DrawFile.elf | tools
	$(BIN)/modlink -o $@ $<

# The module's Messages: the original's, with the * command's help
# (CmdHelp) after them, as its ROM build merges them.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := DrawFile
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.DrawFile.Messages
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
