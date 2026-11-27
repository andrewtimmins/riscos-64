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
# SFTPFS (Doc.Plans.FileSharing 13): folders on SSH servers as the filing
# system SFTP::, RiscOS-64's own module, written from RFC 4250-4254 and
# draft-ietf-secsh-filexfer-02.  Crypto from Sources.Lib.mbedTLS; X25519
# and Ed25519 from the SSHServer module's dropbear (its curve25519.c,
# compiled here unchanged through c.curve25519).  test/ proves the SSH
# and SFTP code against this computer's OpenSSH.

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
DROPBEAR  := $(abspath ../SSHServer/upstream/dropbear/src/curve25519.c)
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module sftpfs net free wire crypto transport auth channel sftp keys knownhosts names url
OBJECTS   := $(OBJ)/SFTPFSHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/curve25519.o \
             $(OBJ)/resources.s.o

INCLUDES  := -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'
CFLAGS    := $(PRIVILEGED_CFLAGS) $(INCLUDES)
# dropbear's file as its own build has it: upstream's code, not ours to
# make -Werror clean.
UP_CFLAGS := $(filter-out -Werror -Wshadow -Wstrict-prototypes -Wmissing-prototypes,$(PRIVILEGED_CFLAGS)) \
             -Wno-unused-function -Wno-sign-compare $(INCLUDES) -DDROPBEAR_CURVE25519_C='"$(DROPBEAR)"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/SFTPFSHdr.h h/ssh h/sftp h/sftpfs

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/SFTPFS

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SFTPFSHdr.s $(OBJ)/SFTPFSHdr.h &: cmhg/SFTPFSHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SFTPFSHdr.s -d $(OBJ)/SFTPFSHdr.h cmhg/SFTPFSHdr

$(OBJ)/SFTPFSHdr.o: $(OBJ)/SFTPFSHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/curve25519.o: c/curve25519 $(DROPBEAR) | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(UP_CFLAGS) -x c -c -o $@ $<

RES_NAME  := SFTPFS
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/SFTPFS.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/SFTPFS: $(WORK)/SFTPFS.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
