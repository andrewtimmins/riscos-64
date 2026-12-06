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
# PrintSpool: the print queue (Doc.Plans.Printing 3).
#
#   gmake          build work/PrintSpool (in both ROMs)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module fs testpage
OBJECTS   := $(OBJ)/PrintSpoolHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o
HEADERS   := $(OBJ)/PrintSpoolHdr.h $(OBJ)/spool.h $(OBJ)/printspool.h

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/PrintSpool

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PrintSpoolHdr.s $(OBJ)/PrintSpoolHdr.h &: cmhg/PrintSpoolHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PrintSpoolHdr.s -d $(OBJ)/PrintSpoolHdr.h cmhg/PrintSpoolHdr

$(OBJ)/PrintSpoolHdr.o: $(OBJ)/PrintSpoolHdr.s
	$(AS) -o $@ $<

$(OBJ)/spool.h: h/spool
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/printspool.h: $(KERNELLIB)/h/printspool
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(HEADERS) | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/PrintSpool.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/PrintSpool: $(WORK)/PrintSpool.elf | tools
	$(BIN)/modlink -o $@ $<

# !Printers (Sources.Desktop.Printers), the queue's desktop face, carried
# in ResourceFS as Resources:$.Apps.!Printers and offered to every desktop
# (*Desktop_Printers), as the Notify module carries !Notify.
PRINTERS := ../../Desktop/Printers
PAPP     := $(PRINTERS)/work/!Printers

# One make there, for !RunImage, and the other files after it; not a
# grouped target (&:), which GNU make 4.3 counts as changed whenever its
# recipe runs: that rebuilt the resources and relinked the module on
# every make.  Each file's own time decides.
$(PAPP)/!RunImage,e1f: FORCE
	@$(MAKE) -s -C $(PRINTERS)
$(PAPP)/Templates,fec $(PAPP)/Messages,fff $(PAPP)/!Sprites,ff9 \
$(PAPP)/!Boot,feb $(PAPP)/!Run,feb $(PAPP)/!Help,fff: $(PAPP)/!RunImage,e1f ;

RES_NAME  := PrintSpool
RES_FILES :=
RES_EXTRA := $(PAPP)/!RunImage,e1f Apps.!Printers.!RunImage \
             $(PAPP)/Templates,fec Apps.!Printers.Templates \
             $(PAPP)/Messages,fff Apps.!Printers.Messages \
             $(PAPP)/!Sprites,ff9 Apps.!Printers.!Sprites \
             $(PAPP)/!Boot,feb Apps.!Printers.!Boot \
             $(PAPP)/!Run,feb Apps.!Printers.!Run \
             $(PAPP)/!Help,fff Apps.!Printers.!Help
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
