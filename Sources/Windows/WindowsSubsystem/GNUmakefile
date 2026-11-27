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
# WindowsSubsystem: Windows ARM64 programs run by Wine (Doc.Plans.
# WindowsSubsystem; ReadMe).  The module and its Messages in ResourceFS.

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module types
HEADERS  := types
OBJECTS  := $(OBJ)/WindowsSubsystemHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/WindowsSubsystem

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/WindowsSubsystemHdr.s $(OBJ)/WindowsSubsystemHdr.h &: cmhg/WindowsSubsystemHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WindowsSubsystemHdr.s -d $(OBJ)/WindowsSubsystemHdr.h cmhg/WindowsSubsystemHdr

$(OBJ)/WindowsSubsystemHdr.o: $(OBJ)/WindowsSubsystemHdr.s
	$(AS) -o $@ $<

# The headers in h/ are included as "types.h".
$(OBJ)/inc/%.h: h/%
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/WindowsSubsystemHdr.h $(addprefix $(OBJ)/inc/,$(addsuffix .h,$(HEADERS))) | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/WindowsSubsystem.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/WindowsSubsystem: $(WORK)/WindowsSubsystem.elf | tools
	$(BIN)/modlink -o $@ $<

RES_NAME  := WindowsSubsystem
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
