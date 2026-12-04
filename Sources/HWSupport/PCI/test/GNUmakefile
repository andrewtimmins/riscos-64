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
# The host test of PCI's enumeration (c.bus) against a simulated
# configuration space.  gmake runs it.

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc

all: work/bustest
	./work/bustest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(abspath ../h/bus) work/inc/bus.h

work/bustest: bustest.c ../c/bus ../h/bus | work/inc
	$(CC) $(CFLAGS) -o $@ bustest.c -x c ../c/bus -x none

clean:
	rm -rf work
