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
# RegTool, a developer's module (never in a ROM): *RegRead, *RegWrite.

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all clean
.SECONDARY:

all: $(WORK)/RegTool

$(OBJ)/RegToolHdr.s $(OBJ)/RegToolHdr.h &: cmhg/RegToolHdr VersionNum
	@mkdir -p $(OBJ)
	$(MAKE) -s -C $(TOOLS)
	$(MAKE) -s -C $(KERNELLIB)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RegToolHdr.s -d $(OBJ)/RegToolHdr.h cmhg/RegToolHdr

$(OBJ)/RegToolHdr.o: $(OBJ)/RegToolHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module $(OBJ)/RegToolHdr.h
	$(CC) $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $@ $<

$(WORK)/RegTool.elf: $(OBJ)/RegToolHdr.o $(OBJ)/module.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/RegToolHdr.o \
	      $(OBJ)/module.o $(LIBRARIES) $(LIBGCC)

$(WORK)/RegTool: $(WORK)/RegTool.elf
	$(BIN)/modlink -o $@ $<

clean:
	rm -rf $(WORK)
