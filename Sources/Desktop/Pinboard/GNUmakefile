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
# The Pinboard: the backdrop of the desktop, a program
# (Tools.mk.program/ld) carried as a file by a module of its own
# (Tools.mk.resources/mk).
#
#   gmake          build work/Pinboard (the module) and work/PinboardTask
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

all: $(WORK)/Pinboard

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PinboardHdr.s $(OBJ)/PinboardHdr.h &: cmhg/PinboardHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PinboardHdr.s -d $(OBJ)/PinboardHdr.h cmhg/PinboardHdr

$(OBJ)/PinboardHdr.o: $(OBJ)/PinboardHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/PinboardHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The Pinboard itself: an ELF program at &8000, entered at the C library's
# _start.
# The task's files are the original's s.StartLoop onwards, one for each,
# with c.bufferi, which the module uses too.
TASK_OBJS := $(OBJ)/startloop.o $(OBJ)/messages.o $(OBJ)/help.o $(OBJ)/iconize.o \
             $(OBJ)/backdrop.o $(OBJ)/icons.o $(OBJ)/buffered.o $(OBJ)/mouse.o \
             $(OBJ)/drag.o $(OBJ)/menu.o $(OBJ)/menuselect.o $(OBJ)/tidy.o \
             $(OBJ)/tail.o $(OBJ)/bufferi.o

$(WORK)/PinboardTask: $(TASK_OBJS) $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(TASK_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

# The module's Messages: the original's, with the * commands' help
# (CmdHelp) after them, as its MergedMsgs is made.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/Pinboard,e1f: $(WORK)/PinboardTask
	$(CROSS)strip -o $@ $<

RES_NAME  := Pinboard
RES_FILES :=
RES_EXTRA := $(WORK)/Pinboard,e1f Resources.Pinboard.Pinboard \
             $(WORK)/Messages Resources.Pinboard.Messages \
             Resources/UK/Templates,fec Resources.Pinboard.Templates
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/Pinboard.elf: $(OBJ)/PinboardHdr.o $(OBJ)/module.o $(OBJ)/bufferi.o \
                   $(OBJ)/resources.s.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/PinboardHdr.o $(OBJ)/module.o $(OBJ)/bufferi.o $(OBJ)/resources.s.o \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/Pinboard: $(WORK)/Pinboard.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
