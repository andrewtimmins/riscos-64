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
# ADB (Doc.Plans.PhoneLink 7): an Android Debug Bridge host, RiscOS-64's
# own module from the wire protocol's published description; RSA from
# Sources.Lib.mbedTLS; USB through the USB module's client interface.
# Apps.Mirror's test proves c.adb and c.adbkey against an emulator.

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
USB       := ../USB
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module adb adbkey adbtls adbpair spake2 usbglue adbmdns adbfind
OBJECTS   := $(OBJ)/ADBHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

INCLUDES  := -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'
CFLAGS    := $(PRIVILEGED_CFLAGS) $(INCLUDES)

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/ADBHdr.h h/adb h/adbkey h/adbmod h/adbtls h/adbpair h/spake2 h/adbmdns

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/ADB

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(USB))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/ADBHdr.s $(OBJ)/ADBHdr.h &: cmhg/ADBHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/ADBHdr.s -d $(OBJ)/ADBHdr.h cmhg/ADBHdr

$(OBJ)/ADBHdr.o: $(OBJ)/ADBHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# !Mirror (Apps.Mirror), built there on the SDK and carried here in
# ResourceFS as Apps.!Mirror, with scrcpy's server and its licence.
MIRROR := ../../Apps/Mirror
# One make there, for both; not a grouped target (&:), which GNU make
# 4.3 counts as changed whenever its recipe runs: that rebuilt the
# resources and relinked the module on every make.  Each file's own time
# decides.
$(MIRROR)/work/MirrorApp,e1f: FORCE
	@$(MAKE) -s -C $(MIRROR) work/MirrorApp,e1f work/Sprites,ff9
$(MIRROR)/work/Sprites,ff9: $(MIRROR)/work/MirrorApp,e1f ;

RES_NAME  := ADB
RES_FILES :=
RES_EXTRA := $(MIRROR)/work/MirrorApp,e1f Apps.!Mirror.MirrorApp \
             $(MIRROR)/Resources/!Run,feb Apps.!Mirror.!Run \
             $(MIRROR)/Resources/!Boot,feb Apps.!Mirror.!Boot \
             $(MIRROR)/Resources/!Help Apps.!Mirror.!Help \
             $(MIRROR)/work/Sprites,ff9 Apps.!Mirror.!Sprites \
             $(MIRROR)/Resources/scrcpy-server Apps.!Mirror.scrcpy-server \
             $(MIRROR)/Resources/scrcpy-LICENCE Apps.!Mirror.scrcpy-LICENCE \
             $(MIRROR)/Resources/scrcpy-NOTICE Apps.!Mirror.scrcpy-NOTICE
include $(TOOLS)/mk/resources.mk

$(WORK)/ADB.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/ADB: $(WORK)/ADB.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
