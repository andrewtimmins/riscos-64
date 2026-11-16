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
# Filer_Action: the Filer's action window, a program (Tools.mk.program/ld)
# carried as a file by a module of its own (Tools.mk.resources/mk), which
# gives the *Filer_Action command that starts it.
#
#   gmake          build work/FilerAct (the module) and work/FilerActTask
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/FilerAct

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FilerActHdr.s $(OBJ)/FilerActHdr.h &: cmhg/FilerActHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FilerActHdr.s -d $(OBJ)/FilerActHdr.h cmhg/FilerActHdr

$(OBJ)/FilerActHdr.o: $(OBJ)/FilerActHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/FilerActHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The action window itself: an ELF program at &8000, entered at the C
# library's _start.  Its parts are 32-bit RISC OS's (Desktop.FilerAct
# Makefile, OBJS): actionwind, Initialise, Buttons, memmanage, listfiles
# and Chains, with dbox and msgs for the RISC_OSLib it used.
TASK_OBJS := $(OBJ)/initialise.o $(OBJ)/actionwind.o $(OBJ)/buttons.o \
             $(OBJ)/listfiles.o $(OBJ)/memmanage.o $(OBJ)/chains.o \
             $(OBJ)/dbox.o $(OBJ)/msgs.o

$(WORK)/FilerActTask: $(TASK_OBJS) $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(TASK_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/FilerAct,e1f: $(WORK)/FilerActTask
	$(CROSS)strip -o $@ $<

# The Templates and the Messages are 32-bit RISC OS's own, copied from
# Desktop.FilerAct Resources.UK unchanged: the window is the one a person
# has watched copies go through for thirty years.
RES_NAME  := FilerAct
RES_FILES :=
RES_EXTRA := $(WORK)/FilerAct,e1f Resources.FilerAct.FilerAct \
             Resources/UK/Templates,fec Resources.FilerAct.Templates \
             Resources/UK/Messages Resources.FilerAct.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/FilerAct.elf: $(OBJ)/FilerActHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/FilerActHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/FilerAct: $(WORK)/FilerAct.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
