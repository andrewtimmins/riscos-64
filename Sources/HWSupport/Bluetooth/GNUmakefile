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
# Bluetooth, the Pi 3B+'s BCM43455 Bluetooth and a host stack
# (Doc.Interface.Bluetooth): a module, built as any module is (cmhg, the
# C library, GNU ld with Tools.mk.module/ld, then modlink), with its
# Messages, the chip's patch and its licence in ResourceFS.  The key map
# is the USB driver's (HWSupport.USB c.keymap), built again here.
#
#   gmake          build work/Bluetooth
#   gmake test     the host's own tests of the parts that need no chip
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
USB      := ../USB
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module os uart uartdw h4 hci bcm conn connect inquiry pair store storeline storeset l2cap sdp hid hidparse keyboard mouse selftest diag crypto le smp gatt hog sbc avdtp a2dp avrcp watch rfcomm at msbc sco hfp voice spp sppmap audiopref ldacenc lc3codec blemidi midiport obex opp bnep pan usbhci usbhciasm usbfw a2dpcodec aptx aptxtables aptxa2dp
OBJECTS  := $(OBJ)/BluetoothHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/keymap.o $(OBJ)/resources.s.o

# The vendored codecs (Doc.Plans.BluetoothFull 3), floating point, built
# with SIMD_CFLAGS and called only inside OS_SIMD claims (c.ldacenc): Sony's
# libldac from AOSP (its three files that include the rest), Apache 2.0.
LDAC     := ../../Lib/libldac/upstream
LC3      := ../../Lib/liblc3/upstream
LC3_SOURCES := attdet bits bwdet energy lc3 ltpf mdct plc sns spec tables tns
CODEC_OBJECTS := $(OBJ)/ldac/ldaclib.o $(OBJ)/ldac/ldacBT.o $(OBJ)/ldac/ldacBT_abr.o \
                 $(addprefix $(OBJ)/lc3/,$(addsuffix .o,$(LC3_SOURCES)))
CODEC_CFLAGS  := $(filter-out -Werror -Wshadow -Wstrict-prototypes -Wextra,$(SIMD_CFLAGS)) -fno-math-errno -w \
                 -Icodecinc -I$(KERNELLIB)/$(WORK)/inc
OBJECTS  += $(CODEC_OBJECTS)

SOUND    := ../Sound/Common
CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc -I$(WORK)/usbinc -I$(WORK)/soundinc -I$(WORK)/dciinc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/Bluetooth

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/usbinc,$(USB))
	$(call link_headers,$(WORK)/soundinc,$(SOUND))
	$(call link_headers,$(WORK)/dciinc,../../Networking/DCI)
	@ln -sf $(abspath ../../SystemRes/DesktopBoot/Configure/h/uipage) $(WORK)/inc/uipage.h
	@ln -sf $(abspath ../../SystemRes/DesktopBoot/Configure/h/plugin) $(WORK)/inc/plugin.h

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/BluetoothHdr.s $(OBJ)/BluetoothHdr.h &: cmhg/BluetoothHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BluetoothHdr.s -d $(OBJ)/BluetoothHdr.h cmhg/BluetoothHdr

$(OBJ)/BluetoothHdr.o: $(OBJ)/BluetoothHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/BluetoothHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/ldac/%.o: $(LDAC)/src/%.c | libraries headers
	@mkdir -p $(OBJ)/ldac
	$(CC) $(CODEC_CFLAGS) -I$(LDAC)/inc -I$(LDAC)/src -I$(LDAC)/abr/inc -c -o $@ $<

$(OBJ)/ldac/ldacBT_abr.o: $(LDAC)/abr/src/ldacBT_abr.c | libraries headers
	@mkdir -p $(OBJ)/ldac
	$(CC) $(CODEC_CFLAGS) -I$(LDAC)/inc -I$(LDAC)/src -I$(LDAC)/abr/inc -c -o $@ $<

$(OBJ)/ldacenc.o: CFLAGS += -I$(LDAC)/inc -I$(LDAC)/abr/inc

# Google's liblc3, Apache 2.0, every file of src/.
$(OBJ)/lc3/%.o: $(LC3)/src/%.c | libraries headers
	@mkdir -p $(OBJ)/lc3
	$(CC) $(CODEC_CFLAGS) -I$(LC3)/include -I$(LC3)/src -c -o $@ $<

$(OBJ)/lc3codec.o: CFLAGS += -I$(LC3)/include

$(OBJ)/keymap.o: $(USB)/c/keymap $(OBJ)/BluetoothHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The Messages in ResourceFS are the Messages with the CmdHelp after
# them (BuildSys Makefiles.CModule, resources_cmdhelp), as VNCServer's.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

# !Bluetooth, the desktop's front end (Desktop.front): a program built on
# CLib (Tools.mk.sdk/mk) at &8000, stripped and typed &E1F
# by its name (Tools.resgen), with its Templates and sprites made by
# Desktop.mkres, all in ResourceFS as Resources.!Bluetooth, which is where the
# Apps icon shows it.
#
# Since 22/12/2026 !RunImage is the panel (Desktop.app, Desktop.panel), made
# as !WiFi's is (Networking.WiFi c.app): Configure's c.plugin runs it, its
# c.uikit and c.uipage make the panel's icons; Desktop.front, the devices
# window, is Resources.!Bluetooth.Devices, the panel's Bluetooth settings.
CFG      := ../../SystemRes/DesktopBoot/Configure
APP_HDRS := Desktop/panel.h $(CFG)/h/plugin $(CFG)/h/uipage
$(OBJ)/sdk/%.o: Desktop/%.c $(OBJ)/BluetoothHdr.h $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(OBJ) -IDesktop -c -o $@ $<
$(OBJ)/sdk/app.o $(OBJ)/sdk/panel.o: $(APP_HDRS)
$(OBJ)/sdk/plugin.o: $(CFG)/c/plugin $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/uikit.o: $(CFG)/c/uikit $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/uipage.o: $(CFG)/c/uipage $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
APP_OBJS := $(OBJ)/sdk/app.o $(OBJ)/sdk/panel.o $(OBJ)/sdk/plugin.o $(OBJ)/sdk/uikit.o $(OBJ)/sdk/uipage.o

$(WORK)/AppTask: $(APP_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(APP_OBJS)

$(WORK)/App,e1f: $(WORK)/AppTask
	$(CROSS)strip -o $@ $<

$(WORK)/FrontTask: $(OBJ)/sdk/front.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/front.o

$(WORK)/Front,e1f: $(WORK)/FrontTask
	$(CROSS)strip -o $@ $<

$(WORK)/SetupTask: $(OBJ)/sdk/setup.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/setup.o

$(WORK)/Setup,e1f: $(WORK)/SetupTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates $(WORK)/Sprites,ff9 &: Desktop/mkres $(wildcard Desktop/Art/*.png) ../../../Tools/mk/wimpgrid.py \
                                   ../../SystemRes/DesktopBoot/Configure/mkicons
	@mkdir -p $(WORK)
	@python3 Desktop/mkres $(WORK)/Templates $(WORK)/Sprites,ff9 > /dev/null

RES_NAME  := Bluetooth
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.Bluetooth.Messages \
             firmware/BCM4345C0.hcd Resources.Bluetooth.BCM4345C0 \
             firmware/BCM43430A1.hcd Resources.Bluetooth.BCM43430A1 \
             firmware/BCM4345C5.hcd Resources.Bluetooth.BCM4345C5 \
             firmware/LICENCE.cypress Resources.Bluetooth.Licence \
             $(WORK)/App,e1f Resources.!Bluetooth.!RunImage \
             $(WORK)/Front,e1f Resources.!Bluetooth.Devices \
             Desktop/!Run,feb Resources.!Bluetooth.!Run \
             Desktop/!Boot,feb Resources.!Bluetooth.!Boot \
             $(WORK)/Sprites,ff9 Resources.!Bluetooth.!Sprites \
             $(WORK)/Templates Resources.!Bluetooth.Templates \
             Desktop/Messages Resources.!Bluetooth.Messages \
             Desktop/Art/LICENSE Resources.!Bluetooth.ArtLicence \
             $(WORK)/Setup,e1f Resources.Bluetooth.!BTSetup.!RunImage \
             Desktop/!BTRun,feb Resources.Bluetooth.!BTSetup.!Run \
             Desktop/!BTBoot,feb Resources.Bluetooth.!BTSetup.!Boot \
             $(WORK)/Sprites,ff9 Resources.Bluetooth.!BTSetup.!Sprites \
             $(WORK)/Templates Resources.Bluetooth.!BTSetup.Templates \
             Desktop/SetupMessages Resources.Bluetooth.!BTSetup.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/Bluetooth.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Bluetooth: $(WORK)/Bluetooth.elf | tools
	$(BIN)/modlink -o $@ $<

# The host's tests (test/): H4 framing, L2CAP signalling and HID reports
# through the real sources, with the OS's calls replaced.
test:
	@$(MAKE) -s -C test

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
