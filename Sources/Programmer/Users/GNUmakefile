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
# Users: log-ins, accounts and homes (Doc.Plans.Users2): a module with
# its Messages in ResourceFS (Tools.mk.resources/mk).
#
#   gmake          build work/Users
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module accounts session sesstable environ worker selftest runas sudoers adminfile fusset remote homekeys homecrypt
OBJECTS  := $(OBJ)/UsersHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE test-host
.SECONDARY:

all: $(WORK)/Users

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/UsersHdr.s $(OBJ)/UsersHdr.h &: cmhg/UsersHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/UsersHdr.s -d $(OBJ)/UsersHdr.h cmhg/UsersHdr

$(OBJ)/UsersHdr.o: $(OBJ)/UsersHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/UsersHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Users.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Users: $(WORK)/Users.elf | tools
	$(BIN)/modlink -o $@ $<

# The log-in window (c.login): a program on CLib (Tools.mk.sdk/mk), carried
# in ResourceFS as the Filer carries its own, with its Templates (mklogin).
$(WORK)/LoginTask: $(OBJ)/sdk/login.o $(OBJ)/sdk/lockwin.o $(OBJ)/sdk/paper.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/login.o $(OBJ)/sdk/lockwin.o $(OBJ)/sdk/paper.o

# First-run setup (c.firstrun), carried the same way: Paper drawing
# (c.paper) shared with the log-in window, the Theme page's file writer
# (Configure c.themefiles) and !Mirror's QR code (Apps.Mirror c.qrcode).
CONFIGURE := ../../SystemRes/DesktopBoot/Configure
MIRROR    := ../../Apps/Mirror
$(OBJ)/sdk/themefiles.o: $(CONFIGURE)/c/themefiles $(CONFIGURE)/h/themefiles $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk $(WORK)/frinc
	cp $(CONFIGURE)/h/themefiles $(WORK)/frinc/themefiles.h
	$(CC) $(SDK_CFLAGS) -I$(WORK)/frinc -x c -c -o $@ $<

$(OBJ)/sdk/qrcode.o: $(MIRROR)/c/qrcode $(MIRROR)/h/qrcode $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk $(WORK)/frinc
	cp $(MIRROR)/h/qrcode $(WORK)/frinc/qrcode.h
	$(CC) $(SDK_CFLAGS) -I$(WORK)/frinc -x c -c -o $@ $<

$(OBJ)/sdk/firstrun.o: c/firstrun $(WORK)/frinc/paper.h $(OBJ)/sdk/themefiles.o $(OBJ)/sdk/qrcode.o $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/frinc -x c -c -o $@ $<

$(WORK)/FirstRunTask: $(OBJ)/sdk/firstrun.o $(OBJ)/sdk/paper.o $(OBJ)/sdk/themefiles.o $(OBJ)/sdk/qrcode.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/firstrun.o $(OBJ)/sdk/paper.o $(OBJ)/sdk/themefiles.o $(OBJ)/sdk/qrcode.o

$(WORK)/FirstRun,e1f: $(WORK)/FirstRunTask
	$(CROSS)strip -o $@ $<

$(WORK)/Login,e1f: $(WORK)/LoginTask
	$(CROSS)strip -o $@ $<

# The Run as window (c.runaswin, Doc.Plans.RunAs), carried the same way;
# its window is the Templates file's RunAs (mklogin).
$(WORK)/RunAsTask: $(OBJ)/sdk/runaswin.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/runaswin.o

$(WORK)/RunAs,e1f: $(WORK)/RunAsTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates,fec: mklogin
	@mkdir -p $(WORK)
	python3 -I mklogin $@

# The window's picture, the RISC OS cog (mkpicture), written with Configure's mkicons.
$(WORK)/Sprites,ff9: mkpicture ../../SystemRes/DesktopBoot/Configure/mkicons \
                   ../../Video/Render/VDU/mksplash/Resources/RISCOSCog.png
	@mkdir -p $(WORK)
	python3 -I mkpicture $@

# passwd and su (c.passwd, c.su): programs on CLib for !Unix's bin, over
# the Users SWIs, so neither is set-user-ID (Images.BCM2837's boot puts
# them there).
$(WORK)/frinc/paper.h: h/paper
	@mkdir -p $(WORK)/frinc
	cp $< $@

# The lock screen's window when people may be signed in side by side
# (c.lockwin, Doc.Plans.FastUserSwitching 6.2), part of the log-in window.
$(WORK)/frinc/lockwin.h: h/lockwin
	@mkdir -p $(WORK)/frinc
	cp $< $@
$(OBJ)/sdk/login.o $(OBJ)/sdk/lockwin.o: $(WORK)/frinc/lockwin.h

$(OBJ)/sdk/%.o: c/% $(WORK)/frinc/paper.h $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/frinc -x c -c -o $@ $<

$(WORK)/bin/%,e1f: $(OBJ)/sdk/%.o $(SDK_LIBS)
	@mkdir -p $(WORK)/bin
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/$*.elf $<
	$(CROSS)strip -o $@ $(WORK)/$*.elf

# sudo (c.sudo, Doc.Plans.RunAs) likewise, over Users_Sudo.
all: $(WORK)/bin/passwd,e1f $(WORK)/bin/su,e1f $(WORK)/bin/sudo,e1f $(WORK)/bin/usersmigrate,e1f

RES_NAME  := Users
RES_FILES := Messages
RES_EXTRA := $(WORK)/Login,e1f Resources.Users.Login \
             $(WORK)/FirstRun,e1f Resources.Users.FirstRun \
             $(WORK)/RunAs,e1f Resources.Users.RunAs \
             $(WORK)/Templates,fec Resources.Users.Templates \
             $(WORK)/Sprites,ff9 Resources.Users.Sprites
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

# The sudoers parser on the host (test/sudoers): gmake test-host.
HOSTCC ?= cc
test-host: $(WORK)/host/sudoers $(WORK)/host/sesstable $(WORK)/host/remote $(WORK)/host/homekeys
	$(WORK)/host/sudoers
	$(WORK)/host/sesstable
	$(WORK)/host/remote
	$(WORK)/host/homekeys

# An encrypted home's key file (test/homekeys; Doc.Plans.FSFeatures 3.6 B5),
# on KernelLib's own ciphers.
KL_CIPHER := cipherutil sha256 sha512 blake2b argon2 aes xts chacha poly1305 adiantum fscrypt
$(WORK)/host/homekeys: c/homekeys h/homekeys test/homekeys
	@mkdir -p $(WORK)/host/inc
	@ln -sf ../../../h/homekeys $(WORK)/host/inc/homekeys.h
	@ln -sf ../../../$(KERNELLIB)/h/cipher $(WORK)/host/inc/cipher.h
	@ln -sf ../../../$(KERNELLIB)/h/fscrypt $(WORK)/host/inc/fscrypt.h
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          $(addprefix -x c $(KERNELLIB)/c/,$(KL_CIPHER)) -x c c/homekeys -x c test/homekeys -o $@

# Signing in from another computer (test/remote; Doc.Plans.RDPServer 7).
$(WORK)/host/remote: c/remote h/remote test/remote
	@mkdir -p $(WORK)/host/inc
	@ln -sf ../../../h/remote $(WORK)/host/inc/remote.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/remote -x c test/remote -o $@

# The login sessions' table (test/sesstable; Doc.Plans.FastUserSwitching).
$(WORK)/host/sesstable: c/sesstable h/sesstable h/account test/sesstable
	@mkdir -p $(WORK)/host/inc
	@ln -sf ../../../h/sesstable $(WORK)/host/inc/sesstable.h
	@ln -sf ../../../h/account $(WORK)/host/inc/account.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/sesstable -x c test/sesstable -o $@

$(WORK)/host/sudoers: c/sudoers h/sudoers test/sudoers
	@mkdir -p $(WORK)/host/inc
	@ln -sf ../../../h/sudoers $(WORK)/host/inc/sudoers.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/sudoers -x c test/sudoers -o $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
