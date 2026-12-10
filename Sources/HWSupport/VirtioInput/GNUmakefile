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
# VirtioInput: the virtio input driver (Doc.Plans.Hypervisor 7.1): a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/VirtioInput
#   gmake test     the host test of the controller code (test)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/VirtioInputHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/virtio.shared.o $(OBJ)/keymap.usb.o $(OBJ)/inputmerge.usb.o

VIRTIO   := ../Virtio
USB      := ../USB
CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/VirtioInput

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(VIRTIO))
	$(call link_headers,$(WORK)/inc,$(USB))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VirtioInputHdr.s $(OBJ)/VirtioInputHdr.h &: cmhg/VirtioInputHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VirtioInputHdr.s -d $(OBJ)/VirtioInputHdr.h cmhg/VirtioInputHdr

$(OBJ)/VirtioInputHdr.o: $(OBJ)/VirtioInputHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/VirtioInputHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.shared.o: $(VIRTIO)/c/% | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.usb.o: $(USB)/c/% | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VirtioInput.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VirtioInput: $(WORK)/VirtioInput.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
