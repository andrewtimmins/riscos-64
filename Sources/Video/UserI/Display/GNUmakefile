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
# The Display Manager: the screen mode chooser, a program built on CLib
# (Tools.mk.sdk/mk; Doc.Plans.SDK, 6) carried as a file by a module of
# its own, on KernelLib (Tools.mk.resources/mk), which also gives
# *ScreenModes.
#
#   gmake          build work/Display (the module) and work/DisplayTask
#   gmake clean

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Display

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/DisplayHdr.s $(OBJ)/DisplayHdr.h &: cmhg/DisplayHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DisplayHdr.s -d $(OBJ)/DisplayHdr.h cmhg/DisplayHdr

$(OBJ)/DisplayHdr.o: $(OBJ)/DisplayHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/DisplayHdr.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% $(OBJ)/DisplayHdr.h $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ) -x c -c -o $@ $<

# The Display itself: an ELF program at &8000, entered at the C library's
# _start.
$(WORK)/DisplayTask: $(OBJ)/sdk/display.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/display.o

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/Display,e1f: $(WORK)/DisplayTask
	$(CROSS)strip -o $@ $<

RES_NAME  := Display
RES_FILES :=
RES_EXTRA := $(WORK)/Display,e1f Resources.Display.Display \
             Resources/UK/Templates,fec Resources.Display.Templates \
             Resources/UK/Messages Resources.Display.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/Display.elf: $(OBJ)/DisplayHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/DisplayHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/Display: $(WORK)/Display.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
