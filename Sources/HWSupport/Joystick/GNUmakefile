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
# Joystick, game controllers on USB and Bluetooth (Doc.Plans.GameControllers):
# a module, built as any module is (cmhg, KernelLib, GNU ld with
# Tools.mk.module/ld, then modlink).
#
#   gmake          build work/Joystick
#   gmake test     the report readers and evdev on the host (no controller needed)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
USB      := ../USB
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module gamepad evdev selftest
OBJECTS  := $(OBJ)/JoystickHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/Joystick

# Our own headers, and the USB module's (h.usbclient and what it includes).
headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(USB))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/JoystickHdr.s $(OBJ)/JoystickHdr.h &: cmhg/JoystickHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/JoystickHdr.s -d $(OBJ)/JoystickHdr.h cmhg/JoystickHdr

$(OBJ)/JoystickHdr.o: $(OBJ)/JoystickHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/JoystickHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Joystick.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Joystick: $(WORK)/Joystick.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
