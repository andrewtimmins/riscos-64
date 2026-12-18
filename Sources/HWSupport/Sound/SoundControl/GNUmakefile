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
# SoundControl, the mixers' SWIs: a module, built as
# any module is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/SoundControl
#   gmake clean

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module
OBJECTS  := $(OBJ)/SoundControlHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/SoundControl

headers:
	$(call link_headers,$(WORK)/inc,../Common)
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SoundControlHdr.s $(OBJ)/SoundControlHdr.h &: cmhg/SoundControlHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SoundControlHdr.s -d $(OBJ)/SoundControlHdr.h cmhg/SoundControlHdr

$(OBJ)/SoundControlHdr.o: $(OBJ)/SoundControlHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/SoundControlHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/SoundControl.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/SoundControl: $(WORK)/SoundControl.elf | tools
	$(BIN)/modlink -o $@ $<

# !Volume, the volume control on the Modern icon bar (App: c.volume, mkapp,
# Resources), in Apps as !Power is (HWSupport.Portable): a program at
# &8000 on CLib, its Templates and sprites made by mkapp, carried in
# ResourceFS as Resources.!Volume and started by *Desktop_Volume.
$(OBJ)/sdk/%.o: App/c/% $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/VolumeTask: $(OBJ)/sdk/volume.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/volume.o

$(WORK)/VolumeApp,e1f: $(WORK)/VolumeTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 &: App/mkapp $(TOOLS)/mk/wimpgrid.py
	@mkdir -p $(WORK)
	@python3 App/mkapp $(WORK)/Templates $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 > /dev/null

RES_NAME  := SoundCtrl
RES_FILES := Messages
RES_EXTRA := $(WORK)/VolumeApp,e1f Resources.!Volume.VolumeApp \
             App/Resources/!Run,feb Resources.!Volume.!Run \
             App/Resources/!Boot,feb Resources.!Volume.!Boot \
             App/Resources/Messages Resources.!Volume.Messages \
             App/Resources/!Help Resources.!Volume.!Help \
             $(WORK)/Sprites,ff9 Resources.!Volume.!Sprites \
             $(WORK)/Sprites11,ff9 Resources.!Volume.!Sprites11 \
             $(WORK)/Templates Resources.!Volume.Templates
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
