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
# The Bin module (h.bin; Doc.Interface.Discs "Keeping removed objects").
#
#   gmake          work/Bin
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module store settings vfsio
OBJECTS  := $(OBJ)/BinHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Bin

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/BinHdr.s $(OBJ)/BinHdr.h &: cmhg/BinHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BinHdr.s -d $(OBJ)/BinHdr.h cmhg/BinHdr

$(OBJ)/BinHdr.o: $(OBJ)/BinHdr.s
	$(AS) -o $@ $<

$(OBJ)/inc/bin.h: h/bin
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/inc/binswi.h: h/binswi
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/BinHdr.h $(OBJ)/inc/bin.h $(OBJ)/inc/binswi.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Bin.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Bin: $(WORK)/Bin.elf | tools
	$(BIN)/modlink -o $@ $<

clean:
	rm -rf $(WORK)

-include $(wildcard $(OBJ)/*.d)
