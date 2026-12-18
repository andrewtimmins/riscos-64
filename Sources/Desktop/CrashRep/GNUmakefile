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
# CrashReports, the desktop's crash reporter: the module (c.module), which
# carries !CrashRep in ResourceFS and starts it at every desktop, and
# !CrashRep itself (App: c.main, the task; c.report, a report's text;
# c.md5), a native static program on the SDK.  The facts come from the
# kernel (OS_CrashLog &96, Kernel h.crashlog).
#
#   gmake          work/CrashReports, the ROM module, with the application in it
#   gmake test     c.report and c.md5 on this computer (test.report)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
OBJECTS  := $(OBJ)/CrashRepHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o
APP_SOURCES := main report md5
# The Reports window's list is the Printers page's: Configure's c.uikit
# (uk_list) made Wimp icons by its c.uipage (up_update) on its c.plugin,
# compiled from Configure's own sources as !Printers and !PhoneLink do,
# so there is one list and no copy of it.
CFG         := ../../SystemRes/DesktopBoot/Configure
CFG_SOURCES := plugin uikit uipage
APP_OBJECTS := $(addprefix $(OBJ)/sdk/,$(addsuffix .o,$(APP_SOURCES) $(CFG_SOURCES)))
APP_HEADERS := $(OBJ)/inc/crashrec.h $(OBJ)/inc/report.h $(OBJ)/inc/md5.h $(OBJ)/inc/plugin.h \
               $(OBJ)/inc/uipage.h

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/CrashReports

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/CrashRepHdr.s $(OBJ)/CrashRepHdr.h &: cmhg/CrashRepHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/CrashRepHdr.s -d $(OBJ)/CrashRepHdr.h cmhg/CrashRepHdr

$(OBJ)/CrashRepHdr.o: $(OBJ)/CrashRepHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module $(OBJ)/CrashRepHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/CrashReports.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/CrashReports: $(WORK)/CrashReports.elf | tools
	$(BIN)/modlink -o $@ $<

# The application.
$(OBJ)/inc/%.h: App/h/%
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/inc/plugin.h: $(CFG)/h/plugin
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/inc/uipage.h: $(CFG)/h/uipage
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/sdk/%.o: App/c/% $(APP_HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(OBJ)/inc -x c -c -o $@ $<

$(addprefix $(OBJ)/sdk/,$(addsuffix .o,$(CFG_SOURCES))): $(OBJ)/sdk/%.o: $(CFG)/c/% $(APP_HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/inc -x c -c -o $@ $<

$(WORK)/CrashRepTask: $(APP_OBJECTS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(APP_OBJECTS)

$(WORK)/CrashRepApp,e1f: $(WORK)/CrashRepTask
	$(CROSS)strip -o $@ $<

$(WORK)/Templates,fec $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 &: App/mkapp $(TOOLS)/mk/wimpgrid.py \
                                   ../../SystemRes/DesktopBoot/Configure/mkicons
	@mkdir -p $(WORK)
	@python3 App/mkapp $(WORK)/Templates,fec $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 > /dev/null

RES_NAME  := CrashReports
RES_FILES :=
RES_EXTRA := $(WORK)/CrashRepApp,e1f Apps.!CrashRep.!RunImage \
             App/Resources/!Run,feb Apps.!CrashRep.!Run \
             App/Resources/!Boot,feb Apps.!CrashRep.!Boot \
             App/Resources/Messages Apps.!CrashRep.Messages \
             App/Resources/!Help Apps.!CrashRep.!Help \
             $(WORK)/Templates,fec Apps.!CrashRep.Templates \
             $(WORK)/Sprites,ff9 Apps.!CrashRep.!Sprites \
             $(WORK)/Sprites11,ff9 Apps.!CrashRep.!Sprites11
include $(TOOLS)/mk/resources.mk

# c.report and c.md5 on this computer, with the real Messages.
HOSTCC ?= cc
test: $(WORK)/host/report
	$(WORK)/host/report App/Resources/Messages

$(WORK)/host/report: App/c/report App/c/md5 test/report.c App/h/report App/h/crashrec App/h/md5
	@mkdir -p $(WORK)/host/inc
	@cp App/h/report $(WORK)/host/inc/report.h
	@cp App/h/crashrec $(WORK)/host/inc/crashrec.h
	@cp App/h/md5 $(WORK)/host/inc/md5.h
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c App/c/report -x c App/c/md5 -x c test/report.c -o $@

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)

# The program that crashes on purpose, for the QEMU proof (test.crashtest;
# on no card).
crashtest: $(WORK)/CrashTest
$(WORK)/CrashTest: test/crashtest.c $(SDK_LIBS)
	$(CC) $(SDK_CFLAGS) -O1 -fno-omit-frame-pointer -o $@ test/crashtest.c
