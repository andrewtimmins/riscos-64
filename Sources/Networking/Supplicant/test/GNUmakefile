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
#
#   gmake          build and run

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
SRC     := ..

all: work/supptest work/saetest
	./work/supptest
	./work/saetest

.PHONY: links
links:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done

work/supptest: supptest.c $(SRC)/c/supplicant $(SRC)/c/sae $(SRC)/c/p256 $(SRC)/c/wpacrypto $(wildcard $(SRC)/h/*) | links
	$(CC) $(CFLAGS) -o $@ supptest.c -x c $(SRC)/c/supplicant $(SRC)/c/sae $(SRC)/c/p256 $(SRC)/c/wpacrypto -x none

work/saetest: saetest.c $(SRC)/c/sae $(SRC)/c/p256 $(SRC)/c/wpacrypto $(wildcard $(SRC)/h/*) | links
	$(CC) $(CFLAGS) -o $@ saetest.c -x c $(SRC)/c/sae $(SRC)/c/p256 $(SRC)/c/wpacrypto -x none

clean:
	rm -rf work
