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
# Notify, the desktop's notifications (Doc.Plans.Notifications): the
# module (cmhg, KernelLib, GNU ld with Tools.mk.module/ld, then modlink)
# and !Notify, the Notifications task, carried in its ResourceFS files.
#
#   gmake          build work/Notify
#   gmake test     c.store on this computer (test.store)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module store
OBJECTS  := $(OBJ)/NotifyHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/Notify

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/NotifyHdr.s $(OBJ)/NotifyHdr.h &: cmhg/NotifyHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/NotifyHdr.s -d $(OBJ)/NotifyHdr.h cmhg/NotifyHdr

$(OBJ)/NotifyHdr.o: $(OBJ)/NotifyHdr.s
	$(AS) -o $@ $<

$(OBJ)/inc/notify.h: h/notify
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/NotifyHdr.h $(OBJ)/inc/notify.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Notify.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Notify: $(WORK)/Notify.elf | tools
	$(BIN)/modlink -o $@ $<

# !Notify (App: c.notify, mkapp, Resources): a program at &8000 on CLib,
# as !Volume is (HWSupport.Sound.SoundControl), started by *Desktop_Notify.
$(OBJ)/sdk/%.o: App/c/% $(OBJ)/inc/notify.h $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(OBJ)/inc -x c -c -o $@ $<

# The Users module's Paper drawing (Programmer.Users c.paper): quick
# settings' person row (FastUserSwitching 6.1, Mock-up 1b).
USERS := ../../Programmer/Users
$(OBJ)/inc/paper.h: $(USERS)/h/paper
	@mkdir -p $(OBJ)/inc
	cp $< $@
$(OBJ)/sdk/paper.o: $(USERS)/c/paper $(OBJ)/inc/paper.h $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/inc -x c -c -o $@ $<
$(OBJ)/sdk/notify.o: $(OBJ)/inc/paper.h

$(WORK)/NotifyTask: $(OBJ)/sdk/notify.o $(OBJ)/sdk/paper.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/notify.o $(OBJ)/sdk/paper.o

$(WORK)/NotifyApp,e1f: $(WORK)/NotifyTask
	$(CROSS)strip -o $@ $<

$(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 &: App/mkapp
	@mkdir -p $(WORK)
	@python3 App/mkapp $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 > /dev/null

RES_NAME  := Notify
RES_FILES :=
RES_EXTRA := $(WORK)/NotifyApp,e1f Resources.!Notify.NotifyApp \
             App/Resources/!Run,feb Resources.!Notify.!Run \
             App/Resources/!Boot,feb Resources.!Notify.!Boot \
             App/Resources/Messages Resources.!Notify.Messages \
             App/Resources/!Help Resources.!Notify.!Help \
             $(WORK)/Sprites,ff9 Resources.!Notify.!Sprites \
             $(WORK)/Sprites11,ff9 Resources.!Notify.!Sprites11
include $(TOOLS)/mk/resources.mk

# c.store on this computer.
HOSTCC ?= cc
test: $(WORK)/host/store
	$(WORK)/host/store

$(WORK)/host/store: c/store test/store h/notify
	@mkdir -p $(WORK)/host/inc
	@cp h/notify $(WORK)/host/inc/notify.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/store -x c test/store -o $@

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
