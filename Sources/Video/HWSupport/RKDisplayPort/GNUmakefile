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
#
# RKDisplayPort: the Pinebook Pro's USB-C DisplayPort output's link
# (Doc.Plans.Displays 6.4).  gmake test runs c.cdndp against a fake
# firmware on the host (and checks Resources/dptx's header).
#
# Resources/dptx is Rockchip's rockchip/dptx.bin from linux-firmware
# (version 3.1, 98320 bytes, sha256 203c5f06...e20b), unmodified, under
# Resources/LICENCE (LICENCE.rockchip: binary redistribution permitted
# with the notice; no reverse engineering).

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module cdndp screen
OBJECTS  := $(OBJ)/RKDisplayPortHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/RKDisplayPort

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/RKDisplayPortHdr.s $(OBJ)/RKDisplayPortHdr.h &: cmhg/RKDisplayPortHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RKDisplayPortHdr.s -d $(OBJ)/RKDisplayPortHdr.h cmhg/RKDisplayPortHdr

$(OBJ)/RKDisplayPortHdr.o: $(OBJ)/RKDisplayPortHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/RKDisplayPortHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := RKDisplayPort
RES_FILES :=
RES_EXTRA := Resources/dptx Resources.RKDisplayPort.dptx Resources/LICENCE Resources.RKDisplayPort.LICENCE
include $(TOOLS)/mk/resources.mk

$(WORK)/RKDisplayPort.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/RKDisplayPort: $(WORK)/RKDisplayPort.elf | tools
	$(BIN)/modlink -o $@ $<

HOSTCC   ?= cc
HOSTINC  := $(WORK)/hostinc

test:
	@mkdir -p $(HOSTINC)
	@ln -sf "$$(pwd)/h/cdndp" $(HOSTINC)/cdndp.h
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror -Wshadow -I$(HOSTINC) -x c c/cdndp \
	      test/c/hosttest -o $(WORK)/hosttest
	$(WORK)/hosttest Resources/dptx

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
