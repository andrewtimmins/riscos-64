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
# The Pinboard: the backdrop of the desktop, a program built on CLib
# (Tools.mk.sdk/mk; Doc.Plans.SDK, 6) carried as a file by a module of
# its own, on KernelLib (Tools.mk.resources/mk).
#
#   gmake          build work/Pinboard (the module) and work/PinboardTask
#   gmake test     the weather card's host test (test.GNUmakefile)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/Pinboard

# With KernelLib's two portable headers the task needs too (the panels'
# numbers, h.pinpanels, and the property lists, h.fsx), which the SDK's
# headers do not have.
headers:
	$(call link_headers,$(WORK)/inc)
	@ln -sf $(abspath $(KERNELLIB))/h/pinpanels $(WORK)/inc/pinpanels.h
	@ln -sf $(abspath $(KERNELLIB))/h/fsx $(WORK)/inc/fsx.h

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PinboardHdr.s $(OBJ)/PinboardHdr.h &: cmhg/PinboardHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PinboardHdr.s -d $(OBJ)/PinboardHdr.h cmhg/PinboardHdr

$(OBJ)/PinboardHdr.o: $(OBJ)/PinboardHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/PinboardHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -DPB_MODULE -x c -c -o $@ $<

# KernelLib's h.alphabet, header only, for the programs too.
$(WORK)/inc/alphabet.h: $(KERNELLIB)/h/alphabet
	@mkdir -p $(WORK)/inc
	cp $< $@

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% $(OBJ)/PinboardHdr.h $(SDK_LIBS) $(WORK)/inc/alphabet.h | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(OBJ) -x c -c -o $@ $<

# The Pinboard itself: an ELF program at &8000, entered at the C library's
# _start.
# The task's files are the original's s.StartLoop onwards, one for each,
# with c.bufferi, which the module uses too.
TASK_OBJS := $(OBJ)/sdk/startloop.o $(OBJ)/sdk/messages.o $(OBJ)/sdk/help.o $(OBJ)/sdk/iconize.o \
             $(OBJ)/sdk/backdrop.o $(OBJ)/sdk/icons.o $(OBJ)/sdk/buffered.o $(OBJ)/sdk/mouse.o \
             $(OBJ)/sdk/drag.o $(OBJ)/sdk/menu.o $(OBJ)/sdk/menuselect.o $(OBJ)/sdk/tidy.o \
             $(OBJ)/sdk/tail.o $(OBJ)/sdk/bufferi.o $(OBJ)/sdk/desktop.o $(OBJ)/sdk/wallpaper.o \
             $(OBJ)/sdk/widgets.o $(OBJ)/sdk/look.o $(OBJ)/sdk/weather.o $(OBJ)/sdk/wxcard.o \
             $(OBJ)/sdk/syscards.o $(OBJ)/sdk/panels.o $(OBJ)/sdk/paneldraw.o $(OBJ)/sdk/panelreg.o \
             $(OBJ)/sdk/paneldecl.o $(OBJ)/sdk/panelfile.o $(OBJ)/sdk/fsx.o

$(OBJ)/sdk/fsx.o: $(KERNELLIB)/c/fsx $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/PinboardTask: $(TASK_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(TASK_OBJS)

# The module's Messages: the original's, with the * commands' help
# (CmdHelp) after them, as its MergedMsgs is made.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

# The weather card's plain C (c.weather, c.wxcard), tested on this
# computer by test.weathertest.
test:
	$(MAKE) -C test

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/Pinboard,e1f: $(WORK)/PinboardTask
	$(CROSS)strip -o $@ $<

RES_NAME  := Pinboard
RES_FILES :=
RES_EXTRA := $(WORK)/Pinboard,e1f Resources.Pinboard.Pinboard \
             $(WORK)/Messages Resources.Pinboard.Messages \
             Resources/UK/Templates,fec Resources.Pinboard.Templates
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

# The panels (Doc.Interface.PinboardPanels): the SWIs (c.modpanels) on the
# registry (c.panelreg), the declared lists' checker (c.paneldecl) and the
# Panels files (c.panelfile), with KernelLib's property lists (c.fsx, in
# the library).
MOD_OBJS := $(OBJ)/PinboardHdr.o $(OBJ)/module.o $(OBJ)/bufferi.o $(OBJ)/modpanels.o $(OBJ)/panelreg.o \
            $(OBJ)/paneldecl.o $(OBJ)/panelfile.o $(OBJ)/resources.s.o

$(WORK)/Pinboard.elf: $(MOD_OBJS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(MOD_OBJS) $(LIBRARIES) $(LIBGCC)

$(WORK)/Pinboard: $(WORK)/Pinboard.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
