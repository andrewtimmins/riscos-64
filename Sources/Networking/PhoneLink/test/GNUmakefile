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
# PhoneLink's host test: the protocol core (c.json, c.kdc, c.sha256) as
# the module has it, built on this computer.  "unit" checks the JSON,
# SHA-256 against FIPS 180-4's vectors, the packets and the pairing
# rules; "peer" is the core with sockets and mbedTLS (c/hosttls.c in
# AcornSSL's place), which pairs with the KDE Connect app on a phone or
# an Android emulator (test/live drives it: Doc.Plans.PhoneLink 9).

HOSTCC  ?= cc
WORK    := work
MBED    := ../../../Lib/mbedTLS/upstream
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -O1 -g -Wall -Wextra -Wno-unused-parameter \
           -I$(WORK)/inc -I$(MBED)/include $(EXTRA)
CORE    := ../c/json ../c/kdc ../c/sha256
MBED_SRC := $(wildcard $(MBED)/library/*.c)
MBED_OBJ := $(patsubst $(MBED)/library/%.c,$(WORK)/mbed/%.o,$(MBED_SRC))

.PHONY: all test clean

all: $(WORK)/unit $(WORK)/peer

test: $(WORK)/unit
	./$(WORK)/unit

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/json) $(WORK)/inc/json.h
	ln -sf $(abspath ../h/kdc) $(WORK)/inc/kdc.h
	touch $@

$(WORK)/mbed/%.o: $(MBED)/library/%.c
	@mkdir -p $(WORK)/mbed
	@$(HOSTCC) -O2 -I$(MBED)/include -I$(MBED)/library -c -o $@ $<

$(WORK)/libmbed.a: $(MBED_OBJ)
	rm -f $@
	ar rcs $@ $^

$(WORK)/unit: c/unit.c $(CORE) ../h/json ../h/kdc | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -fsanitize=address,undefined -o $@ c/unit.c $(foreach s,$(CORE),-x c $(s))

$(WORK)/peer: c/peer.c c/hosttls.c c/hosttls.h $(CORE) ../h/json ../h/kdc $(WORK)/libmbed.a | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -Ic -o $@ c/peer.c c/hosttls.c $(foreach s,$(CORE),-x c $(s)) -x none $(WORK)/libmbed.a

clean:
	rm -rf $(WORK)
