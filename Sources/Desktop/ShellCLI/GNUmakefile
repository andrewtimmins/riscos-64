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
# ShellCLI, a command line inside the desktop (Desktop.ShellCLI): a
# runnable module, built as any module is (cmhg, the C library, GNU ld
# with Tools.mk.module/ld, then modlink), with its start entry in
# s/veneer and its Messages given to ResourceFS (Tools.mk.resources/mk).
#
#   gmake          build work/ShellCLI
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/ShellCLI

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/ShellCLIHdr.s $(OBJ)/ShellCLIHdr.h &: cmhg/ShellCLIHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/ShellCLIHdr.s -d $(OBJ)/ShellCLIHdr.h cmhg/ShellCLIHdr

$(OBJ)/ShellCLIHdr.o: $(OBJ)/ShellCLIHdr.s
	$(AS) -o $@ $<

# h/module and h/veneer are included as "module.h" and "veneer.h", ahead
# of the C library's own module.h.
$(OBJ)/inc/module.h: h/module
	@mkdir -p $(dir $@)
	cp $< $@

$(OBJ)/inc/veneer.h: h/veneer
	@mkdir -p $(dir $@)
	cp $< $@

$(OBJ)/module.o: c/module $(OBJ)/ShellCLIHdr.h $(OBJ)/inc/module.h $(OBJ)/inc/veneer.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/veneer.o: s/veneer
	@mkdir -p $(OBJ)
	$(CC) -x assembler-with-cpp -c -o $@ $<

# The Messages in ResourceFS are the original's Messages with its CmdHelp
# after them, as 32-bit RISC OS's build puts them together (BuildSys
# Makefiles.CModule, resources_cmdhelp: FAPPEND Messages CmdHelp).
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := ShellCLI
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.ShellCLI.Messages
include $(TOOLS)/mk/resources.mk

OBJECTS := $(OBJ)/ShellCLIHdr.o $(OBJ)/module.o $(OBJ)/veneer.o $(OBJ)/resources.s.o

$(WORK)/ShellCLI.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/ShellCLI: $(WORK)/ShellCLI.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
