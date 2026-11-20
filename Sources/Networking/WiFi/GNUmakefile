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
# WiFi, the Pi 3B+'s wireless chip: a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink), carrying the
# chip's firmware, NVRAM and regulatory blob as its own ResourceFS files
# (Firmware.ReadMe says where each came from and under what licence).
#
#   gmake          build work/WiFi
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module sdio chip bcdc scan join dci choices watch
OBJECTS  := $(OBJ)/WiFiHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -Ih -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/WiFi

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../DCI)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/WiFiHdr.s $(OBJ)/WiFiHdr.h &: cmhg/WiFiHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WiFiHdr.s -d $(OBJ)/WiFiHdr.h cmhg/WiFiHdr

$(OBJ)/WiFiHdr.o: $(OBJ)/WiFiHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/wifi h/choices $(OBJ)/WiFiHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% h/wifi h/choices $(OBJ)/WiFiHdr.h $(SDK_LIBC) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(OBJ) -x c -c -o $@ $<

# !WiFi, the desktop front end (c.app), in Apps as Desktop.Demo puts
# !Example there: a program at &8000 on CLib, its Templates and !Sprites made by
# mkapp, its Messages, !Boot and !Run.
$(WORK)/WiFiTask: $(OBJ)/sdk/app.o $(OBJ)/sdk/choices.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/app.o $(OBJ)/sdk/choices.o

# WiFiSetup, its Configure plug-in (c.setup), in !WiFi's directory.
$(WORK)/SetupTask: $(OBJ)/sdk/setup.o $(OBJ)/sdk/choices.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/setup.o $(OBJ)/sdk/choices.o

$(WORK)/WiFiSetup,e1f: $(WORK)/SetupTask
	$(CROSS)strip -o $@ $<

$(WORK)/WiFiApp,e1f: $(WORK)/WiFiTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates $(WORK)/Sprites,ff9 &: mkapp ../../../Tools/mk/wimpgrid.py \
                                   ../../SystemRes/DesktopBoot/Configure/mkicons
	@mkdir -p $(WORK)
	@python3 mkapp $(WORK)/Templates $(WORK)/Sprites,ff9 > /dev/null

RES_NAME  := WiFi
RES_FILES :=
RES_EXTRA := Firmware/cyfmac43455-sdio-minimal.bin Resources.WiFi.Firmware \
             Firmware/brcmfmac43455-sdio.txt Resources.WiFi.NVRAM \
             Firmware/cyfmac43455-sdio.clm_blob Resources.WiFi.CLM \
             Firmware/LICENCE.cypress Resources.WiFi.Licence \
             $(WORK)/WiFiApp,e1f Apps.!WiFi.WiFiApp \
             Resources/App/!Run,feb Apps.!WiFi.!Run \
             Resources/App/!Boot,feb Apps.!WiFi.!Boot \
             Resources/App/Messages Apps.!WiFi.Messages \
             Resources/App/!Help Apps.!WiFi.!Help \
             $(WORK)/Sprites,ff9 Apps.!WiFi.!Sprites \
             $(WORK)/Templates Apps.!WiFi.Templates \
             $(WORK)/WiFiSetup,e1f Apps.!WiFi.WiFiSetup.WiFiSetup \
             Resources/Setup/!Run,feb Apps.!WiFi.WiFiSetup.!Run \
             Resources/Setup/!Boot,feb Apps.!WiFi.WiFiSetup.!Boot \
             Resources/Setup/Messages Apps.!WiFi.WiFiSetup.Messages \
             $(WORK)/Sprites,ff9 Apps.!WiFi.WiFiSetup.!Sprites
include $(TOOLS)/mk/resources.mk

$(WORK)/WiFi.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/WiFi: $(WORK)/WiFi.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
