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
# WindowScroll: scroll wheel support for the desktop, 32-bit RISC OS's
# Desktop.WindowScroll ported (its sources are under the BSD licence in
# LICENSE).  A module on KernelLib (*WimpScroll, the EventV handler, the
# services) carrying its desktop task, a program on CLib (Tools.mk.sdk/mk),
# as a file in ResourceFS (Tools.mk.resources/mk), as Free and the
# Pinboard carry theirs.
#
#   gmake          build work/WindowScroll (the module) and work/WindowScrollTask
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/WindowScroll

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/WindowScrollHdr.s $(OBJ)/WindowScrollHdr.h &: cmhg/WindowScrollHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WindowScrollHdr.s -d $(OBJ)/WindowScrollHdr.h cmhg/WindowScrollHdr

$(OBJ)/WindowScrollHdr.o: $(OBJ)/WindowScrollHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/WindowScrollHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The task: an ELF program at &8000, on CLib: c.task and c.utils.
TASK_OBJS := $(OBJ)/sdk/task.o $(OBJ)/sdk/utils.o

$(OBJ)/sdk/%.o: c/% $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/WindowScrollTask: $(TASK_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(TASK_OBJS)

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/WindowScroll,e1f: $(WORK)/WindowScrollTask
	$(CROSS)strip -o $@ $<

# The Messages and the command help are 32-bit RISC OS's own, from
# Desktop.WindowScroll Resources.UK, as one file (its international help
# and its messages are both Resources.WindowScroll.Messages).
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := WindowScroll
RES_FILES :=
RES_EXTRA := $(WORK)/WindowScroll,e1f Resources.WindowScroll.WindowScroll \
             $(WORK)/Messages Resources.WindowScroll.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

MODULE_OBJS := $(OBJ)/WindowScrollHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o

$(WORK)/WindowScroll.elf: $(MODULE_OBJS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(MODULE_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/WindowScroll: $(WORK)/WindowScroll.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
