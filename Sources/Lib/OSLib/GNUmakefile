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
# The OSLib-style headers are made by CLib's makefile (gmake -C ../CLib sdk,
# OSLIB_SWIS) from swis/ and the components' SWI definitions.  This checks
# them:
#
#   gmake test    every header, included together, builds with no warning
#                 (-Wall -Wextra), and test/oslibtest.c links, against the
#                 SDK CLib built
#   gmake clean

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
CLIB_SDK := $(abspath ../CLib/work/sdk)
WORK     := work
CFLAGS   := -B$(CLIB_SDK)/ -specs=riscos64.specs -std=gnu17 -O2 -Wall -Wextra -Werror

.PHONY: test clean
test: $(WORK)/oslibtest

$(WORK)/all.c: $(wildcard $(CLIB_SDK)/riscos64/include/oslib/*.h)
	@mkdir -p $(WORK)
	@for h in $(CLIB_SDK)/riscos64/include/oslib/*.h; do echo "#include \"oslib/$$(basename $$h)\""; done > $@
	@echo "int main(void) { return 0; }" >> $@

$(WORK)/all.o: $(WORK)/all.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/oslibtest: test/oslibtest.c $(WORK)/all.o
	$(CC) $(CFLAGS) -o $@ $<
	@echo "OSLib: every header builds, and oslibtest links"

clean:
	$(RM) -r $(WORK)
