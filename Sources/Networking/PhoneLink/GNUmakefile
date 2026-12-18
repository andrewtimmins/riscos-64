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
# PhoneLink (Doc.Plans.PhoneLink): an Android phone linked over the
# network with the free KDE Connect app, RiscOS-64's own module written
# from the KDE Connect protocol's published description (no KDE Connect
# code).  TLS through AcornSSL (its SO_ACORNSSL_PEERCHECK, client
# certificates, CreateSession_Server, Info 7 to 9 and MakeCertificate,
# added for this).  test/ proves the protocol core against the KDE
# Connect app in an Android emulator; App/ is !PhoneLink.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module net files payload store input kdc json sha256
OBJECTS   := $(OBJ)/PhoneLinkHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

INCLUDES  := -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc
CFLAGS    := $(PRIVILEGED_CFLAGS) $(INCLUDES)

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/PhoneLinkHdr.h h/json h/kdc h/payload h/phonelink h/phonelinkapi

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/PhoneLink

# The host tests (test/GNUmakefile): the core, the payloads against a
# pretend phone, the Send window's layout.
test:
	@$(MAKE) -C test test

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,App)
	@ln -sf $(abspath ../../SystemRes/DesktopBoot/Configure/h/uipage) $(WORK)/inc/uipage.h
	@ln -sf $(abspath ../../SystemRes/DesktopBoot/Configure/h/plugin) $(WORK)/inc/plugin.h

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PhoneLinkHdr.s $(OBJ)/PhoneLinkHdr.h &: cmhg/PhoneLinkHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PhoneLinkHdr.s -d $(OBJ)/PhoneLinkHdr.h cmhg/PhoneLinkHdr

$(OBJ)/PhoneLinkHdr.o: $(OBJ)/PhoneLinkHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# !PhoneLink, the paired phone on the icon bar (App: c.phonelink, mkapp,
# Resources), as !Power is (HWSupport.Portable): a program on CLib, its
# Templates and Classic sprites made by mkapp, carried in ResourceFS as
# Resources.!PhoneLink and started by *Desktop_PhoneLink.
# !PhoneLink is made as Configure's pages are: its c.plugin, and the
# Network page's c.uikit and c.uipage making App c.devlayout's and
# c.sendlayout's icons (as Desktop.Printers is).  The headers are linked
# into work/inc by the headers rule.
CFG       := ../../SystemRes/DesktopBoot/Configure
APP_HDRS  := $(CFG)/h/plugin $(CFG)/h/uipage App/h/devpage App/h/sendpage
APP_OBJS  := $(OBJ)/sdk/phonelink.o $(OBJ)/sdk/devlayout.o $(OBJ)/sdk/sendwin.o $(OBJ)/sdk/sendlayout.o \
             $(OBJ)/sdk/plugin.o $(OBJ)/sdk/uikit.o $(OBJ)/sdk/uipage.o

$(OBJ)/sdk/%.o: App/c/% h/phonelinkapi $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/plugin.o: $(CFG)/c/plugin $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/uikit.o: $(CFG)/c/uikit $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/uipage.o: $(CFG)/c/uipage $(APP_HDRS) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/PhoneLinkTask: $(APP_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(APP_OBJS)

$(WORK)/PhoneLinkApp,e1f: $(WORK)/PhoneLinkTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates,fec $(WORK)/Sprites,ff9 &: App/mkapp $(TOOLS)/mk/wimpgrid.py
	@mkdir -p $(WORK)
	@python3 App/mkapp $(WORK)/Templates,fec $(WORK)/Sprites,ff9 > /dev/null

RES_NAME  := PhoneLink
RES_FILES :=
RES_EXTRA := $(WORK)/PhoneLinkApp,e1f Resources.!PhoneLink.PhoneLinkApp \
             App/Resources/!Run,feb Resources.!PhoneLink.!Run \
             App/Resources/!Boot,feb Resources.!PhoneLink.!Boot \
             App/Resources/!Help Resources.!PhoneLink.!Help \
             App/Resources/Messages Resources.!PhoneLink.Messages \
             $(WORK)/Sprites,ff9 Resources.!PhoneLink.!Sprites \
             $(WORK)/Sprites,ff9 Resources.!PhoneLink.Sprites \
             $(WORK)/Templates,fec Resources.!PhoneLink.Templates
include $(TOOLS)/mk/resources.mk

$(WORK)/PhoneLink.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/PhoneLink: $(WORK)/PhoneLink.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
