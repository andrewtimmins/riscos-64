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
# AcornSSL: RISC OS 5.30's AcornSSL 1.09 ported (Doc.Plans.FileSharing 11).
# c.api, c.sslmod, c.store and h.sslmod are from 5.30's sources, under the
# CDDL (LICENCE), changed for RiscOS-64; c.sock and c.selftest are ours
# (Apache 2.0).  mbedTLS from Sources.Lib.mbedTLS.  doc.SWIs is its
# interface.

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := sslmod api store sock selftest
OBJECTS   := $(OBJ)/AcornSSLHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/AcornSSL

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../Internet)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/AcornSSLHdr.s $(OBJ)/AcornSSLHdr.h &: cmhg/AcornSSLHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/AcornSSLHdr.s -d $(OBJ)/AcornSSLHdr.h cmhg/AcornSSLHdr

$(OBJ)/AcornSSLHdr.o: $(OBJ)/AcornSSLHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/AcornSSLHdr.h h/sslmod | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := URL.AcornSSL
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/AcornSSL.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/AcornSSL: $(WORK)/AcornSSL.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
