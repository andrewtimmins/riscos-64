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
# VirtioBlk: the virtio block driver (Doc.Plans.Hypervisor 7.5): a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/VirtioBlk
#   gmake test     the host test of the controller code (test)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/VirtioBlkHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/virtio.shared.o

VIRTIO   := ../Virtio
CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/VirtioBlk

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(VIRTIO))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VirtioBlkHdr.s $(OBJ)/VirtioBlkHdr.h &: cmhg/VirtioBlkHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VirtioBlkHdr.s -d $(OBJ)/VirtioBlkHdr.h cmhg/VirtioBlkHdr

$(OBJ)/VirtioBlkHdr.o: $(OBJ)/VirtioBlkHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/VirtioBlkHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.shared.o: $(VIRTIO)/c/% | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VirtioBlk.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VirtioBlk: $(WORK)/VirtioBlk.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
