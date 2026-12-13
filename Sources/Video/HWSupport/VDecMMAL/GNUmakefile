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
# VDecMMAL: the VideoCore IV (MMAL) decode engine (Doc.Plans.VideoEngines),
# built as any module is.  The picture structures it takes are
# VideoDecode's (its headers target exports them).
#
#   gmake          build work/VDecMMAL
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
VDEC     := ../VideoDecode
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module vcengine shim
SHARED   :=
OBJECTS  := $(OBJ)/VDecMMALHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES) $(SHARED)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(VDEC)/$(WORK)/inc -I$(KERNELLIB)/work/inc

LIBRARIES := $(KERNELLIB)/work/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VDecMMAL

headers:
	$(call link_headers,$(WORK)/inc)
	@$(MAKE) -s -C $(VDEC) headers

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/work/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VDecMMALHdr.s $(OBJ)/VDecMMALHdr.h &: cmhg/VDecMMALHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/work/inc -o $(OBJ)/VDecMMALHdr.s -d $(OBJ)/VDecMMALHdr.h cmhg/VDecMMALHdr

$(OBJ)/VDecMMALHdr.o: $(OBJ)/VDecMMALHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(wildcard h/*) $(wildcard $(VDEC)/h/*) $(OBJ)/VDecMMALHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VDecMMAL.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VDecMMAL: $(WORK)/VDecMMAL.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
