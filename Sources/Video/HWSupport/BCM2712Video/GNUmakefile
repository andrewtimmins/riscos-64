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
# BCM2712Video: BCMVideo's source (Video.HWSupport.BCMVideo) built again for
# the Raspberry Pi 5, as RKVideo is for the RK3399 (Doc.Plans.Pi5Display
# 5.2): GPU mode changes on (a VIDC list's timings are a real mode change
# through OS_Screen 16 and HAL_VideoSetMode; ScreenModes reads the monitor's
# EDID), and nothing done unless HAL_VideoHVS 0 says the HAL drives the
# display (VIDEO_NEEDS_HAL_DISPLAY).  The module's title is BCMVideo.

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
BCM      := ../BCMVideo
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := bcmvideo gvoverlay nightlight
OBJECTS  := $(OBJ)/BCMVideoHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc \
            '-DVIDEO_MODULE_NAME="BCMVideo"' '-DVIDEO_DRIVER_NAME="HVS"' \
            '-DVIDEO_HARDWARE_NAME="Broadcom VideoCore VII (BCM2712)"' \
            '-DVIDEO_MODE_FILE="Resources:Resources.BCMVideo.RPIMon"' '-DVIDEO_MODE_NAME="RPIMon"' \
            -DGPU_MODE=1 -DVIDEO_NEEDS_HAL_DISPLAY

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/BCMVideo

headers:
	$(call link_headers,$(WORK)/inc,$(BCM))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/BCMVideoHdr.s $(OBJ)/BCMVideoHdr.h &: cmhg/BCM2712VideoHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BCMVideoHdr.s -d $(OBJ)/BCMVideoHdr.h cmhg/BCM2712VideoHdr

$(OBJ)/BCMVideoHdr.o: $(OBJ)/BCMVideoHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: $(BCM)/c/% $(OBJ)/BCMVideoHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := BCMVideo
RES_FILES :=
RES_EXTRA := Resources/RPIMon Resources.BCMVideo.RPIMon
include $(TOOLS)/mk/resources.mk

$(WORK)/BCMVideo.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/BCMVideo: $(WORK)/BCMVideo.elf | tools
	$(BIN)/modlink -o $@ $<

clean:
	rm -rf $(WORK)

-include $(wildcard $(OBJ)/*.d)
