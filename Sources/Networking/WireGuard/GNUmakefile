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
# WireGuard (Doc.Plans.VPN): VPN tunnels as DCI 4 point-to-point drivers,
# RiscOS-64's own module, from the WireGuard paper and Noise.  Crypto:
# c.blake2s here, ChaCha20-Poly1305 from Sources.Lib.mbedTLS, X25519 from
# the SSHServer module's dropbear (its curve25519.c, compiled here
# unchanged through c.curve25519, as SFTPFS does).
#
#   gmake          build work/WireGuard
#   gmake test     the host tests (test/: vectors, two devices); gmake -C
#                  test interop runs against this computer's kernel WireGuard
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS   := ../../Lib/mbedTLS
DROPBEAR  := $(abspath ../SSHServer/upstream/dropbear/src/curve25519.c)
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module dci noise blake2s crypto conf
OBJECTS   := $(OBJ)/WireGuardHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/curve25519.o

INCLUDES  := -I$(OBJ) -I$(WORK)/inc -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'
CFLAGS    := $(PRIVILEGED_CFLAGS) $(INCLUDES)
UP_CFLAGS := $(filter-out -Werror -Wshadow -Wstrict-prototypes -Wmissing-prototypes,$(PRIVILEGED_CFLAGS)) \
             -Wno-unused-function -Wno-sign-compare $(INCLUDES) -DDROPBEAR_CURVE25519_C='"$(DROPBEAR)"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a
HEADERS   := $(OBJ)/WireGuardHdr.h h/wg h/wgmod

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/WireGuard

headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,../DCI)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/WireGuardHdr.s $(OBJ)/WireGuardHdr.h &: cmhg/WireGuardHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WireGuardHdr.s -d $(OBJ)/WireGuardHdr.h cmhg/WireGuardHdr

$(OBJ)/WireGuardHdr.o: $(OBJ)/WireGuardHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(HEADERS) | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/curve25519.o: c/curve25519 $(DROPBEAR) | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(UP_CFLAGS) -x c -c -o $@ $<

$(WORK)/WireGuard.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/WireGuard: $(WORK)/WireGuard.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
