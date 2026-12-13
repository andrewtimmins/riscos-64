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
# VideoDecode: the video decoding front end (Doc.Plans.VideoDecode and
# VideoEngines; c.module, c.engines the engines, c.v4l2 /dev/video10, the
# parsers c.h264, c.hevc, c.mpeg2, c.vp8, c.vp9),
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
# One build for every board (Doc.Plans.VideoEngines): the parsers, the
# V4L2 device and the frames; the engines are modules of their own.
SOURCES  := module engines h264 h264cabac hevc mpeg2 vp8 vp8tables vp9 vp9tables v4l2 pool frames
OBJECTS  := $(OBJ)/VideoDecodeHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/work/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/work/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VideoDecode

headers:
	
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/work/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VideoDecodeHdr.s $(OBJ)/VideoDecodeHdr.h &: cmhg/VideoDecodeHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/work/inc -o $(OBJ)/VideoDecodeHdr.s -d $(OBJ)/VideoDecodeHdr.h cmhg/VideoDecodeHdr

$(OBJ)/VideoDecodeHdr.o: $(OBJ)/VideoDecodeHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(wildcard h/*) $(OBJ)/VideoDecodeHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/VideoDecode.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VideoDecode: $(WORK)/VideoDecode.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)


clean:
	rm -rf $(WORK)
