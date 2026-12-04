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
# CloudFS (Doc.Plans.CloudDrives): OneDrive, Google Drive, Dropbox, pCloud,
# Box and MEGA as the filing system Cloud::, RiscOS-64's own module.  Its
# filing-system half and HTTP client are WebDAV's c.davfs and c.http,
# compiled here unchanged as Cloud (158); https through AcornSSL.
# test/ checks the providers on this computer; test/board the whole module
# on a board against test/mockcloud.py.

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
WEBDAV    := ../WebDAV
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module engine signin free json request oauthmsg onedrive gdrive dropbox pcloud box \
             megacrypto megaops mega
SHARED    := http xml davfs
OBJECTS   := $(OBJ)/CloudFSHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(addprefix $(OBJ)/dav_,$(addsuffix .o,$(SHARED))) $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"' \
             -DDAV_FS_NUMBER=158u -DDAV_FS_NAME='"Cloud"' -DHTTP_AGENT='"RiscOS-64-CloudFS/0.01"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/CloudFSHdr.h h/cloud h/cloudfs h/mega $(WEBDAV)/h/dav

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/CloudFS

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../Internet)
	$(call link_headers,$(WORK)/inc,$(WEBDAV))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/CloudFSHdr.s $(OBJ)/CloudFSHdr.h &: cmhg/CloudFSHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/CloudFSHdr.s -d $(OBJ)/CloudFSHdr.h cmhg/CloudFSHdr

$(OBJ)/CloudFSHdr.o: $(OBJ)/CloudFSHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/dav_%.o: $(WEBDAV)/c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := CloudFS
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/CloudFS.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/CloudFS: $(WORK)/CloudFS.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
