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
# VideoDecode: video decoding by the video block (Doc.Plans.VideoDecode;
# c.module, c.h264 the H.264 parsing, c.hantro the RK3399 VPU's decoder),
# built as any module is (cmhg, the C library, GNU ld with
# Tools.mk.module/ld, then modlink).
#
#   gmake          build work/VideoDecode
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module h264 h264cabac hantro v4l2
OBJECTS  := $(OBJ)/VideoDecodeHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VideoDecode

headers:
	
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VideoDecodeHdr.s $(OBJ)/VideoDecodeHdr.h &: cmhg/VideoDecodeHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VideoDecodeHdr.s -d $(OBJ)/VideoDecodeHdr.h cmhg/VideoDecodeHdr

$(OBJ)/VideoDecodeHdr.o: $(OBJ)/VideoDecodeHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/h264 h/hantro h/vdec $(OBJ)/VideoDecodeHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VideoDecode.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VideoDecode: $(WORK)/VideoDecode.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)


clean:
	rm -rf $(WORK)
