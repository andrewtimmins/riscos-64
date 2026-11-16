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
# Free: the free space display, a program (Tools.mk.program/ld) carried
# as a file by a module of its own (Tools.mk.resources/mk), which also
# gives the Free SWIs, *ShowFree and the filing systems' entries.
#
#   gmake          build work/Free (the module) and work/FreeTask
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

all: $(WORK)/Free

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FreeHdr.s $(OBJ)/FreeHdr.h &: cmhg/FreeHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FreeHdr.s -d $(OBJ)/FreeHdr.h cmhg/FreeHdr

$(OBJ)/FreeHdr.o: $(OBJ)/FreeHdr.s
	$(AS) -o $@ $<

$(OBJ)/callentry.o: s/callentry
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/FreeHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The task: an ELF program at &8000, entered at the C library's _start.
# s.StartLoop and s.Messages, with c.tail, which the module uses too.
TASK_OBJS := $(OBJ)/startloop.o $(OBJ)/messages.o $(OBJ)/tail.o

$(WORK)/FreeTask: $(TASK_OBJS) $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(TASK_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/Free,e1f: $(WORK)/FreeTask
	$(CROSS)strip -o $@ $<

# The Templates and the Messages are 32-bit RISC OS's own, from
# Desktop.Free Resources.UK unchanged, as its standalone build puts them
# in ResourceFS (s.ModHead, resourcefiles: Resources.Free.Templates and
# Resources.Free.Messages).
RES_NAME  := Free
RES_FILES := Messages
RES_EXTRA := $(WORK)/Free,e1f Resources.Free.Free \
             Resources/UK/Templates,fec Resources.Free.Templates
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

# The module: s.ModHead, s.SWIS and the entries for ADFS and RAMFS
# (s.ADFS, s.RAMFS), which ask FileSwitch (c.describe).
MODULE_OBJS := $(OBJ)/FreeHdr.o $(OBJ)/module.o $(OBJ)/adfs.o $(OBJ)/ramfs.o \
               $(OBJ)/describe.o $(OBJ)/tail.o $(OBJ)/callentry.o $(OBJ)/resources.s.o

$(WORK)/Free.elf: $(MODULE_OBJS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(MODULE_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/Free: $(WORK)/Free.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
