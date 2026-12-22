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
# RKLoader: *RKLoader <device> <sector> <count> <file>, read only.
#
#   gmake          build work/RKLoader
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/RKLoaderHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/RKLoader

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/RKLoaderHdr.s $(OBJ)/RKLoaderHdr.h &: cmhg/RKLoaderHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RKLoaderHdr.s -d $(OBJ)/RKLoaderHdr.h cmhg/RKLoaderHdr

$(OBJ)/RKLoaderHdr.o: $(OBJ)/RKLoaderHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/RKLoaderHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/RKLoader.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/RKLoader: $(WORK)/RKLoader.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
