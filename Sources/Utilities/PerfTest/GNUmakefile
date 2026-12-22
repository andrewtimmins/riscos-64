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
#   gmake          work/PerfTest, the module (on KernelLib), carrying
#                  work/EditTask,e1f, a program built on CLib (Tools.mk.sdk/mk)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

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

# *PerfTest Rows (c.rows) times the VDU's NEON rows, built from the VDU's
# own source with SIMD_CFLAGS, against the C they replace.
VDU := ../../Video/Render/VDU

$(OBJ)/inc/rowsv.h: $(VDU)/h/rowsv
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/rows.o: c/rows $(OBJ)/inc/rowsv.h $(OBJ)/PerfTestHdr.h | libraries
	$(CC) $(CFLAGS) -I$(OBJ)/inc -x c -c -o $@ $<

$(OBJ)/rowsv.o: $(VDU)/c/rowsv $(OBJ)/inc/rowsv.h | libraries
	$(CC) $(SIMD_CFLAGS) -I$(OBJ)/inc -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% $(OBJ)/PerfTestHdr.h $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ) -x c -c -o $@ $<

$(WORK)/EditTask.elf: $(OBJ)/sdk/edittask.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/edittask.o

$(WORK)/EditTask,e1f: $(WORK)/EditTask.elf
	$(CROSS)strip -o $@ $<

RES_NAME  := PerfTest
RES_FILES :=
RES_EXTRA := $(WORK)/EditTask,e1f Resources.PerfTest.EditTask
include $(TOOLS)/mk/resources.mk

$(WORK)/PerfTest.elf: $(OBJ)/PerfTestHdr.o $(OBJ)/module.o $(OBJ)/rows.o $(OBJ)/rowsv.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/PerfTestHdr.o $(OBJ)/module.o $(OBJ)/rows.o $(OBJ)/rowsv.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/PerfTest: $(WORK)/PerfTest.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
