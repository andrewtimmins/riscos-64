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
# USB, the host controller driver: a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/BCMVideo
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := bcmvideo gvoverlay nightlight
OBJECTS  := $(OBJ)/BCMVideoHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/BCMVideo

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/BCMVideoHdr.s $(OBJ)/BCMVideoHdr.h &: cmhg/BCMVideoHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BCMVideoHdr.s -d $(OBJ)/BCMVideoHdr.h cmhg/BCMVideoHdr

$(OBJ)/BCMVideoHdr.o: $(OBJ)/BCMVideoHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/BCMVideoHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The built-in mode file (c.bcmvideo, BUILTIN_MDF), as 5.30's BCMVideo
# carries it (Resources.BCMVideo.RPIMon).
RES_NAME  := BCMVideo
RES_FILES :=
RES_EXTRA := Resources/RPIMon Resources.BCMVideo.RPIMon
include $(TOOLS)/mk/resources.mk

$(WORK)/BCMVideo.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/BCMVideo: $(WORK)/BCMVideo.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
