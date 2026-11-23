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
# RKSound: sound on an RK3399 I2S controller, codec and PL330 (c.module).
# any module is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/HDMIAudio
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module pl330 es8316
OBJECTS  := $(OBJ)/RKSoundHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/RKSound

headers:
	$(call link_headers,$(WORK)/inc,../Common)
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/RKSoundHdr.s $(OBJ)/RKSoundHdr.h &: cmhg/RKSoundHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RKSoundHdr.s -d $(OBJ)/RKSoundHdr.h cmhg/RKSoundHdr

$(OBJ)/RKSoundHdr.o: $(OBJ)/RKSoundHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/rksound $(OBJ)/RKSoundHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/RKSound.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/RKSound: $(WORK)/RKSound.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
