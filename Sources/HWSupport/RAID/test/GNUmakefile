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
# The host test of the RAID engine (c.mdsuper, c.md) on memory discs,
# under the address and undefined behaviour checkers.  gmake runs it.

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -Iwork/inc

all: work/raidtest work/raidfile
	./work/raidtest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(abspath ../h/md) work/inc/md.h
	@ln -sf $(abspath ../h/mdsuper) work/inc/mdsuper.h

work/raidtest: raidtest.c ../c/md ../c/mdsuper ../h/md ../h/mdsuper | work/inc
	$(CC) $(CFLAGS) -o $@ raidtest.c -x c ../c/md -x c ../c/mdsuper -x none

# The tool for the interchange with Linux's md (test/interop, which needs mdadm and loop devices).
work/raidfile: raidfile.c ../c/md ../c/mdsuper ../h/md ../h/mdsuper | work/inc
	$(CC) $(CFLAGS) -o $@ raidfile.c -x c ../c/md -x c ../c/mdsuper -x none

clean:
	rm -rf work
