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
# WebDAV (Doc.Plans.FileSharing 5a): WebDAV servers' folders as the filing
# system WebDAV::, RiscOS-64's own module, written from RFC 4918 and RFC
# 9110/9112.  https through the AcornSSL module's SWIs; MD5, SHA-256 and
# base64 (Digest and Basic authentication) from Sources.Lib.mbedTLS.
# test/run proves it against a WebDAV server on this computer.

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module http xml davfs free
OBJECTS   := $(OBJ)/WebDAVHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/WebDAV

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../Internet)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/WebDAVHdr.s $(OBJ)/WebDAVHdr.h &: cmhg/WebDAVHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WebDAVHdr.s -d $(OBJ)/WebDAVHdr.h cmhg/WebDAVHdr

$(OBJ)/WebDAVHdr.o: $(OBJ)/WebDAVHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/WebDAVHdr.h h/dav | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := WebDAV
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/WebDAV.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/WebDAV: $(WORK)/WebDAV.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
