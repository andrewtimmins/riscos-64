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
# FSExtend: the filing system extension interface (Doc.Plans.FSExtensions).
#
#   gmake          build work/FSExtend
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module describe check fsxevents
HEADERS  := fsxint fsxevents
OBJECTS  := $(OBJ)/FSExtendHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/FSExtend

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FSExtendHdr.s $(OBJ)/FSExtendHdr.h &: cmhg/FSExtendHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FSExtendHdr.s -d $(OBJ)/FSExtendHdr.h cmhg/FSExtendHdr

$(OBJ)/FSExtendHdr.o: $(OBJ)/FSExtendHdr.s
	$(AS) -o $@ $<

$(OBJ)/inc/%.h: h/%
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/FSExtendHdr.h $(addprefix $(OBJ)/inc/,$(addsuffix .h,$(HEADERS))) | libraries
	$(CC) $(CFLAGS) -MMD -MF $(OBJ)/$*.d -x c -c -o $@ $<

$(WORK)/FSExtend.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/FSExtend: $(WORK)/FSExtend.elf | tools
	$(BIN)/modlink -o $@ $<

RES_NAME  := FSExtend
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

# The host test of the file events' matching and filter (c.fsxevents).
$(WORK)/eventtest: test/c/eventtest c/fsxevents h/fsxevents
	@mkdir -p $(WORK)/hostinc
	cp h/fsxevents $(WORK)/hostinc/fsxevents.h
	cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/hostinc -o $@ \
	   -x c test/c/eventtest -x c c/fsxevents

test: $(WORK)/eventtest
	$(WORK)/eventtest

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
