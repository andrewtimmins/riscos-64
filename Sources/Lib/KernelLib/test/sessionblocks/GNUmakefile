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
# The host test of h.sessionblocks (Doc.Plans.FastUserSwitching 14.9):
# the table the Pinboard, Free, WindowScroll, the Filer and Notify keep a
# workspace in for each login session.  "gmake" builds and runs it.

CC     ?= cc
CFLAGS := -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow

all: work/sessionblockstest
	./work/sessionblockstest

work/sessionblockstest: sessionblockstest.c ../../h/sessionblocks
	@mkdir -p work
	$(CC) $(CFLAGS) -o $@ sessionblockstest.c

clean:
	rm -rf work
