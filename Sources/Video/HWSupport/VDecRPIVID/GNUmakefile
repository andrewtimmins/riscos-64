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
# VDecRPIVID: the BCM2712 HEVC decode engine (Doc.Plans.VideoEngines),
# built as any module is.  The picture structures it takes are
# VideoDecode's (its headers target exports them).
#
#   gmake          build work/VDecRPIVID
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
VDEC     := ../VideoDecode
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module rpivid
SHARED   :=
OBJECTS  := $(OBJ)/VDecRPIVIDHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES) $(SHARED)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(VDEC)/$(WORK)/inc -I$(KERNELLIB)/work/inc

LIBRARIES := $(KERNELLIB)/work/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VDecRPIVID

headers:
	$(call link_headers,$(WORK)/inc)
	@$(MAKE) -s -C $(VDEC) headers

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/work/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VDecRPIVIDHdr.s $(OBJ)/VDecRPIVIDHdr.h &: cmhg/VDecRPIVIDHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/work/inc -o $(OBJ)/VDecRPIVIDHdr.s -d $(OBJ)/VDecRPIVIDHdr.h cmhg/VDecRPIVIDHdr

$(OBJ)/VDecRPIVIDHdr.o: $(OBJ)/VDecRPIVIDHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(wildcard h/*) $(wildcard $(VDEC)/h/*) $(OBJ)/VDecRPIVIDHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VDecRPIVID.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VDecRPIVID: $(WORK)/VDecRPIVID.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
