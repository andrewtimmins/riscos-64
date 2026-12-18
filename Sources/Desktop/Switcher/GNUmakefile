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
# The Switcher: the task manager, a program built on CLib (Tools.mk.sdk/mk;
# Doc.Plans.SDK, 6) carried as a file by a module of its own, on
# KernelLib (Tools.mk.resources/mk), which
# also gives the TaskManager SWIs.
#
#   gmake          build work/Switcher (the module) and work/SwitcherTask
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

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Switcher

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SwitcherHdr.s $(OBJ)/SwitcherHdr.h &: cmhg/SwitcherHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SwitcherHdr.s -d $(OBJ)/SwitcherHdr.h cmhg/SwitcherHdr

$(OBJ)/SwitcherHdr.o: $(OBJ)/SwitcherHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/SwitcherHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# KernelLib's h.alphabet, header only, for the programs too.
$(WORK)/inc/alphabet.h: $(KERNELLIB)/h/alphabet
	@mkdir -p $(WORK)/inc
	cp $< $@

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% $(OBJ)/SwitcherHdr.h $(SDK_LIBS) $(WORK)/inc/alphabet.h | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(OBJ) -x c -c -o $@ $<

# The Switcher itself: an ELF program at &8000, entered at the C library's
# _start.
# The task's parts, as the 32-bit Switcher's are: the display, the menu,
# interactive help and the shutdown sequence each in a file of its own.
TASK_OBJS := $(OBJ)/sdk/switcher.o $(OBJ)/sdk/display.o $(OBJ)/sdk/menus.o $(OBJ)/sdk/help.o \
             $(OBJ)/sdk/savebox.o $(OBJ)/sdk/usage.o \
             $(OBJ)/sdk/shutdown.o $(OBJ)/sdk/info.o $(OBJ)/sdk/hardware.o $(OBJ)/sdk/altswitch.o \
             $(OBJ)/sdk/fuswarn.o $(OBJ)/sdk/paper.o

# The Users module's Paper drawing (Programmer.Users c.paper), for the
# shutdown warning's circles and text (c.fuswarn).
USERS := ../../Programmer/Users
$(WORK)/inc/paper.h: $(USERS)/h/paper
	@mkdir -p $(WORK)/inc
	cp $< $@
$(OBJ)/sdk/paper.o: $(USERS)/c/paper $(WORK)/inc/paper.h $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/sdk/fuswarn.o: $(WORK)/inc/paper.h

$(WORK)/SwitcherTask: $(TASK_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(TASK_OBJS)

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/Switcher,e1f: $(WORK)/SwitcherTask
	$(CROSS)strip -o $@ $<

# The Templates and the Messages are 32-bit RISC OS's own, copied from
# Desktop.Switcher Resources.UK unchanged: the windows this task opens
# are the Task Manager's windows, drawn by whoever drew them, and the
# text is the text a person has read on a RISC OS machine for thirty
# years.  Porting the task manager means using them, not making
# something that looks like them.  One change: M08's "^<&8B>F12" (the
# System font's Shift arrow) reads "^Shift F12": the outline desktop fonts
# have no glyph at &8B, so Shutdown showed ^F12 as Task window does (audit,
# 04/12/2026).
#
# RiscOS-64's own Usage window is added to them (c.usage): its window
# goes into the Templates file here (mkusage), every one of the
# original's entries kept byte for byte but one digit: the "RISC OS 5"
# title of About the Operating System takes its major version from the
# kernel's OS_VERSION (Kernel h.version), so it reads "RISC OS 8".  Its
# menu item and help lines are at the ends of their sections in Messages.
# So is the Hardware window (c.hardware): its "hardware" template is
# added by mkusage, its menu item, labels and words are in Messages.
$(WORK)/Templates,fec: mkusage Resources/UK/Templates,fec ../../Kernel/h/version
	@mkdir -p $(WORK)
	@python3 mkusage Resources/UK/Templates,fec $@ ../../Kernel/h/version > /dev/null

RES_NAME  := Switcher
RES_FILES :=
RES_EXTRA := $(WORK)/Switcher,e1f Resources.Switcher.Switcher \
             $(WORK)/Templates,fec Resources.Switcher.Templates \
             Resources/UK/Messages Resources.Switcher.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/Switcher.elf: $(OBJ)/SwitcherHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/SwitcherHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/Switcher: $(WORK)/Switcher.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
