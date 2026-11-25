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
# NFS (Doc.Plans.FileSharing): one module, an NFS 3 server half and an
# NFS:: client half, from the RFCs alone.  "gmake test" builds the XDR,
# names and shares-list code on this computer and checks them
# (test/GNUmakefile).

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
# -Wframe-larger-than: commands and service calls run on the caller's
# kernel stack (32 KB, deep under !Boot's Obey files): no big frames.
SOURCES   := module xdr names server net mdns rpcclient clientfs selftest free
OBJECTS   := $(OBJ)/NFSHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -Wframe-larger-than=4096 -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
.SECONDARY:

all: $(WORK)/NFS

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/NFSHdr.s $(OBJ)/NFSHdr.h &: cmhg/NFSHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/NFSHdr.s -d $(OBJ)/NFSHdr.h cmhg/NFSHdr

$(OBJ)/NFSHdr.o: $(OBJ)/NFSHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/NFSHdr.h h/nfsmod h/xdr | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := NFS
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/NFS.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/NFS: $(WORK)/NFS.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
