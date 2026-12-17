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
# MIDI, the MIDI module on Bluetooth MIDI ports (Doc.Plans.BluetoothFull 8.6):
# a module, built as any module is (cmhg, KernelLib, GNU ld with
# Tools.mk.module/ld, then modlink).
#
#   gmake          build work/MIDI
#   gmake test     the packing on the host
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module midicore
OBJECTS  := $(OBJ)/MIDIHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/MIDI

# Our own headers.
headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/MIDIHdr.s $(OBJ)/MIDIHdr.h &: cmhg/MIDIHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/MIDIHdr.s -d $(OBJ)/MIDIHdr.h cmhg/MIDIHdr

$(OBJ)/MIDIHdr.o: $(OBJ)/MIDIHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/MIDIHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/MIDI.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/MIDI: $(WORK)/MIDI.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
