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
# The SDK for native RiscOS-64 programs: one C library in two layers
# (Doc.Plans.SDK).  musl 1.2.6 (Sources.Lib.musl) is C11 and POSIX; the
# RISC OS layer is kernel.h, swis.h and riscos.h (KernelLib's RISC OS interface,
# built here again on musl's headers) and this component's own:
# appspace.h, filenames.h, filetypes.h and oserror.h.  One include
# directory, two libraries linked as one, one specs file.
#
#   gmake          work/sdk: include/, lib/ (libc.a, libriscos.a, crt1.o,
#                  crti.o, crtn.o, riscos64.ld) and riscos64.specs; the
#                  proof program, musl's test programs and !Example built
#                  on it, in work/test
#   gmake clean
#
# A program is built with the stock compiler and the specs file:
#   aarch64-elf-gcc -specs=<this>/work/sdk/riscos64.specs -O2 -o prog prog.c

include ../../../Tools/mk/base.mk

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
AR       := $(CROSS)ar
NM       := $(CROSS)nm
STRIP    := $(CROSS)strip

TOOLS    := ../../../Tools
SWIGEN   := $(TOOLS)/work/bin/swigen
OS_SWIS  := ../../Kernel/SWIs
MUSL     := ../musl
KERNELLIB     := ../KernelLib
DEMO     := ../../Desktop/Demo

WORK     := work
SDK      := $(abspath $(WORK)/sdk)
# The SDK's own files, under one name so that the specs file finds them
# through the compiler's search for startfiles (-B, or the toolchain's own
# lib directory once installed there) and holds no absolute name.
SDKDIR   := $(SDK)/riscos64
OBJ      := $(WORK)/o
TESTOUT  := $(WORK)/test
SPECS    := $(SDK)/riscos64.specs

# The RISC OS layer.  KernelLib's RISC OS interface files are used where they
# are, not copied, until KernelLib's last user has moved to the SDK; they call
# nothing but each other, so they build on musl's headers unchanged.
KERNELLIB_HEADERS := kernel swis riscos swinums messages
KERNELLIB_SOURCES := swi kernel swix messages
OWN_HEADERS  := appspace filenames filetypes oserror
OWN_SOURCES  := appspace filenames filetypes oserror
LAYER_OBJS   := $(addprefix $(OBJ)/clib_,$(addsuffix .o,$(KERNELLIB_SOURCES))) \
                $(addprefix $(OBJ)/,$(addsuffix .o,$(OWN_SOURCES))) $(OBJ)/errnos.o

# How a program is built on it: -B names the SDK's directory, wherever it
# is; installed in the toolchain (gmake install), -specs=riscos64.specs
# alone does.
USE_SDK  := -B$(SDK)/ -specs=riscos64.specs

CFLAGS   := $(USE_SDK) -MMD -MP -std=c11 -O2 -g -Wall -Wextra -Werror -Wshadow \
            -Wstrict-prototypes

comma    := ,
MUSL_TESTS := t_stdio t_malloc t_math t_printf t_setjmp t_dirent t_pthread t_time t_socket t_posix

.PHONY: all sdk tests ports clean install cxx FORCE
.SECONDARY:

all: sdk tests

sdk: $(SPECS) $(SDKDIR)/lib/libriscos.a $(SDK)/.oslib

FORCE:

$(SWIGEN): FORCE
	@$(MAKE) -s -C $(TOOLS)

$(MUSL)/work/sdk/lib/libc.a: FORCE
	@$(MAKE) -s -C $(MUSL) sdk

# musl's part of the SDK, as musl builds it; then the RISC OS layer's
# headers beside its own in one directory.  A header of the layer that
# musl also has would hide one of the two, so the build stops on one.
$(SDK)/.headers: $(MUSL)/work/sdk/lib/libc.a $(addprefix $(KERNELLIB)/h/,$(KERNELLIB_HEADERS)) \
                 $(addprefix h/,$(OWN_HEADERS)) $(OS_SWIS) $(SWIGEN) GNUmakefile
	rm -rf $(SDK)
	mkdir -p $(SDKDIR)
	cp -a $(MUSL)/work/sdk/include $(MUSL)/work/sdk/lib $(SDKDIR)/
	@for h in $(KERNELLIB_HEADERS) $(OWN_HEADERS) swinums_os; do \
	  if [ -e $(SDKDIR)/include/$$h.h ]; then \
	    echo "SDK: musl has $$h.h too, which the RISC OS layer's would hide"; exit 1; \
	  fi; \
	done
	for h in $(KERNELLIB_HEADERS); do cp $(KERNELLIB)/h/$$h $(SDKDIR)/include/$$h.h; done
	for h in $(OWN_HEADERS); do cp h/$$h $(SDKDIR)/include/$$h.h; done
	$(SWIGEN) -n $(SDKDIR)/include/swinums_os.h $(OS_SWIS)
	touch $@

$(SPECS): sdk/riscos64.specs $(SDK)/.headers
	cp $< $@

# OSLib-style headers (Doc.Plans.SDK, 8): include/oslib/<name>.h, typed
# veneers made by Tools.swigen -o from each module's SWI definitions, and
# oslib/types.h, what they share.  The kernel's give OS_SpriteOp's.
OSLIB_SWIS := osspriteop:$(OS_SWIS) wimp:../../Desktop/Wimp/SWIs \
              colourtrans:../../Video/Render/Colours/SWIs \
              font:../../Video/Render/Fonts/FontManager/SWIs \
              draw:../../Video/Render/Draw/SWIs hourglass:../../Video/Render/Hourglass/SWIs \
              messagetrans:../../Internat/MsgTrans/SWIs

$(SDK)/.oslib: $(SDK)/.headers h/oslib_types $(foreach o,$(OSLIB_SWIS),$(word 2,$(subst :, ,$(o)))) $(SWIGEN)
	mkdir -p $(SDKDIR)/include/oslib
	cp h/oslib_types $(SDKDIR)/include/oslib/types.h
	@for o in $(OSLIB_SWIS); do \
	  echo "$(SWIGEN) -o $(SDKDIR)/include/oslib/$${o%%:*}.h $${o#*:}"; \
	  $(SWIGEN) -o $(SDKDIR)/include/oslib/$${o%%:*}.h $${o#*:} || exit 1; done
	touch $@

$(OBJ)/clib_%.o: $(KERNELLIB)/c/% $(SPECS)
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.o: c/% $(SPECS)
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# Each OS error's errno, from the SWI definitions (Tools.swigen -e), as
# KernelLib's and musl's tables are made.
$(OBJ)/errnos.c: $(OS_SWIS) $(SWIGEN)
	@mkdir -p $(OBJ)
	$(SWIGEN) -e $@ $(OS_SWIS)

$(OBJ)/errnos.o: $(OBJ)/errnos.c $(SPECS)
	$(CC) $(CFLAGS) -c -o $@ $<

# The layer's library.  Nothing in it may define what musl's libc.a
# defines: the two are linked as one library, and a name in both would
# be taken from whichever the linker met first.
$(SDKDIR)/lib/libriscos.a: $(LAYER_OBJS)
	$(NM) -g --defined-only $(LAYER_OBJS) | awk 'NF == 3 {print $$3}' | sort -u >$(OBJ)/layer.names
	$(NM) -g --defined-only $(SDKDIR)/lib/libc.a 2>/dev/null | awk 'NF == 3 {print $$3}' | sort -u >$(OBJ)/musl.names
	@both="$$(comm -12 $(OBJ)/layer.names $(OBJ)/musl.names | tr '\n' ' ')"; \
	 if [ -n "$$both" ]; then echo "SDK: the RISC OS layer and musl both define: $$both"; exit 1; fi
	rm -f $@
	$(AR) rcs $@ $^

# --- programs built on the SDK -------------------------------------------
#
# t_blend: the proof that one program uses both layers (ReadMe, "Tests").
# musl's own test programs, built here on the whole SDK.  !Example
# (Desktop.Demo), an existing native application, built on the SDK
# instead of KernelLib.

tests: $(TESTOUT)/t_blend$(comma)e1f $(TESTOUT)/t_random$(comma)e1f $(TESTOUT)/portexec$(comma)e1f \
       $(TESTOUT)/Example$(comma)e1f \
       $(addprefix $(TESTOUT)/musl/,$(addsuffix $(comma)e1f,$(MUSL_TESTS)))

$(TESTOUT)/t_blend.elf: test/c/t_blend $(SPECS) $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -Wno-format-truncation -D_GNU_SOURCE -x c -o $@ $< -x none -lm

$(TESTOUT)/portexec.elf: test/c/portexec $(SPECS) $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -x c -o $@ $<

$(TESTOUT)/t_random.elf: test/c/t_random $(SPECS) $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -x c -o $@ $<

$(TESTOUT)/Example.elf: $(DEMO)/c/example $(SPECS) $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -x c -o $@ $<

$(TESTOUT)/musl/%.elf: $(MUSL)/test/%.c $(SPECS) $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)/musl
	$(CC) $(USE_SDK) -O2 -Wall -Wextra -Werror -o $@ $< -lm

$(TESTOUT)/%$(comma)e1f: $(TESTOUT)/%.elf
	$(STRIP) -o $@ $<

-include $(wildcard $(OBJ)/*.d) $(wildcard $(TESTOUT)/*.d)

# The porting libraries (Doc.Plans.SDK, "Porting libraries"), each built on
# the SDK with its own tests and installed into it, in the order they need
# each other.  Making the SDK again starts it afresh, so they go in again.
# C++ (gmake cxx) comes first, for HarfBuzz.
PORTS := zlib bzip2 libpng libjpeg freetype libxml2 openssl curl harfbuzz

ports: sdk cxx
	@for p in $(PORTS); do $(MAKE) -C ../$$p install || exit 1; done

# Into the toolchain's own lib directory (or DESTDIR), where the compiler
# looks for startfiles, so that -specs=riscos64.specs needs no -B.
DESTDIR  ?= $(abspath $(dir $(shell $(CC) -print-libgcc-file-name))../../../../$(patsubst %-,%,$(CROSS))/lib)

# What has been made, as it is: making the SDK again would start it afresh
# and lose the ports and C++ installed into it.
install:
	@test -e $(SDKDIR)/lib/libc.a || { echo "SDK: gmake sdk (and ports) first"; exit 1; }
	mkdir -p $(DESTDIR)
	rm -rf $(DESTDIR)/riscos64
	cp -a $(SDKDIR) $(SPECS) $(DESTDIR)/

# C++ (Doc.Plans.SDK, "C++"): from a stage made by cxx/mkgcc, the
# runtime built on this SDK (libgcc with its unwinder, crtbegin and crtend,
# libsupc++, libstdc++ and its headers) into the SDK, and the C++ driver and
# compiler beside the C ones in the toolchain (TOOLCHAIN).  The specs file
# links libgcc and the crt files from riscos64/lib, so C programs share them.
GCC_STAGE ?= /projects/riscos-64/gccbuild/stage
TOOLCHAIN ?= /opt/aarch64-elf
GCC_VER   := 16.2.0
CXX_LIBS  := libstdc++.a libsupc++.a libstdc++exp.a libstdc++fs.a
# The C++ driver: on the PATH if it has been linked there, else the
# toolchain's own.
CXX       := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(TOOLCHAIN)/bin/$(CROSS)g++)

cxx: sdk
	cp $(addprefix $(GCC_STAGE)$(TOOLCHAIN)/lib/gcc/aarch64-elf/$(GCC_VER)/,libgcc.a crtbegin.o crtend.o) \
	   $(SDKDIR)/lib/
	cp $(addprefix $(GCC_STAGE)$(TOOLCHAIN)/aarch64-unknown-linux-musl/lib/,$(CXX_LIBS)) $(SDKDIR)/lib/
	rm -rf $(SDKDIR)/include/c++
	mkdir -p $(SDKDIR)/include/c++
	cp -a $(GCC_STAGE)$(TOOLCHAIN)/aarch64-elf/include/c++/$(GCC_VER) $(SDKDIR)/include/c++/
	cp $(GCC_STAGE)$(TOOLCHAIN)/bin/aarch64-elf-g++ $(GCC_STAGE)$(TOOLCHAIN)/bin/aarch64-elf-c++ \
	   $(TOOLCHAIN)/bin/
	cp $(GCC_STAGE)$(TOOLCHAIN)/libexec/gcc/aarch64-elf/$(GCC_VER)/cc1plus \
	   $(TOOLCHAIN)/libexec/gcc/aarch64-elf/$(GCC_VER)/

$(TESTOUT)/t_cxx.elf: test/cxx/t_cxx $(SPECS) $(SDKDIR)/lib/libstdc++.a
	@mkdir -p $(TESTOUT)
	$(CXX) $(USE_SDK) -std=c++17 -O2 -g -Wall -Wextra -Werror -x c++ -o $@ $<

clean:
	rm -rf $(WORK)
