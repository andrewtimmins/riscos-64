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
# A territory module (Internat.Territory.TerritoryModule), for the
# territory TERRITORY, as the original's Makefile builds one for
# COMPONENT (!MkUK: COMPONENT=UK): the module titled with the territory's
# name, its data from h.<TERRITORY>, and its Messages, the territory's
# Resources.<TERRITORY>.Territory with the locale's Messages after them
# (the original's resources_custom: FAPPEND), given to ResourceFS as
# Resources.<TERRITORY>.Messages.  Only the UK's data is ported so far.
#
#   gmake          build work/UK
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TERRITORY ?= UK

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc \
            -DTERRITORY_DATA='"$(TERRITORY).h"'

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

OBJECTS  := ModHead Entries Tables DateTime Transform UTF8
HEADERS  := Territory $(TERRITORY)

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/$(TERRITORY)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/TerritoryHdr.s $(OBJ)/TerritoryHdr.h &: cmhg/TerritoryHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/TerritoryHdr.s -d $(OBJ)/TerritoryHdr.h cmhg/TerritoryHdr

$(OBJ)/TerritoryHdr.o: $(OBJ)/TerritoryHdr.s
	$(AS) -o $@ $<

$(OBJ)/inc/%.h: h/%
	@mkdir -p $(dir $@)
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/TerritoryHdr.h $(addprefix $(OBJ)/inc/,$(addsuffix .h,$(HEADERS))) | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Messages: Resources/$(TERRITORY)/Territory Resources/UK/Messages
	@mkdir -p $(WORK)
	cat Resources/$(TERRITORY)/Territory Resources/UK/Messages > $@

RES_NAME  := $(TERRITORY)
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.$(TERRITORY).Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/$(TERRITORY).elf: $(OBJ)/TerritoryHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(OBJECTS))) \
                          $(OBJ)/resources.s.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/TerritoryHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(OBJECTS))) \
	      $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/$(TERRITORY): $(WORK)/$(TERRITORY).elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
