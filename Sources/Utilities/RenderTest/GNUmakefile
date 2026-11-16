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
# RenderTest: the render modules timed, one CPU against all.  Not in the
# ROM: *RMLoaded for a measurement (ReadMe).
#
#   gmake          build work/RenderTest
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

all: $(WORK)/RenderTest

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/RenderTestHdr.s $(OBJ)/RenderTestHdr.h &: cmhg/RenderTestHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RenderTestHdr.s -d $(OBJ)/RenderTestHdr.h cmhg/RenderTestHdr

$(OBJ)/RenderTestHdr.o: $(OBJ)/RenderTestHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/RenderTestHdr.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/RenderTest.elf: $(OBJ)/RenderTestHdr.o $(OBJ)/module.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/RenderTestHdr.o $(OBJ)/module.o $(LIBRARIES) $(LIBGCC)

$(WORK)/RenderTest: $(WORK)/RenderTest.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
