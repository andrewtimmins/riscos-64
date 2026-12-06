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
SOURCES  := module accounts session environ worker selftest runas sudoers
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
$(WORK)/LoginTask: $(OBJ)/sdk/login.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/login.o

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
$(OBJ)/sdk/%.o: c/% $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -x c -c -o $@ $<

$(WORK)/bin/%,e1f: $(OBJ)/sdk/%.o $(SDK_LIBS)
	@mkdir -p $(WORK)/bin
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/$*.elf $<
	$(CROSS)strip -o $@ $(WORK)/$*.elf

# sudo (c.sudo, Doc.Plans.RunAs) likewise, over Users_Sudo.
all: $(WORK)/bin/passwd,e1f $(WORK)/bin/su,e1f $(WORK)/bin/sudo,e1f $(WORK)/bin/usersmigrate,e1f

RES_NAME  := Users
RES_FILES := Messages
RES_EXTRA := $(WORK)/Login,e1f Resources.Users.Login \
             $(WORK)/RunAs,e1f Resources.Users.RunAs \
             $(WORK)/Templates,fec Resources.Users.Templates \
             $(WORK)/Sprites,ff9 Resources.Users.Sprites
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

# The sudoers parser on the host (test/sudoers): gmake test-host.
HOSTCC ?= cc
test-host: $(WORK)/host/sudoers
	$(WORK)/host/sudoers

$(WORK)/host/sudoers: c/sudoers h/sudoers test/sudoers
	@mkdir -p $(WORK)/host/inc
	@ln -sf ../../../h/sudoers $(WORK)/host/inc/sudoers.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/sudoers -x c test/sudoers -o $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
