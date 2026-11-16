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
# PerfTest: timed operations for measuring the desktop (ReadMe).  Not in
# the ROM: it is *RMLoaded for a measurement, so that the boot it measures
# is the boot without it.
#
#   gmake          work/PerfTest, the module, carrying work/EditTask,e1f
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/PerfTest

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PerfTestHdr.s $(OBJ)/PerfTestHdr.h &: cmhg/PerfTestHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PerfTestHdr.s -d $(OBJ)/PerfTestHdr.h cmhg/PerfTestHdr

$(OBJ)/PerfTestHdr.o: $(OBJ)/PerfTestHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/PerfTestHdr.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/EditTask.elf: $(OBJ)/edittask.o $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(OBJ)/edittask.o \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/EditTask,e1f: $(WORK)/EditTask.elf
	$(CROSS)strip -o $@ $<

RES_NAME  := PerfTest
RES_FILES :=
RES_EXTRA := $(WORK)/EditTask,e1f Resources.PerfTest.EditTask
include $(TOOLS)/mk/resources.mk

$(WORK)/PerfTest.elf: $(OBJ)/PerfTestHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/PerfTestHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/PerfTest: $(WORK)/PerfTest.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
