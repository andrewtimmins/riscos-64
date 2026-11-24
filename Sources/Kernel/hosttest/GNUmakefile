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
# The kernel's host tests: the parts of the kernel that are logic alone,
# with no kernel calls, built with the host's compiler and run here
# (gmake hosttest in the kernel).  test/ is the self-test module, which
# runs on the machine.
#
#   crashtest   c.crashwalk: the crash report's backtrace and its lines
#   nametest    c.namecache: the VFS core's name cache, and a model of a disc

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
KH      := $(abspath ../h)

TESTS   := crashtest nametest

all: $(addprefix work/,$(TESTS))
	@for t in $(TESTS); do ./work/$$t || exit 1; done

work/inc:
	@mkdir -p work/inc
	@ln -sf $(KH)/crashwalk work/inc/crashwalk.h
	@ln -sf $(KH)/namecache work/inc/namecache.h

work/crashtest: crashtest.c ../c/crashwalk ../h/crashwalk | work/inc
	$(CC) $(CFLAGS) -o $@ crashtest.c -x c ../c/crashwalk -x none

work/nametest: nametest.c ../c/namecache ../h/namecache stub/spinlock.h | work/inc
	$(CC) $(CFLAGS) -Istub -o $@ nametest.c -x c ../c/namecache -x none

clean:
	rm -rf work
