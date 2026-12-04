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
# MTPFS (Doc.Plans.Phones): an Android phone's or a camera's storage as
# the filing system MTP:: over USB, RiscOS-64's own module, written from
# PIMA 15740 (PTP) and the USB-IF MTP 1.1 specification.  A class driver
# on the USB module's client interface (its h.usbclient).
#
#   gmake          build work/MTPFS
#   gmake test     the host test: the protocol and the VFS driver against
#                  a fake phone (test/)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
USB       := ../../HWSupport/USB
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module mtpfs ptp names usbglue
OBJECTS   := $(OBJ)/MTPFSHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/MTPFSHdr.h h/ptp h/mtpfs h/mtpglue

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/MTPFS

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

$(OBJ)/MTPFSHdr.s $(OBJ)/MTPFSHdr.h &: cmhg/MTPFSHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/MTPFSHdr.s -d $(OBJ)/MTPFSHdr.h cmhg/MTPFSHdr

$(OBJ)/MTPFSHdr.o: $(OBJ)/MTPFSHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := MTPFS
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/MTPFS.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/MTPFS: $(WORK)/MTPFS.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf work
	@$(MAKE) -s -C test clean
