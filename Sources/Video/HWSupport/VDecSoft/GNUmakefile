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
# VDecSoft: VideoDecode's software H.264 engine (Doc.Plans.VideoEngines
# 4): c.module (the engine, its sessions and worker), c.swh264 (OpenH264's
# decoder, built with the SIMD registers: called only inside a claim) and
# Sources.Lib.openh264's archives, built as any module is (cmhg,
# KernelLib, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/VDecSoft
#   gmake test     the host test (test/GNUmakefile: GStreamer's streams)
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS     := ../../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
OH264     := ../../../Lib/openh264
VDEC      := ../VideoDecode
WORK      := work
OBJ       := $(WORK)/o
OBJECTS   := $(OBJ)/VDecSoftHdr.o $(OBJ)/module.o $(OBJ)/swh264.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc
OH_INC    := -I$(OH264)/upstream/codec/api/wels

LIBRARIES := $(OH264)/$(WORK)/libopenh264dec.a $(OH264)/$(WORK)/libopenh264common.a \
             $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/VDecSoft

# Our headers, and VideoDecode's engine interface with the parsers' headers it names.
headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(VDEC))

libraries:
	@$(MAKE) -s -C $(KERNELLIB)
	@$(MAKE) -s -C $(OH264)

$(LIBRARIES): libraries

tools:
	@$(MAKE) -s -C $(TOOLS)

$(OBJ)/VDecSoftHdr.s $(OBJ)/VDecSoftHdr.h &: cmhg/VDecSoftHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VDecSoftHdr.s -d $(OBJ)/VDecSoftHdr.h cmhg/VDecSoftHdr

$(OBJ)/VDecSoftHdr.o: $(OBJ)/VDecSoftHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module $(OBJ)/VDecSoftHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# Called only inside a claim of the SIMD unit (c.module).
$(OBJ)/swh264.o: c/swh264 | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(SIMD_CFLAGS) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc $(OH_INC) -x c -c -o $@ $<

$(WORK)/VDecSoft.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) \
	      $(OH264)/$(WORK)/libopenh264dec.a $(OH264)/$(WORK)/libopenh264common.a \
	      $(KERNELLIB)/$(WORK)/libkernellib.a $(LIBGCC)

$(WORK)/VDecSoft: $(WORK)/VDecSoft.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
