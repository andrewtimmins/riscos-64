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
# The supplicant's host tests, built for this computer and run:
#   supptest   c.wpacrypto against its standards' vectors; c.supplicant
#              against a fake access point (4-way and group key handshakes)
#   saetest    c.p256 and c.sae against RFC 9380's and IEEE's vectors and
#              an independent Python implementation; SAE exchanges
#   mschaptest c.mschapv2 against RFC 1320's, FIPS 81's, RFC 2759's and
#              RFC 3079's published values
#   eaptest    c.eap, c.eaptls, c.mschapv2 against FreeRADIUS (radius/):
#              PEAP, TTLS (PAP, MSCHAPv2), EAP-TLS, and the refusals; the
#              MSK checked against the keys the server gives the AP
#
#   gmake          build and run (eaptest is skipped, saying so, when the
#                  FreeRADIUS binaries are not unpacked: radius/ReadMe)

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
SRC     := ..

KERNELLIB := ../../../Lib/KernelLib
MBEDTLS   := ../../../Lib/mbedTLS/upstream
MBED_SRC  := $(wildcard $(MBEDTLS)/library/*.c)
MBED_OBJ  := $(patsubst $(MBEDTLS)/library/%.c,work/mbedtls/%.o,$(MBED_SRC))
EAP_SRC   := $(SRC)/c/eap $(SRC)/c/eaptls $(SRC)/c/mschapv2 $(SRC)/c/wpacrypto $(KERNELLIB)/c/ntlm

all: work/supptest work/saetest work/mschaptest work/eaptest
	./work/supptest
	./work/saetest
	./work/mschaptest
	./radius/run-eaptest

.PHONY: links
links:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done
	@ln -sf "$$(cd $(KERNELLIB) && pwd)/h/ntlm" work/inc/ntlm.h

# mbedTLS for the host, upstream's own configuration (the module's adds
# only RISC OS platform glue), for eaptest.
work/mbedtls/%.o: $(MBEDTLS)/library/%.c
	@mkdir -p work/mbedtls
	@$(CC) -O1 -I$(MBEDTLS)/include -I$(MBEDTLS)/library -c -o $@ $<

work/libmbedtls.a: $(MBED_OBJ)
	ar rcs $@ $(MBED_OBJ)

work/mschaptest: mschaptest.c $(SRC)/c/mschapv2 $(SRC)/c/wpacrypto $(KERNELLIB)/c/ntlm $(wildcard $(SRC)/h/*) | links
	$(CC) $(CFLAGS) -o $@ mschaptest.c -x c $(SRC)/c/mschapv2 $(SRC)/c/wpacrypto $(KERNELLIB)/c/ntlm -x none

work/eaptest: eaptest.c $(EAP_SRC) $(wildcard $(SRC)/h/*) work/libmbedtls.a | links
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE -I$(MBEDTLS)/include -o $@ eaptest.c -x c $(EAP_SRC) -x none work/libmbedtls.a

work/supptest: supptest.c $(SRC)/c/supplicant $(SRC)/c/sae $(SRC)/c/p256 $(EAP_SRC) $(wildcard $(SRC)/h/*) work/libmbedtls.a | links
	$(CC) $(CFLAGS) -I$(MBEDTLS)/include -o $@ supptest.c -x c $(SRC)/c/supplicant $(SRC)/c/sae $(SRC)/c/p256 $(EAP_SRC) -x none work/libmbedtls.a

work/saetest: saetest.c $(SRC)/c/sae $(SRC)/c/p256 $(SRC)/c/wpacrypto $(wildcard $(SRC)/h/*) | links
	$(CC) $(CFLAGS) -o $@ saetest.c -x c $(SRC)/c/sae $(SRC)/c/p256 $(SRC)/c/wpacrypto -x none

clean:
	rm -rf work
