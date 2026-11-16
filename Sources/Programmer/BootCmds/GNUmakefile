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
# BootCommands, the commands RISC OS's !Boot is written in: a module with
# its Messages in ResourceFS (Tools.mk.resources/mk).
#
#   gmake          build work/BootCmds
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/BootCmdsHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/BootCmds

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/BootCmdsHdr.s $(OBJ)/BootCmdsHdr.h &: cmhg/BootCmdsHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BootCmdsHdr.s -d $(OBJ)/BootCmdsHdr.h cmhg/BootCmdsHdr

$(OBJ)/BootCmdsHdr.o: $(OBJ)/BootCmdsHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/BootCmdsHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/BootCmds.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/BootCmds: $(WORK)/BootCmds.elf | tools
	$(BIN)/modlink -o $@ $<

RES_NAME  := BootCmds
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
