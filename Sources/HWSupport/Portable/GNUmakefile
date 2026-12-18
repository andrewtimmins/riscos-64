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
# Portable, battery management (RISC OS 5's PortableHAL in C, on HAL_BMU): a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/Portable
#   gmake test     the host test of c.bmu
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module bmu sleep
OBJECTS  := $(OBJ)/PortableHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/Portable

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PortableHdr.s $(OBJ)/PortableHdr.h &: cmhg/PortableHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PortableHdr.s -d $(OBJ)/PortableHdr.h cmhg/PortableHdr

$(OBJ)/PortableHdr.o: $(OBJ)/PortableHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/bmu h/sleep $(OBJ)/PortableHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# !Power, the battery on the icon bar (App: c.power, mkapp, Resources),
# in Apps as !WiFi is (Networking.WiFi): a program at &8000 on CLib, its
# Templates and sprites made by mkapp, its Messages, !Boot, !Run and !Help,
# carried in ResourceFS as Resources.!Power and started by *Desktop_Power.
$(OBJ)/sdk/%.o: App/c/% h/powerrule $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/PowerTask: $(OBJ)/sdk/power.o $(OBJ)/sdk/powerrule.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/power.o $(OBJ)/sdk/powerrule.o

$(WORK)/PowerApp,e1f: $(WORK)/PowerTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 &: App/mkapp $(TOOLS)/mk/wimpgrid.py \
                                   ../../SystemRes/DesktopBoot/Configure/mkicons
	@mkdir -p $(WORK)
	@python3 App/mkapp $(WORK)/Templates $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 > /dev/null

RES_NAME  := Portable
RES_FILES :=
RES_EXTRA := $(WORK)/PowerApp,e1f Resources.!Power.PowerApp \
             App/Resources/!Run,feb Resources.!Power.!Run \
             App/Resources/!Boot,feb Resources.!Power.!Boot \
             App/Resources/Messages Resources.!Power.Messages \
             App/Resources/!Help Resources.!Power.!Help \
             $(WORK)/Sprites,ff9 Resources.!Power.!Sprites \
             $(WORK)/Sprites11,ff9 Resources.!Power.!Sprites11 \
             $(WORK)/Templates Resources.!Power.Templates
include $(TOOLS)/mk/resources.mk

$(WORK)/Portable.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Portable: $(WORK)/Portable.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
