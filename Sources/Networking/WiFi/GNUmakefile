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
#   gmake test     the remembered networks' host test (test/)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module sdio sdiodw chip bcdc scan join dci known networks watch ap apauth p2p group wps
# The host supplicant, Networking.Supplicant: no Broadcom's, compiled in as
# any Wi-Fi driver may (its h files linked into work/inc with the rest).
SUPP     := ../Supplicant
SUPP_SOURCES := supplicant wpacrypto p256 sae eap eaptls mschapv2
MBEDTLS  := ../../Lib/mbedTLS
OBJECTS  := $(OBJ)/WiFiHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(addprefix $(OBJ)/supp-,$(addsuffix .o,$(SUPP_SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -Ih -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/WiFi

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../DCI)
	$(call link_headers,$(WORK)/inc,$(SUPP))
	@ln -sf $(abspath ../../SystemRes/DesktopBoot/Configure/h/uipage) $(WORK)/inc/uipage.h
	@ln -sf $(abspath ../../SystemRes/DesktopBoot/Configure/h/plugin) $(WORK)/inc/plugin.h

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

$(OBJ)/%.o: c/% h/wifi h/known $(OBJ)/WiFiHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# WPS (c.wps) uses mbedTLS's bignum for its Diffie-Hellman.
$(OBJ)/wps.o: c/wps h/wifi h/known $(OBJ)/WiFiHdr.h | libraries headers
	$(CC) $(CFLAGS) -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
	      -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"' -x c -c -o $@ $<

# The Supplicant's EAP (c.eaptls) is on mbedTLS, AcornSSL's library with its
# configuration.
$(OBJ)/supp-%.o: $(SUPP)/c/% $(wildcard $(SUPP)/h/*) $(OBJ)/WiFiHdr.h | libraries headers
	$(CC) $(CFLAGS) -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
	      -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"' -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
CFG      := ../../SystemRes/DesktopBoot/Configure
APP_HDRS := h/known h/panel $(CFG)/h/plugin $(CFG)/h/uipage
$(OBJ)/sdk/%.o: c/% $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -I$(OBJ) -x c -c -o $@ $<

# !WiFi, the icon bar helper (c.app, its panel c.panel), made as
# !PhoneLink is: Configure's c.plugin runs it, the Network page's c.uikit
# and c.uipage make the panel's icons, so that it is the pages' family.
# The remembered networks are the module's (c.networks, WiFi_Networks);
# only c.known's administrator test is linked in, so the program and the
# module decide it the same way.
$(OBJ)/sdk/plugin.o: $(CFG)/c/plugin $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/uikit.o: $(CFG)/c/uikit $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/uipage.o: $(CFG)/c/uipage $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
APP_OBJS := $(OBJ)/sdk/app.o $(OBJ)/sdk/panel.o $(OBJ)/sdk/known.o $(OBJ)/sdk/plugin.o $(OBJ)/sdk/uikit.o \
            $(OBJ)/sdk/uipage.o

$(WORK)/WiFiTask: $(APP_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(APP_OBJS)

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
             Firmware/cyfmac43430-sdio.bin Resources.WiFi.Firmware43430 \
             Firmware/brcmfmac43430-sdio.txt Resources.WiFi.NVRAM43430 \
             Firmware/cyfmac43430-sdio.clm_blob Resources.WiFi.CLM43430 \
             Firmware/brcmfmac43455-sdio.AW-CM256SM.txt Resources.WiFi.NVRAMPinebookPro \
             Firmware/LICENCE.cypress Resources.WiFi.Licence \
             Firmware/brcmfmac43456-sdio.bin Resources.WiFi.Firmware43456 \
             Firmware/brcmfmac43456-sdio.clm_blob Resources.WiFi.CLM43456 \
             Firmware/LICENCE.synaptics Resources.WiFi.Licence43456 \
             $(WORK)/WiFiApp,e1f Resources.!WiFi.WiFiApp \
             Resources/App/!Run,feb Resources.!WiFi.!Run \
             Resources/App/!Boot,feb Resources.!WiFi.!Boot \
             Resources/App/Messages Resources.!WiFi.Messages \
             Resources/App/!Help Resources.!WiFi.!Help \
             $(WORK)/Sprites,ff9 Resources.!WiFi.!Sprites \
             $(WORK)/Templates Resources.!WiFi.Templates
include $(TOOLS)/mk/resources.mk

$(WORK)/WiFi.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/WiFi: $(WORK)/WiFi.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

test:
	$(MAKE) -C test
	$(MAKE) -C $(SUPP) test

clean:
	rm -rf $(WORK)
