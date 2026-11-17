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
# SectorDump: *SectorDump <device> <sector> <count> <file>, read only.
#
#   gmake          build work/SectorDump
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/SectorDumpHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/SectorDump

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SectorDumpHdr.s $(OBJ)/SectorDumpHdr.h &: cmhg/SectorDumpHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SectorDumpHdr.s -d $(OBJ)/SectorDumpHdr.h cmhg/SectorDumpHdr

$(OBJ)/SectorDumpHdr.o: $(OBJ)/SectorDumpHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/SectorDumpHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/SectorDump.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/SectorDump: $(WORK)/SectorDump.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
