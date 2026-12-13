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
# VEncMMAL: the VideoCore IV (MMAL) encode engine (Doc.Plans.VideoEngines),
# built as any module is.  The engine record is VideoEncode's h.vencengine
# (its headers target exports it, with VideoDecode's h.vdecengine).
#
#   gmake          build work/VEncMMAL
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
VDEC     := ../VideoDecode
VENC     := ../VideoEncode
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module vcenc shim
SHARED   :=
OBJECTS  := $(OBJ)/VEncMMALHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES) $(SHARED)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(VENC)/$(WORK)/inc -I$(VDEC)/$(WORK)/inc -I$(KERNELLIB)/work/inc

LIBRARIES := $(KERNELLIB)/work/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VEncMMAL

headers:
	$(call link_headers,$(WORK)/inc)
	@$(MAKE) -s -C $(VDEC) headers
	@$(MAKE) -s -C $(VENC) headers

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/work/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VEncMMALHdr.s $(OBJ)/VEncMMALHdr.h &: cmhg/VEncMMALHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/work/inc -o $(OBJ)/VEncMMALHdr.s -d $(OBJ)/VEncMMALHdr.h cmhg/VEncMMALHdr

$(OBJ)/VEncMMALHdr.o: $(OBJ)/VEncMMALHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(wildcard h/*) $(wildcard $(VDEC)/h/*) $(wildcard $(VENC)/h/*) $(OBJ)/VEncMMALHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VEncMMAL.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VEncMMAL: $(WORK)/VEncMMAL.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
