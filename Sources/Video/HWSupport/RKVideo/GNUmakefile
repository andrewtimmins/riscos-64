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
# RKVideo: the display driver for RK3399 machines (the Pinebook Pro), on
# GraphicsV.  It is BCMVideo's source (Video.HWSupport.BCMVideo c.bcmvideo,
# c.gvoverlay) built again with the VOP's names: both drive a framestore
# the HAL describes through OS_Screen, and the RK3399's HAL takes its
# framestore over from the VOP U-Boot lit (HAL.HAL_RK3399 c.video).  The
# overlay calls find no HVS and say so.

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
            '-DVIDEO_MODULE_NAME="RKVideo"' '-DVIDEO_DRIVER_NAME="VOP"' \
            '-DVIDEO_HARDWARE_NAME="Rockchip RK3399 VOP"' \
            '-DVIDEO_MODE_FILE="Resources:Resources.RKVideo.PanelMon"' '-DVIDEO_MODE_NAME="PanelMon"' -DVIDEO_STARTUP_NATIVE \
            -DVIDEO_VSYNC_ON_DEMAND

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/RKVideo

headers:
	$(call link_headers,$(WORK)/inc,$(BCM))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# The header keeps BCMVideo's name, which the shared source includes.
$(OBJ)/BCMVideoHdr.s $(OBJ)/BCMVideoHdr.h &: cmhg/RKVideoHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BCMVideoHdr.s -d $(OBJ)/BCMVideoHdr.h cmhg/RKVideoHdr

$(OBJ)/BCMVideoHdr.o: $(OBJ)/BCMVideoHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: $(BCM)/c/% $(OBJ)/BCMVideoHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := RKVideo
RES_FILES :=
RES_EXTRA := Resources/PanelMon Resources.RKVideo.PanelMon
include $(TOOLS)/mk/resources.mk

$(WORK)/RKVideo.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/RKVideo: $(WORK)/RKVideo.elf | tools
	$(BIN)/modlink -o $@ $<

clean:
	rm -rf $(WORK)

-include $(wildcard $(OBJ)/*.d)
