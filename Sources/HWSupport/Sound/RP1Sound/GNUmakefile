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
# RP1Sound: sound on the Pi 5 header's I2S, RP1's I2S0 and DMA controller (c.module).
# any module is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/RP1Sound
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module axidma dwi2s
OBJECTS  := $(OBJ)/RP1SoundHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/RP1Sound

headers:
	$(call link_headers,$(WORK)/inc,../Common)
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/RP1SoundHdr.s $(OBJ)/RP1SoundHdr.h &: cmhg/RP1SoundHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RP1SoundHdr.s -d $(OBJ)/RP1SoundHdr.h cmhg/RP1SoundHdr

$(OBJ)/RP1SoundHdr.o: $(OBJ)/RP1SoundHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/rp1sound $(OBJ)/RP1SoundHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/RP1Sound.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/RP1Sound: $(WORK)/RP1Sound.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
