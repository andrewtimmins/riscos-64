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
# AHCI: the Serial ATA AHCI block driver (Doc.Plans.AHCI): a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/AHCI
#   gmake test     the host test of the controller code (test)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := ahci module
OBJECTS  := $(OBJ)/AHCIHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/AHCI

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/AHCIHdr.s $(OBJ)/AHCIHdr.h &: cmhg/AHCIHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/AHCIHdr.s -d $(OBJ)/AHCIHdr.h cmhg/AHCIHdr

$(OBJ)/AHCIHdr.o: $(OBJ)/AHCIHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/AHCIHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/AHCI.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/AHCI: $(WORK)/AHCI.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
