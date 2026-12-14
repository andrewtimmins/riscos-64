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
# DebugLib: the source-level debugger's engine (ReadMe).
#
#   gmake           work/libdebug.a for RISC OS (the SDK's C library), and
#                   work/inc/debuglib.h
#   gmake hosttest  the DWARF reader and the engine on this computer: the
#                   test program built by our GCC 16 and by the host's
#                   AArch64 Linux GCC at -O0, -Og and -O2, read statically;
#                   the Linux builds debugged live under qemu-aarch64-static
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK    := work
NAMES   := elf dwarf line frame loc value expr session tcp local disasm
OBJ     := $(patsubst %,$(WORK)/o/%.o,$(NAMES))
HOSTOBJ := $(patsubst %,$(WORK)/host/%.o,$(filter-out local,$(NAMES)))
HOSTCC  ?= gcc
LINUXCC ?= aarch64-linux-gnu-gcc
PINC    := $(WORK)/pinc
CFLAGS  := $(SDK_CFLAGS) -I$(PINC) -Wno-shadow -Wno-format-truncation
HFLAGS  := -DDL_HOST -std=c11 -O1 -g -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-format-truncation -I$(PINC) -fsanitize=address,undefined

.PHONY: all hosttest dltest clean

all: $(WORK)/libdebug.a $(WORK)/inc/debuglib.h

# The headers by the names the sources include them by.
$(PINC)/.done: h/debuglib h/dlpriv
	@mkdir -p $(PINC)
	@for h in debuglib dlpriv; do ln -sf $(abspath h)/$$h $(PINC)/$$h.h; done
	@touch $@

$(WORK)/inc/debuglib.h: h/debuglib
	@mkdir -p $(dir $@)
	cp $< $@

$(WORK)/o/%.o: c/% $(PINC)/.done $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/libdebug.a: $(OBJ)
	$(AR) rcs $@ $^

$(WORK)/host/%.o: c/% $(PINC)/.done
	@mkdir -p $(dir $@)
	$(HOSTCC) $(HFLAGS) -x c -c -o $@ $<

$(WORK)/host/test: hosttest/test.c $(HOSTOBJ)
	$(HOSTCC) $(HFLAGS) -o $@ $^

# The test program, built every way a debug image comes.
PROGS := $(WORK)/host/prog-linux-O0 $(WORK)/host/prog-linux-Og $(WORK)/host/prog-linux-O2
$(WORK)/host/prog-linux-%: hosttest/prog.c
	@mkdir -p $(dir $@)
	$(LINUXCC) -static -g -$* -o $@ $<
$(WORK)/host/prog-riscos-%: hosttest/prog.c $(SDK_LIBS)
	@mkdir -p $(dir $@)
	$(CC) $(SDK_FLAGS) -g -$* -o $@ $<

hosttest: $(WORK)/host/test $(PROGS)
	@set -e; for p in $(PROGS); do $(WORK)/host/test static $$p hosttest/prog.c; done
	@set -e; for p in $(WORK)/host/prog-linux-O0 $(WORK)/host/prog-linux-Og; do \
	  $(WORK)/host/test live $$p hosttest/prog.c; done
	@if [ -f $(SDK_LIBC) ]; then set -e; \
	  $(MAKE) -s $(WORK)/host/prog-riscos-O0 $(WORK)/host/prog-riscos-Og; \
	  for p in $(WORK)/host/prog-riscos-O0 $(WORK)/host/prog-riscos-Og; do \
	    $(WORK)/host/test static $$p hosttest/prog.c; done; \
	else echo "(the SDK is not built: the RISC OS images are not tested)"; fi

# The same tests on RISC OS, through the Debugger module (its SWIs):
# work/dltest and work/prog (prog.c at -O0), to put on a machine and run
# as "dltest live prog prog/c".
dltest: $(WORK)/dltest $(WORK)/prog
$(WORK)/dltest: hosttest/test.c $(WORK)/libdebug.a
	$(CC) $(CFLAGS) -o $@ $< $(WORK)/libdebug.a
$(WORK)/prog: hosttest/prog.c $(SDK_LIBS)
	$(CC) $(SDK_FLAGS) -g -O0 -o $@ $<

clean:
	rm -rf $(WORK)
