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
#
#   gmake          build and run

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
SRC     := ..

all: work/supptest
	./work/supptest

work/inc:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done

work/supptest: supptest.c $(SRC)/c/supplicant $(SRC)/c/wpacrypto $(wildcard $(SRC)/h/*) | work/inc
	$(CC) $(CFLAGS) -o $@ supptest.c -x c $(SRC)/c/supplicant $(SRC)/c/wpacrypto -x none

clean:
	rm -rf work
