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
# USB, the host controller driver: a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/USB
#   gmake test     the host test of the LAN9514's registers and framing (test)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := usb hcd hcbus ehci ohci xhci hidcons hidtouch input inputmerge consumer usbdi client program hub keyboard keymap mouse storage ether cdce lan78xx smsc95xx lan9514 r8152 r8152usb uaudio uaudiodrv \
            mbcodec mobile mobileset cdcncm mbim rndis qmi
# The HID report descriptor reader is the Bluetooth module's (its c.hidparse
# and h.hidparse, which use nothing of that module's own), for the mouse.
BTDIR    := ../Bluetooth
OBJECTS  := $(OBJ)/USBHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/hidparse.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/USB

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../../Networking/DCI)
	@ln -sf "$$(cd ../../Networking/Internet/h && pwd)/wol" $(WORK)/inc/wol.h
	@ln -sf "$$(cd $(BTDIR)/h && pwd)/hidparse" $(WORK)/inc/hidparse.h
	@ln -sf "$$(cd ../Sound/Common/h && pwd)/soundinput" $(WORK)/inc/soundinput.h
	@ln -sf "$$(cd ../Sound/Common/h && pwd)/soundsys" $(WORK)/inc/soundsys.h

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/USBHdr.s $(OBJ)/USBHdr.h &: cmhg/USBHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/USBHdr.s -d $(OBJ)/USBHdr.h cmhg/USBHdr

$(OBJ)/USBHdr.o: $(OBJ)/USBHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/USBHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/hidparse.o: $(BTDIR)/c/hidparse $(BTDIR)/h/hidparse | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/USB.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/USB: $(WORK)/USB.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
