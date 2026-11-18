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
# The native Configure plug-ins (ReadMe): work/Configure/!<name>, for
# !Boot.RO800Hook.Res.Configure (Tools.mkboot puts them there).

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

WORK     := work
OBJ      := $(WORK)/o
OUT      := $(WORK)/Configure
WIFI     := ../../../Networking/WiFi
BT       := ../../../HWSupport/Bluetooth
TRYBOOT  := ../../../Programmer/TryBoot

.PHONY: all clean
.SECONDARY:

all: $(OUT)/!BootLoader/!RunImage,e1f $(OUT)/!UnixSetup/!RunImage,e1f \
     $(OUT)/!UsersSetup/!RunImage,e1f $(WORK)/stubs $(WORK)/lockstub $(WORK)/iconsdone

$(WORK)/inc/plugin.h: h/plugin
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(WORK)/inc/plugin.h $(SDK_LIBC)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/res/BootLoader/Templates $(WORK)/res/UnixSetup/Templates &: mkres
	@python3 -I mkres $(WORK)/res > /dev/null

# !UsersSetup's (tusersb, Doc.Plans.Users2 4.3): mkusers.
$(WORK)/res/UsersSetup/Templates: mkusers
	@python3 -I mkusers $(WORK)/res > /dev/null

define page
$(WORK)/$(1).elf: $(OBJ)/$(2).o $(OBJ)/plugin.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $$@ $(OBJ)/$(2).o $(OBJ)/plugin.o

$(OUT)/!$(1)/!RunImage,e1f: $(WORK)/$(1).elf $(WORK)/res/$(1)/Templates $(1)/!Run,feb $(1)/Messages
	@mkdir -p $(OUT)/!$(1)
	$(CROSS)strip -o $$@ $$<
	cp $(1)/!Run,feb $(1)/Messages $(WORK)/res/$(1)/Templates $(WORK)/res/$(1)/CoSprite $(OUT)/!$(1)/
	mv $(OUT)/!$(1)/CoSprite $(OUT)/!$(1)/CoSprite,ff9
	mv $(OUT)/!$(1)/Templates $(OUT)/!$(1)/Templates,fec
	mv $(OUT)/!$(1)/Messages $(OUT)/!$(1)/Messages,fff
endef
$(eval $(call page,BootLoader,bootloader))
$(eval $(call page,UnixSetup,unixsetup))
$(eval $(call page,UsersSetup,userssetup))

# The kernel's *TryBoot, which !BootLoader loads if it is not there.
# The Wi-Fi and Bluetooth entries: the ROM programs' Messages and sprites,
# so Configure lists them, and a !Run that starts the ROM's.
$(WORK)/OpenApp.elf: $(OBJ)/openapp.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/openapp.o

$(WORK)/stubs: $(WORK)/OpenApp.elf $(TRYBOOT)/$(WORK)/TryBoot WiFiSetup/!Run,feb BTSetup/!Run,feb \
              WiFiSetup/Messages BTSetup/Messages $(OUT)/!BootLoader/!RunImage,e1f
	@mkdir -p $(OUT)/!WiFiSetup $(OUT)/!BTSetup
	cp $(TRYBOOT)/$(WORK)/TryBoot $(OUT)/!BootLoader/TryBoot,ffa
	cp WiFiSetup/!Run,feb $(OUT)/!WiFiSetup/
	cp WiFiSetup/Messages $(OUT)/!WiFiSetup/Messages,fff
	cp BTSetup/!Run,feb $(OUT)/!BTSetup/
	$(CROSS)strip -o $(OUT)/!BTSetup/OpenApp,e1f $(WORK)/OpenApp.elf
	cp BTSetup/Messages $(OUT)/!BTSetup/Messages,fff
	touch $@

# The !LockSetup entry that hides 5.30's (Doc.Plans.Boot 4): it opens
# !UsersSetup, with its sprite.
$(WORK)/lockstub: LockSetup/!Run,feb LockSetup/Messages $(OUT)/!UsersSetup/!RunImage,e1f
	@mkdir -p $(OUT)/!LockSetup
	cp LockSetup/!Run,feb $(OUT)/!LockSetup/
	cp LockSetup/Messages $(OUT)/!LockSetup/Messages,fff
	cp $(OUT)/!UsersSetup/CoSprite,ff9 $(OUT)/!LockSetup/CoSprite,ff9
	touch $@

# The icons, to 5.30's standard (mkicons): each page's CoSprite, CoSprite22
# and CoSprite11, over what mkres made, and the Users one for !LockSetup.
$(WORK)/icons/BootLoader/CoSprite11: mkicons
	@python3 -I mkicons $(WORK)/icons > /dev/null

$(WORK)/iconsdone: $(WORK)/icons/BootLoader/CoSprite11 $(WORK)/stubs $(WORK)/lockstub \
                   $(OUT)/!BootLoader/!RunImage,e1f $(OUT)/!UnixSetup/!RunImage,e1f \
                   $(OUT)/!UsersSetup/!RunImage,e1f
	for p in BootLoader UnixSetup UsersSetup WiFiSetup BTSetup; do \
	  for s in CoSprite CoSprite22 CoSprite11; do \
	    cp $(WORK)/icons/$$p/$$s $(OUT)/!$$p/$$s,ff9 || exit 1; done; done
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/UsersSetup/$$s $(OUT)/!LockSetup/$$s,ff9; done
	touch $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
