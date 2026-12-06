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
# ColourPicker: the colour picker dialogue on RISC OS 5.30's interface.
# A module on KernelLib (the SWIs, *ModelList) carrying the dialogue's
# task, a program on CLib (Tools.mk.sdk/mk), as a file in ResourceFS
# (Tools.mk.resources/mk), as WindowScroll carries its.  The templates
# and messages are 5.30's own (Video.UserI.Picker Resources.UK).
#
#   gmake          build work/ColourPicker (the module) and work/PickerTask
#   gmake clean

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/ColourPicker

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/ColourPickerHdr.s $(OBJ)/ColourPickerHdr.h &: cmhg/ColourPickerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/ColourPickerHdr.s -d $(OBJ)/ColourPickerHdr.h cmhg/ColourPickerHdr

$(OBJ)/ColourPickerHdr.o: $(OBJ)/ColourPickerHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module h/picker $(OBJ)/ColourPickerHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The dialogue's task: an ELF program at &8000, on CLib.
$(OBJ)/sdk/task.o: c/task h/picker $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/PickerTask: $(OBJ)/sdk/task.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/task.o -lm

$(WORK)/Picker,e1f: $(WORK)/PickerTask
	$(CROSS)strip -o $@ $<

# The module's Messages and command help as one file, its international
# help and its messages both being Resources.Picker.Messages, as 5.30's.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := ColourPicker
RES_FILES :=
RES_EXTRA := $(WORK)/Picker,e1f Resources.Picker.Picker \
             $(WORK)/Messages Resources.Picker.Messages \
             Resources/UK/Templates,fec Resources.Picker.Templates \
             Resources/UK/RGB/Templates,fec Resources.Picker.RGB.Templates \
             Resources/UK/RGB/Messages Resources.Picker.RGB.Messages \
             Resources/UK/CMYK/Templates,fec Resources.Picker.CMYK.Templates \
             Resources/UK/CMYK/Messages Resources.Picker.CMYK.Messages \
             Resources/UK/HSV/Templates,fec Resources.Picker.HSV.Templates \
             Resources/UK/HSV/Messages Resources.Picker.HSV.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

MODULE_OBJS := $(OBJ)/ColourPickerHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o

$(WORK)/ColourPicker.elf: $(MODULE_OBJS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(MODULE_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/ColourPicker: $(WORK)/ColourPicker.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
