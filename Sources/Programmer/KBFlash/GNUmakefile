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
# KBFlash: *KBFlash, the Pinebook Pro keyboard and touchpad firmware updater.
#
#   gmake          build work/KBFlash (in the RK3399 ROM; Configure's Board page also carries a copy)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/KBFlashHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/KBFlash

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/KBFlashHdr.s $(OBJ)/KBFlashHdr.h &: cmhg/KBFlashHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/KBFlashHdr.s -d $(OBJ)/KBFlashHdr.h cmhg/KBFlashHdr

$(OBJ)/KBFlashHdr.o: $(OBJ)/KBFlashHdr.s
	$(AS) -o $@ $<

# The SWIs' numbers and values (h.kbflash), which Configure's Board page
# copies too.
$(OBJ)/kbflash.h: h/kbflash
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/KBFlashHdr.h $(OBJ)/kbflash.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/KBFlash.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/KBFlash: $(WORK)/KBFlash.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
