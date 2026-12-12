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
# HDMI1Display: the Pi 5's second HDMI port as a further display
# (Doc.Plans.Pi5Display 8).
#
#   gmake          build work/HDMI1Display
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := hdmi1
OBJECTS  := $(OBJ)/HDMI1DisplayHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/HDMI1Display

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/HDMI1DisplayHdr.s $(OBJ)/HDMI1DisplayHdr.h &: cmhg/HDMI1DisplayHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/HDMI1DisplayHdr.s -d $(OBJ)/HDMI1DisplayHdr.h cmhg/HDMI1DisplayHdr

$(OBJ)/HDMI1DisplayHdr.o: $(OBJ)/HDMI1DisplayHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/HDMI1DisplayHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/HDMI1Display.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/HDMI1Display: $(WORK)/HDMI1Display.elf | tools
	$(BIN)/modlink -o $@ $<

clean:
	rm -rf $(WORK)
