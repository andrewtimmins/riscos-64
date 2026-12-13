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
# VideoEncode: the video encoding front end (Doc.Plans.VideoEncode and
# VideoEngines; c.module the SWIs and *VEncTest, c.v4l2 /dev/video11,
# c.engines the encoder modules' engines: VEncMMAL on the Pi 3), one build
# for every board,
# built as any module is (cmhg, the C library, GNU ld with
# Tools.mk.module/ld, then modlink).
#
#   gmake          build work/VideoEncode
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
VDEC     := ../VideoDecode
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module v4l2 rgbyuv engines
OBJECTS  := $(OBJ)/VideoEncodeHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/rgbyuv_neon.o \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(VDEC)/$(WORK)/inc -I$(KERNELLIB)/work/inc

LIBRARIES := $(KERNELLIB)/work/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VideoEncode

headers:
	$(call link_headers,$(WORK)/inc)
	@$(MAKE) -s -C $(VDEC) headers

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/work/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VideoEncodeHdr.s $(OBJ)/VideoEncodeHdr.h &: cmhg/VideoEncodeHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/work/inc -o $(OBJ)/VideoEncodeHdr.s -d $(OBJ)/VideoEncodeHdr.h cmhg/VideoEncodeHdr

$(OBJ)/VideoEncodeHdr.o: $(OBJ)/VideoEncodeHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(wildcard h/*) $(OBJ)/VideoEncodeHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The NEON conversion (c.rgbyuv), called only inside an OS_SIMD claim
# (Doc.Plans.KernelSIMD); everything else stays -mgeneral-regs-only.
$(OBJ)/rgbyuv_neon.o: c/rgbyuv h/venc | libraries headers
	$(CC) $(SIMD_CFLAGS) -DVENC_NEON -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/work/inc -x c -c -o $@ $<

# !Recorder, the screen recorder (Apps.Recorder, Doc.Plans.ScreenRecording),
# built there on the SDK and carried in ResourceFS as Apps.!Recorder (and
# in the card's $.Apps by Tools.mkdiscapps).  One rule for its four files
# (&:), so that a parallel build does not run !Recorder's make four times
# at once in the same folder (13/12/2026: the links trod on each other).
RECORDER := ../../../Apps/Recorder
$(RECORDER)/work/RecorderApp,e1f $(RECORDER)/work/Templates $(RECORDER)/work/Sprites,ff9 \
$(RECORDER)/work/Sprites11,ff9 &: FORCE
	@$(MAKE) -s -C $(RECORDER) all work/Sprites,ff9

RES_NAME  := VideoEncode
RES_FILES :=
RES_EXTRA := $(RECORDER)/work/RecorderApp,e1f Apps.!Recorder.RecorderApp \
             $(RECORDER)/Resources/!Run,feb Apps.!Recorder.!Run \
             $(RECORDER)/Resources/!Boot,feb Apps.!Recorder.!Boot \
             $(RECORDER)/Resources/Messages Apps.!Recorder.Messages \
             $(RECORDER)/Resources/!Help Apps.!Recorder.!Help \
             $(RECORDER)/work/Sprites,ff9 Apps.!Recorder.!Sprites \
             $(RECORDER)/work/Sprites11,ff9 Apps.!Recorder.!Sprites11 \
             $(RECORDER)/work/Templates Apps.!Recorder.Templates
include $(TOOLS)/mk/resources.mk

$(WORK)/VideoEncode.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VideoEncode: $(WORK)/VideoEncode.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf work work-bcm2837
