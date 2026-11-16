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
# musl, the POSIX C library for native RiscOS-64 programs, beside KernelLib
# (ReadMe).  musl 1.2.6 is in upstream/ as released, with the GB18030
# patch of 03/04/2026; RiscOS-64's arch and system-call layer are in
# riscos64/, laid over a copy of it in work/build.
#
#   gmake          work/sdk: include/, lib/ (libc.a, crt1.o, crti.o, crtn.o,
#                  riscos64.ld) and riscos64-musl.specs; and the test programs
#                  in work/test
#   gmake clean
#
# A program is built with the stock compiler and the specs file:
#   aarch64-elf-gcc -specs=work/sdk/riscos64-musl.specs -O2 -o prog prog.c

include ../../../Tools/mk/base.mk

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
STRIP    := $(CROSS)strip

TOOLS    := ../../../Tools
SWIGEN   := $(TOOLS)/work/bin/swigen
OS_SWIS  := ../../Kernel/SWIs

WORK     := work
BUILD    := $(WORK)/build
SDK      := $(abspath $(WORK)/sdk)
TESTOUT  := $(WORK)/test

# Everything is compiled with X18 left alone (Doc.Interface.ABI,
# "Registers"), and with atomics inline: libgcc's out-of-line ones decide
# on LSE through Linux's getauxval, and the Pi 3 has no LSE anyway.
MUSL_CFLAGS := -O2 -ffixed-x18 -mno-outline-atomics

OVERLAY  := $(shell find riscos64 -type f)
UPSTREAM := $(shell find upstream -type f)

comma    := ,

TESTS    := t_stdio t_malloc t_math t_printf t_setjmp t_dirent t_pthread t_time t_socket t_posix t_poll t_poll20

.PHONY: all sdk tests clean FORCE
.SECONDARY:

all: sdk tests

sdk: $(SDK)/riscos64-musl.specs

$(SWIGEN): FORCE
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# The build tree: musl as released; the riscos64 arch made of AArch64's
# (its headers and its assembler and C for string, maths, setjmp, fenv,
# TLS), less the files that make Linux system calls, which riscos64/
# replaces; then the system-call layer and the OS's SWI numbers and
# errnos from the kernel's SWI definitions (Tools.swigen).
$(BUILD)/config.mak: $(OVERLAY) $(UPSTREAM) $(OS_SWIS) $(SWIGEN) GNUmakefile
	rm -rf $(BUILD)
	mkdir -p $(BUILD)
	cp -a upstream/. $(BUILD)/
	cp -a $(BUILD)/arch/aarch64 $(BUILD)/arch/riscos64
	cp -a $(BUILD)/crt/aarch64 $(BUILD)/crt/riscos64
	for d in $(BUILD)/src/*/aarch64; do cp -a $$d $${d%aarch64}riscos64; done
	rm -f $(BUILD)/src/thread/riscos64/clone.s $(BUILD)/src/thread/riscos64/__unmapself.s \
	      $(BUILD)/src/process/riscos64/vfork.s
	cp -a riscos64/. $(BUILD)/
	$(SWIGEN) -n $(BUILD)/src/riscos/swinums_os.h $(OS_SWIS)
	$(SWIGEN) -e $(BUILD)/src/riscos/errnos.c $(OS_SWIS)
	sed -i -e 's/^#include "errno.h"/#include <errno.h>/' \
	       -e 's/\b__errno_of_error\b/__riscos_errno_of_error/' $(BUILD)/src/riscos/errnos.c
	cd $(BUILD) && ./configure --target=aarch64 --prefix=/ --disable-shared \
	    CC=$(CC) CROSS_COMPILE=$(CROSS) CFLAGS="$(MUSL_CFLAGS)" >configure.log
	sed -i -e 's/^ARCH = aarch64$$/ARCH = riscos64/' $(BUILD)/config.mak
	grep -q '^ARCH = riscos64$$' $(BUILD)/config.mak

$(SDK)/lib/libc.a: $(BUILD)/config.mak
	$(MAKE) -C $(BUILD) -j8 lib/libc.a lib/crt1.o lib/crti.o lib/crtn.o >$(BUILD)/build.log 2>&1 || \
	  { grep -E 'error|Error' $(BUILD)/build.log | grep -v -- '-Werror' ; exit 1; }
	! grep -E 'warning:' $(BUILD)/build.log | grep -E 'src/riscos/|riscos64/'
	$(MAKE) -C $(BUILD) DESTDIR=$(SDK) prefix= install-headers install-libs >/dev/null

$(SDK)/lib/riscos64.ld: sdk/riscos64.ld $(SDK)/lib/libc.a
	cp $< $@

$(SDK)/riscos64-musl.specs: sdk/riscos64-musl.specs.in $(SDK)/lib/libc.a $(SDK)/lib/riscos64.ld
	sed -e 's|@SDK@|$(SDK)|g' $< >$@

# The test programs (ReadMe, "Tests"), each an ELF program of type &E1F.
tests: $(addprefix $(TESTOUT)/,$(addsuffix $(comma)e1f,$(TESTS)))

$(TESTOUT)/%.elf: test/%.c $(SDK)/riscos64-musl.specs
	@mkdir -p $(TESTOUT)
	$(CC) -specs=$(SDK)/riscos64-musl.specs -O2 -Wall -Wextra -Werror -o $@ $< -lm

$(TESTOUT)/%$(comma)e1f: $(TESTOUT)/%.elf
	$(STRIP) -o $@ $<

clean:
	rm -rf $(WORK)
