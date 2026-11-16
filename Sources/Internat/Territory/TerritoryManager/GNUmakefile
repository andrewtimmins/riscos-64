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
# TerritoryManager (Internat.Territory.TerritoryManager): the Territory_
# SWIs and the territories that register with it.  Built as any module is
# (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink),
# from the original's five C files and its Subcall, with its Messages and
# CmdHelp given to ResourceFS as Resources.TerrMgr.Messages, where the
# original's build puts them (Makefile, RESFSDIR).
#
#   gmake          build work/TerritoryManager
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

OBJECTS  := TerrMgr Daylight MsgCode SWIs Time
HEADERS  := TerrMgrInt MsgCode Time Daylight

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/TerritoryManager

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/TerrMgrHdr.s $(OBJ)/TerrMgrHdr.h &: cmhg/TerrMgrHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/TerrMgrHdr.s -d $(OBJ)/TerrMgrHdr.h cmhg/TerrMgrHdr

$(OBJ)/TerrMgrHdr.o: $(OBJ)/TerrMgrHdr.s
	$(AS) -o $@ $<

$(OBJ)/Subcall.o: s/Subcall
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

# The headers in h/ are included as "Time.h" and so on, as the
# original's are.
$(OBJ)/inc/%.h: h/%
	@mkdir -p $(dir $@)
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/TerrMgrHdr.h $(addprefix $(OBJ)/inc/,$(addsuffix .h,$(HEADERS))) | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The Messages in ResourceFS are the original's Messages with its CmdHelp
# after them, as 32-bit RISC OS's build puts them together (BuildSys
# Makefiles.CModule, resources_cmdhelp: FAPPEND Messages CmdHelp).
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := TerrMgr
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.TerrMgr.Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/TerritoryManager.elf: $(OBJ)/TerrMgrHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(OBJECTS))) \
                              $(OBJ)/Subcall.o $(OBJ)/resources.s.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/TerrMgrHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(OBJECTS))) \
	      $(OBJ)/Subcall.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/TerritoryManager: $(WORK)/TerritoryManager.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
