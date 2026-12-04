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
# Supplicant: the WPA2/WPA3 key handshakes for any Wi-Fi driver whose chip
# leaves them to the host (h.supplicant says how a driver uses it), and
# 802.1X/EAP for Enterprise networks (h.eap: PEAP, TTLS, EAP-TLS on
# mbedTLS, Sources.Lib.mbedTLS, which a driver links too; MD4 is
# KernelLib's c.ntlm).  No chip, bus or RISC OS calls: a driver module
# compiles c/* in (as Networking.WiFi does), or links work/libsupplicant.a,
# built for modules (Tools.mk.aarch64 PRIVILEGED_CFLAGS).
#
#   gmake          build work/libsupplicant.a
#   gmake test     the host tests (test/)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
MBEDTLS   := ../../Lib/mbedTLS
SOURCES   := wpacrypto supplicant p256 sae eap eaptls mschapv2
OBJECTS   := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))
CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc \
             -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
             -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'

.PHONY: all headers test clean

all: $(WORK)/libsupplicant.a

headers:
	$(call link_headers,$(WORK)/inc)

$(OBJ)/%.o: c/% $(wildcard h/*) | headers
	@mkdir -p $(OBJ)
	@$(MAKE) -s -C $(KERNELLIB)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/libsupplicant.a: $(OBJECTS)
	rm -f $@
	$(AR) rcs $@ $(OBJECTS)

-include $(wildcard $(OBJ)/*.d)

test:
	$(MAKE) -C test

clean:
	rm -rf $(WORK)
