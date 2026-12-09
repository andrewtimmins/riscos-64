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
# DDEUtils: throwback and the long command line, RISC OS's published
# DDEUtils interface (ReadMe).  The module and its Messages in ResourceFS.
#
#   gmake            build work/DDEUtils
#   gmake test-host  c.throwback on the host (test.throwback)

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module throwback selftest
HEADERS  := throwback
OBJECTS  := $(OBJ)/DDEUtilsHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE test-host
.SECONDARY:

all: $(WORK)/DDEUtils

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/DDEUtilsHdr.s $(OBJ)/DDEUtilsHdr.h &: cmhg/DDEUtilsHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DDEUtilsHdr.s -d $(OBJ)/DDEUtilsHdr.h cmhg/DDEUtilsHdr

$(OBJ)/DDEUtilsHdr.o: $(OBJ)/DDEUtilsHdr.s
	$(AS) -o $@ $<

# The headers in h/ are included as "throwback.h".
$(OBJ)/inc/%.h: h/%
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/DDEUtilsHdr.h $(addprefix $(OBJ)/inc/,$(addsuffix .h,$(HEADERS))) | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/DDEUtils.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/DDEUtils: $(WORK)/DDEUtils.elf | tools
	$(BIN)/modlink -o $@ $<

RES_NAME  := DDEUtils
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

# The messages' blocks and the command line on the host (test.throwback).
HOSTCC   ?= cc
HOST     := $(WORK)/host

test-host: $(HOST)/throwback
	$(HOST)/throwback

$(HOST)/throwback: c/throwback c/selftest h/throwback test/throwback
	@mkdir -p $(HOST)/inc
	@ln -sf ../../../h/throwback $(HOST)/inc/throwback.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(HOST)/inc \
	          -DTB_HOST -x c c/throwback -x c c/selftest -x c test/throwback -o $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
