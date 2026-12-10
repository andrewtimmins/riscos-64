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
# RiscOS-64's own tests of OSLib (Sources.Lib.OSLib-upstream is OSLib itself,
# GPL with its linking exception, built there; these are ours, Apache-2.0):
#
#   gmake test    every OSLib header, included together, builds with no
#                 warning (-Wall -Wextra); layout.c checks that the blocks
#                 the system reads keep their 32-bit sizes; oslibtest links
#                 with -loslib (it is run on the machine)
#   gmake clean

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
CLIB_SDK := $(abspath ../CLib/work/sdk)
OSLIB    := $(abspath ../OSLib-upstream)
WORK     := work
CFLAGS   := -B$(CLIB_SDK)/ -specs=riscos64.specs -std=gnu17 -O2 -Wall -Wextra -Werror \
            -I$(OSLIB)/work/include

.PHONY: test clean
test: $(WORK)/oslibtest $(WORK)/layout.o

$(WORK)/all.c: $(wildcard $(OSLIB)/work/include/oslib/*.h)
	@mkdir -p $(WORK)
	@for h in $(OSLIB)/work/include/oslib/*.h; do echo "#include \"oslib/$$(basename $$h)\""; done > $@
	@echo "int main(void) { return 0; }" >> $@

$(WORK)/all.o: $(WORK)/all.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/layout.o: test/layout.c $(WORK)/all.o
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/oslibtest: test/oslibtest.c $(WORK)/all.o
	$(CC) $(CFLAGS) -o $@ $< -L$(OSLIB)/work -loslib
	@echo "OSLib: every header builds together, the blocks keep their sizes, and oslibtest links"

clean:
	rm -r $(WORK)
