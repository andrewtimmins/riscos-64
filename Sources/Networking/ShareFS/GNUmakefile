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
# ShareFS (Doc.Plans.FileSharing): one module, server and client halves on
# one engine.  c.proto and c.server are from Andrew Timmins's libsfs and
# sharefs-server, Apache 2.0 for RiscOS-64 (LICENSE); the rest is ours.
# "gmake test" builds the engine on this computer with test/c/hostfs and
# runs libsfs's own client against it (test/GNUmakefile).

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module server proto fsriscos client clientfs sfsclient free selftest
OBJECTS   := $(OBJ)/ShareFSHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
.SECONDARY:

all: $(WORK)/ShareFS

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/ShareFSHdr.s $(OBJ)/ShareFSHdr.h &: cmhg/ShareFSHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/ShareFSHdr.s -d $(OBJ)/ShareFSHdr.h cmhg/ShareFSHdr

$(OBJ)/ShareFSHdr.o: $(OBJ)/ShareFSHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/ShareFSHdr.h h/sfs h/sfsmodule h/sfsclient | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := ShareFS
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/ShareFS.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/ShareFS: $(WORK)/ShareFS.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
