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
# SMB (Doc.Plans.FileSharing): one module, an SMB 2 and 3 server half and
# an SMB:: client half, from Microsoft's specifications alone.  "gmake test"
# runs the server's protocol on this computer against smbclient
# (test/GNUmakefile).

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module crypt names auth server files rpc net wsd mdns client clientfs selftest free
OBJECTS   := $(OBJ)/SMBHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
.SECONDARY:

all: $(WORK)/SMB

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SMBHdr.s $(OBJ)/SMBHdr.h &: cmhg/SMBHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SMBHdr.s -d $(OBJ)/SMBHdr.h cmhg/SMBHdr

$(OBJ)/SMBHdr.o: $(OBJ)/SMBHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/SMBHdr.h h/smbmod h/srv h/client | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := SMB
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/SMB.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/SMB: $(WORK)/SMB.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
