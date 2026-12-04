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
# WireGuard's host tests: the module's protocol (c.blake2s, c.crypto,
# c.curve25519, c.noise, c.conf) built on this computer with mbedTLS.
#
#   gmake          wg-unit: RFC 7693, RFC 7748 and the XChaCha draft's
#                  vectors, base64 keys, a .conf, and two devices in one
#                  process: handshake, data both ways, replays refused,
#                  cryptokey routing, rekeying
#   gmake interop  wg-peer against this computer's kernel WireGuard (sudo):
#                  a handshake and pings through the tunnel, both roles
#   gmake clean

HOSTCC  ?= cc
WORK    := work
MBED    := ../../../Lib/mbedTLS/upstream
DROPBEAR := $(abspath ../../SSHServer/upstream/dropbear/src/curve25519.c)
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror \
           -I$(WORK)/inc -I$(MBED)/include
CORE    := ../c/blake2s ../c/crypto ../c/noise ../c/conf
MBED_SRC := chacha20 chachapoly poly1305 platform_util constant_time
MBED_OBJ := $(addprefix $(WORK)/mbed/,$(addsuffix .o,$(MBED_SRC)))

.PHONY: all interop clean

all: $(WORK)/wg-unit
	./$(WORK)/wg-unit

interop: $(WORK)/wg-peer
	./interop

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/wg) $(WORK)/inc/wg.h
	touch $@

$(WORK)/mbed/%.o: $(MBED)/library/%.c
	@mkdir -p $(WORK)/mbed
	@$(HOSTCC) -O2 -I$(MBED)/include -I$(MBED)/library -c -o $@ $<

$(WORK)/curve25519.o: ../c/curve25519 $(DROPBEAR) | $(WORK)/inc/.made
	$(HOSTCC) -std=c11 -O2 -g -I$(MBED)/include -DDROPBEAR_CURVE25519_C='"$(DROPBEAR)"' -x c -c -o $@ $<

$(WORK)/wg-unit: $(CORE) ../h/wg c/unit $(WORK)/curve25519.o $(MBED_OBJ) | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -fsanitize=address,undefined -o $@ $(foreach s,$(CORE) c/unit,-x c $(s)) \
	  -x none $(WORK)/curve25519.o $(MBED_OBJ)

$(WORK)/wg-peer: $(CORE) ../h/wg c/peer $(WORK)/curve25519.o $(MBED_OBJ) | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -o $@ $(foreach s,$(CORE) c/peer,-x c $(s)) \
	  -x none $(WORK)/curve25519.o $(MBED_OBJ)

clean:
	rm -rf $(WORK)
