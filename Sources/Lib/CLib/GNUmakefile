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
# CLib, the C library every native RiscOS-64 program links (Doc.Plans.SDK;
# ReadMe): musl 1.2.6 (upstream/, as released) for C11 and POSIX, with its
# system calls made SWIs by the layer in riscos64/syscalls, laid over a
# copy of upstream in work/build; and the RISC OS layer, libriscos.a
# (riscos64/c, riscos64/h: appspace.h, filenames.h, filetypes.h and
# oserror.h, with kernel.h, swis.h and riscos.h, KernelLib's RISC OS
# interface built again on musl's headers).  One include directory, two
# libraries linked as one, one specs file: that is the SDK, in work/sdk,
# installed into the toolchain by gmake install.
#
#   gmake          work/sdk: riscos64.specs and riscos64/ (include/, lib/:
#                  libc.a, libriscos.a, crt1.o, crti.o, crtn.o, riscos64.ld,
#                  and GCC's run-time files: crtbegin.o, crtend.o, libgcc.a,
#                  libstdc++ and its headers, below); and the test programs
#                  in work/test
#   gmake cxx      sdk, and the C++ compiler into the toolchain (below)
#   gmake ports    cxx, then every port in PORTS, built on it and installed
#   gmake install  work/sdk into the toolchain's lib directory (DESTDIR)
#   gmake clean
#
# A program is built with the stock compiler and the specs file:
#   aarch64-elf-gcc -B<this>/work/sdk/ -specs=riscos64.specs -O2 -o prog prog.c
# or, once installed, with -specs=riscos64.specs alone.  A component's
# makefile includes Tools.mk.sdk/mk for SDK_CFLAGS and SDK_LDFLAGS.

include ../../../Tools/mk/base.mk

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
AR       := $(CROSS)ar
NM       := $(CROSS)nm
STRIP    := $(CROSS)strip

TOOLS    := ../../../Tools
SWIGEN   := $(TOOLS)/work/bin/swigen
OS_SWIS  := ../../Kernel/SWIs
KERNELLIB := ../KernelLib
DEMO     := ../../Desktop/Demo

WORK     := work
BUILD    := $(WORK)/build
SDK      := $(abspath $(WORK)/sdk)
# The SDK's own files, under one name so that the specs file finds them
# through the compiler's search for startfiles (-B, or the toolchain's own
# lib directory once installed there) and holds no absolute name.
SDKDIR   := $(SDK)/riscos64
OBJ      := $(WORK)/o
TESTOUT  := $(WORK)/test
SPECS    := $(SDK)/riscos64.specs

# Everything of musl's is compiled with X18 left alone (Doc.Interface.ABI,
# "Registers"), and with atomics inline: libgcc's out-of-line ones decide
# on LSE through Linux's getauxval, and the Pi 3 has no LSE anyway.
MUSL_CFLAGS := -O2 -ffixed-x18 -mno-outline-atomics

SYSCALLS := $(shell find riscos64/syscalls -type f)
# The malloc (mimalloc/ReadMe): mimalloc, or musl's own with MALLOC=mallocng.
MALLOC   ?= mimalloc
MIMALLOC := $(shell find mimalloc -type f)
MI_INCLUDE := $(shell $(CROSS)gcc -print-file-name=include)
# glibc's front door (Doc.Plans.LinuxBinaries 2.4): libc.so carries glibc's
# symbol versions, made by riscos64/glibc/mkversion from its ABI list, and
# the objects glibc-built programs copy are bound at run time.  The front
# door's code is riscos64/syscalls/ldso/riscos64, which musl's build links
# into libc.so only.
GLIBC    := $(wildcard riscos64/glibc/*)

# Before anything is built: our files that replace musl's (riscos64/OVERLAYS)
# must each still be over the musl file they were taken from, and every
# replacement must be listed (ReadMe, "Updating musl").  The messages come
# from the script, to stderr.
ifneq ($(MAKECMDGOALS),clean)
ifneq ($(shell python3 -I riscos64/checkoverlays >&2 || echo failed),)
$(error CLib: riscos64/OVERLAYS does not match upstream: see above)
endif
endif
UPSTREAM := $(shell find upstream -type f)

# The RISC OS layer.  KernelLib's RISC OS interface files are used where
# they are, not copied: they call nothing but each other, so they build
# on musl's headers unchanged, and there is one kernel.h in the tree.
KERNELLIB_HEADERS := kernel swis riscos swinums messages services vfs gfxengine fsx pinpanels
KERNELLIB_SOURCES := swi kernel swix messages fsx
OWN_HEADERS  := appspace asmport filenames filetypes inotifyname ioring oauth oserror osthread
# Linux UAPI headers a port includes by name (include/linux/): constants
# only, none of the kernel's calls.
LINUX_HEADERS := input-event-codes.h
OWN_SOURCES  := appspace filenames filetypes inotifyname ioring oserror osthread
LAYER_OBJS   := $(addprefix $(OBJ)/kernellib_,$(addsuffix .o,$(KERNELLIB_SOURCES))) \
                $(addprefix $(OBJ)/,$(addsuffix .o,$(OWN_SOURCES))) $(OBJ)/errnos.o

# How a program is built on it: -B names the SDK's directory, wherever it
# is; installed in the toolchain (gmake install), -specs=riscos64.specs
# alone does.
USE_SDK  := -B$(SDK)/ -specs=riscos64.specs

CFLAGS   := $(USE_SDK) -MMD -MP -std=c11 -O2 -g -Wall -Wextra -Werror -Wshadow \
            -Wstrict-prototypes

comma    := ,
POSIX_TESTS := t_stdio t_malloc t_math t_printf t_setjmp t_dirent t_pthread t_time t_socket \
               t_posix t_poll t_poll20 t_pollmix t_creds t_users t_unix t_statvfs t_fallocate t_ctty t_mkdirx \
               t_ptyout t_jobctl t_locks t_dlself t_realpath t_sigthreads t_typed t_wsl1 t_inotify t_procfd t_epollnest t_epollet t_wakestress t_mapfork t_forkpty t_dotdot t_orphan t_fschange t_osnames t_osthreads t_vforkexec

.PHONY: all sdk tests ports clean install cxx glibctest cxxrttest hosttest FORCE
.SECONDARY:

all: sdk tests

sdk: $(SPECS) $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libriscos.a $(SDK)/.oslib $(SDK)/.glibcabi \
     $(WORK)/sdk-runtime.stamp

FORCE:

$(SWIGEN): FORCE
	@$(MAKE) -s -C $(TOOLS)

# --- musl ----------------------------------------------------------------
#
# The build tree: musl as released; the riscos64 arch made of AArch64's
# (its headers and its assembler and C for string, maths, setjmp, fenv,
# TLS), less the files that make Linux system calls, which the
# system-call layer replaces; then the layer itself and the OS's SWI
# numbers and errnos from the kernel's SWI definitions (Tools.swigen).
# Making it again starts the SDK afresh: what the ports and cxx installed
# goes in again.
$(BUILD)/config.mak: $(SYSCALLS) $(UPSTREAM) $(OS_SWIS) $(SWIGEN) GNUmakefile $(GLIBC) $(MIMALLOC)
	rm -rf $(BUILD) $(SDK)
	mkdir -p $(BUILD)
	cp -a upstream/. $(BUILD)/
	cp -a $(BUILD)/arch/aarch64 $(BUILD)/arch/riscos64
	cp -a $(BUILD)/crt/aarch64 $(BUILD)/crt/riscos64
	for d in $(BUILD)/src/*/aarch64; do cp -a $$d $${d%aarch64}riscos64; done
	rm -f $(BUILD)/src/thread/riscos64/clone.s $(BUILD)/src/thread/riscos64/__unmapself.s \
	      $(BUILD)/src/process/riscos64/vfork.s
	cp -a riscos64/syscalls/. $(BUILD)/
	if [ "$(MALLOC)" = mimalloc ]; then \
	  cp -a mimalloc $(BUILD)/src/malloc/mimalloc/mi; \
	  mkdir -p $(BUILD)/src/malloc/mimalloc/mi/sys; \
	  cp $(MI_INCLUDE)/stdatomic.h $(BUILD)/src/malloc/mimalloc/mi/sys/; \
	else rm -rf $(BUILD)/src/malloc/mimalloc; fi
	$(SWIGEN) -n $(BUILD)/src/riscos/swinums_os.h $(OS_SWIS)
	$(SWIGEN) -e $(BUILD)/src/riscos/errnos.c $(OS_SWIS)
	sed -i -e 's/^#include "errno.h"/#include <errno.h>/' \
	       -e 's/\b__errno_of_error\b/__riscos_errno_of_error/' $(BUILD)/src/riscos/errnos.c
	cd $(BUILD) && ./configure --target=aarch64 --prefix=/ --enable-shared --with-malloc=$(MALLOC) \
	    CC=$(CC) CROSS_COMPILE=$(CROSS) CFLAGS="$(MUSL_CFLAGS)" \
	    LDFLAGS="-Wl,-z,max-page-size=4096 -Wl,-z,common-page-size=4096" >configure.log
	sed -i -e 's/^ARCH = aarch64$$/ARCH = riscos64/' $(BUILD)/config.mak
	grep -q '^ARCH = riscos64$$' $(BUILD)/config.mak
	python3 -I riscos64/glibc/mkversion riscos64/glibc/abi $(BUILD)/glibc.ver
	echo 'LDFLAGS += -Wl,--version-script=$(abspath $(BUILD))/glibc.ver -Wl,--dynamic-list=$(abspath riscos64/glibc/dynamic.list)' \
	    >>$(BUILD)/config.mak
	# mimalloc's glue (src/malloc/mimalloc): C11, its own headers and the
	# compiler's stdatomic.h, which musl's -nostdinc leaves out.
	echo 'obj/src/malloc/mimalloc/glue.o obj/src/malloc/mimalloc/glue.lo: CFLAGS_ALL += -std=gnu11 -fvisibility=hidden -I$(abspath $(BUILD))/src/malloc/mimalloc/mi/include -I$(abspath $(BUILD))/src/malloc/mimalloc/mi/sys -Wno-error' \
	    >>$(BUILD)/config.mak

# musl's part of the SDK, as musl installs it: its headers and libraries
# into riscos64/, and its link script beside them.  libc.so too, for ports
# linked dynamically (riscos64-dynamic.specs, below): musl's libc.so is
# its own dynamic loader, the same file installed as
# /lib/ld-musl-aarch64.so.1 in !Unix (Doc.Plans.UnixEnv 1.3).  Our own
# programs stay static.
$(SDKDIR)/lib/libc.a: $(BUILD)/config.mak riscos64/riscos64.ld
	$(MAKE) -C $(BUILD) -j8 lib/libc.a lib/crt1.o lib/crti.o lib/crtn.o lib/Scrt1.o \
	    lib/libc.so >$(BUILD)/build.log 2>&1 || \
	  { grep -E 'error|Error' $(BUILD)/build.log | grep -v -- '-Werror' ; exit 1; }
	! grep -E 'warning:' $(BUILD)/build.log | grep -E 'src/riscos/|riscos64/|ldso/'
	mkdir -p $(SDKDIR)
	$(MAKE) -C $(BUILD) DESTDIR=$(SDKDIR) prefix= install-headers install-libs >/dev/null
	rm -f $(SDKDIR)/lib/ld-musl-*.so.1
	cp riscos64/riscos64.ld $(SDKDIR)/lib/

# glibc's front door, checked: every name and version that real Debian
# programs import of libc.so.6 (riscos64/glibc/needed, and needed-debian-desktop
# for the larger desktop programs and Debian libraries) is libc.so's.
$(SDK)/.glibcabi: $(SDKDIR)/lib/libc.a $(wildcard riscos64/glibc/needed*) riscos64/glibc/checkabi
	python3 -I riscos64/glibc/checkabi $(CROSS)readelf $(SDKDIR)/lib/libc.so $(wildcard riscos64/glibc/needed*)
	touch $@

# A program built as Debian builds one, linked against libc.so as
# libc.so.6, and checked as the loader's glibc mode will check it
# (test/glibc/mkglibctest).  It needs Debian's libc6-dev and linux-libc-dev
# unpacked (dpkg-deb -x), which are never in the tree:
#   gmake glibctest LIBC6_DEV=<dir> LINUX_LIBC_DEV=<dir>
glibctest: sdk
	@test -n "$(LIBC6_DEV)" -a -n "$(LINUX_LIBC_DEV)" || { echo "CLib: glibctest needs LIBC6_DEV and LINUX_LIBC_DEV"; exit 1; }
	test/glibc/mkglibctest $(LIBC6_DEV) $(LINUX_LIBC_DEV) $(TESTOUT)/glibc

# --- the RISC OS layer ---------------------------------------------------
#
# Its headers beside musl's in the one directory.  A header of the layer
# that musl also has would hide one of the two, so the build stops on one.
$(SDK)/.headers: $(SDKDIR)/lib/libc.a $(addprefix $(KERNELLIB)/h/,$(KERNELLIB_HEADERS)) \
                 $(addprefix riscos64/h/,$(OWN_HEADERS)) $(addprefix riscos64/h/linux/,$(LINUX_HEADERS)) $(OS_SWIS) $(SWIGEN) GNUmakefile
	@for h in $(KERNELLIB_HEADERS) $(OWN_HEADERS) swinums_os; do \
	  if [ -e $(SDKDIR)/include/$$h.h ] && ! [ -e $@ ]; then \
	    echo "CLib: musl has $$h.h too, which the RISC OS layer's would hide"; exit 1; \
	  fi; \
	done
	for h in $(KERNELLIB_HEADERS); do cp $(KERNELLIB)/h/$$h $(SDKDIR)/include/$$h.h; done
	for h in $(OWN_HEADERS); do cp riscos64/h/$$h $(SDKDIR)/include/$$h.h; done
	mkdir -p $(SDKDIR)/include/linux
	for h in $(LINUX_HEADERS); do cp riscos64/h/linux/$$h $(SDKDIR)/include/linux/$$h; done
	$(SWIGEN) -n $(SDKDIR)/include/swinums_os.h $(OS_SWIS)
	touch $@

# The specs take -pthread as a Linux GCC does (gnu-user.h): it defines
# _REENTRANT, and the threads are in libc (musl's libpthread is empty).
# aarch64-elf's driver does not know the option, but takes any switch a
# spec names; OpenSSL, curl and Python's builds pass it.
$(SPECS): riscos64/riscos64.specs $(SDK)/.headers
	cp $< $@

# A port linked dynamically, as a Linux program is: position-independent,
# libc.so through /lib/ld-musl-aarch64.so.1 (Doc.Plans.UnixEnv 1.4).
$(SDK)/riscos64-dynamic.specs: riscos64/riscos64-dynamic.specs $(SDK)/.headers
	cp $< $@

# OSLib (Doc.SDK 16.6, Doc.Licences.OldLibraries): the real OSLib 7.00, built
# in ../OSLib-upstream from its own SWI definitions by its own DefMod for
# AArch64: include/oslib/<name>.h (every module; the Toolbox's headers only)
# and lib/liboslib.a (the veneers).  It is GPL with OSLib's linking exception,
# in a directory of its own.  RiscOS-64's own SWIs (OS_Thread, SoundStream,
# AcornSSL, Notify ...) are in it too, as definitions made from the tree's SWI
# definitions or written beside them (riscos64/swi), not OSLib's.
OSLIB_DIR  := ../OSLib-upstream

# Several makes of the tree reach this at once (gmake -j): one builds OSLib,
# the others wait for it.
$(SDK)/.oslib: $(SDK)/.headers FORCE
	mkdir -p $(OSLIB_DIR)/work
	flock $(OSLIB_DIR)/work/.lock $(MAKE) -C $(OSLIB_DIR)
	mkdir -p $(SDKDIR)/include/oslib
	cp $(OSLIB_DIR)/work/include/oslib/*.h $(SDKDIR)/include/oslib/
	cp $(OSLIB_DIR)/work/liboslib.a $(SDKDIR)/lib/liboslib.a
	touch $@

# Position-independent, so that a dynamically linked port can take them
# into its executable or a shared object as well as a static program can.
$(OBJ)/kernellib_%.o: $(KERNELLIB)/c/% $(SPECS)
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -fPIC -x c -c -o $@ $<

$(OBJ)/%.o: riscos64/c/% $(SPECS)
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -fPIC -x c -c -o $@ $<

# Each OS error's errno, from the SWI definitions (Tools.swigen -e), as
# KernelLib's and musl's tables are made.
$(OBJ)/errnos.c: $(OS_SWIS) $(SWIGEN)
	@mkdir -p $(OBJ)
	$(SWIGEN) -e $@ $(OS_SWIS)

$(OBJ)/errnos.o: $(OBJ)/errnos.c $(SPECS)
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

# The layer's library.  Nothing in it may define what musl's libc.a
# defines: the two are linked as one library, and a name in both would
# be taken from whichever the linker met first.
$(SDKDIR)/lib/libriscos.a: $(LAYER_OBJS)
	$(NM) -g --defined-only $(LAYER_OBJS) | awk 'NF == 3 {print $$3}' | sort -u >$(OBJ)/layer.names
	$(NM) -g --defined-only $(SDKDIR)/lib/libc.a 2>/dev/null | awk 'NF == 3 {print $$3}' | sort -u >$(OBJ)/musl.names
	@both="$$(comm -12 $(OBJ)/layer.names $(OBJ)/musl.names | tr '\n' ' ')"; \
	 if [ -n "$$both" ]; then echo "CLib: the RISC OS layer and musl both define: $$both"; exit 1; fi
	rm -f $@
	$(AR) rcs $@ $^

# --- programs built on it ------------------------------------------------
#
# t_blend: the proof that one program uses both layers (ReadMe, "Tests").
# The POSIX test programs (test/posix, with their expected output).
# !Example (Desktop.Demo), an existing native application, built on the
# SDK instead of KernelLib.

# Dynamic linking (Doc.Plans.UnixEnv 1, steps L1 and T1), built as a port
# is with riscos64-dynamic.specs: a dynamic hello; t_dlopen, which loads
# libt_plugin.so and starts t_dynlib, a program of its own library
# libt_mylib.so.  On the machine they need /lib/ld-musl-aarch64.so.1
# (!Unix) and the libraries beside them.
DYN_SDK   := -B$(SDK)/ -specs=riscos64-dynamic.specs
DYNOUT    := $(TESTOUT)/dyn
DYN_TESTS := $(DYNOUT)/t_hello$(comma)e1f $(DYNOUT)/t_dlopen$(comma)e1f \
             $(DYNOUT)/t_dynlib$(comma)e1f $(DYNOUT)/libt_plugin.so $(DYNOUT)/libt_mylib.so \
             $(DYNOUT)/t_linuxsvc$(comma)e1f $(DYNOUT)/libt_linuxlib.so \
             $(DYNOUT)/t_dltls$(comma)e1f $(DYNOUT)/libt_tlsplug.so $(DYNOUT)/libt_tlsdep.so \
             $(DYNOUT)/libt_tlsbig.so

tests: $(TESTOUT)/t_blend$(comma)e1f $(TESTOUT)/t_random$(comma)e1f $(TESTOUT)/portexec$(comma)e1f \
       $(TESTOUT)/t_high$(comma)e1f \
       $(TESTOUT)/Example$(comma)e1f \
       $(addprefix $(TESTOUT)/posix/,$(addsuffix $(comma)e1f,$(POSIX_TESTS))) $(DYN_TESTS) hosttest

# CLib's own files built and run on the host (test/host): getenv, the CPU
# sets, and the glibc front door's obstacks, fts, *ent_r, GNU regex and
# reentrant resolver (those against the host glibc's own).
hosttest:
	$(MAKE) -C test/host CC=cc

$(TESTOUT)/t_blend.elf: test/c/t_blend $(SPECS) $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -Wno-format-truncation -D_GNU_SOURCE -x c -o $@ $< -x none -lm

$(TESTOUT)/portexec.elf: test/c/portexec $(SPECS) $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -x c -o $@ $<

$(TESTOUT)/t_random.elf: test/c/t_random $(SPECS) $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -x c -o $@ $<

# t_high: a program linked above the 32-bit module area (-appspace-high).
$(TESTOUT)/t_high.elf: test/c/t_high $(SPECS) $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -appspace-high -x c -o $@ $<

$(TESTOUT)/Example.elf: $(DEMO)/c/example $(SPECS) $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CC) $(CFLAGS) -x c -o $@ $<

$(TESTOUT)/posix/%.elf: test/posix/%.c $(SPECS) $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)/posix
	$(CC) $(USE_SDK) -O2 -Wall -Wextra -Werror -o $@ $< -lm $(TEST_LDFLAGS)

# t_dlself looks its own symbols up: they are exported as gmodule-2.0.pc asks;
# position-independent, as GLib is, it reaches its data through the GOT.
$(TESTOUT)/posix/t_dlself.elf: TEST_LDFLAGS := -fPIC -Wl,--export-dynamic

# The dynamic tests (DYN_TESTS, above).
$(DYNOUT)/lib%.so: test/dyn/%.c $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(DYNOUT)
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -fPIC -shared -o $@ $<

$(DYNOUT)/t_dynlib.elf: test/dyn/t_dynlib.c $(DYNOUT)/libt_mylib.so $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -o $@ $< -L$(DYNOUT) -lt_mylib

# t_dltls's plug-in reaches its dependency's TLS by initial-exec code, as
# VLC's plug-ins reach libgomp's, and finds it beside itself ($ORIGIN).
$(DYNOUT)/libt_tlsplug.so: test/dyn/t_tlsplug.c $(DYNOUT)/libt_tlsdep.so $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -fPIC -shared -o $@ $< -L$(DYNOUT) -lt_tlsdep -Wl,-rpath,'$$ORIGIN'

$(DYNOUT)/t_dltls.elf: test/dyn/t_dltls.c $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(DYNOUT)
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -o $@ $< -lpthread

# t_linuxsvc and its library are Linux-built as far as the loader can tell:
# a GNU build-id (Linux code inside a native task, Doc.Plans.LinuxBinaries
# 7.3; it needs LinuxSubsystem).
$(DYNOUT)/libt_linuxlib.so: test/dyn/t_linuxlib.c $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(DYNOUT)
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -fPIC -shared -Wl,--build-id -o $@ $<

$(DYNOUT)/t_linuxsvc.elf: test/dyn/t_linuxsvc.c $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(DYNOUT)
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -Wl,--build-id -o $@ $< -lpthread

$(DYNOUT)/%.elf: test/dyn/%.c $(SDK)/riscos64-dynamic.specs $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(DYNOUT)
	$(CC) $(DYN_SDK) -O2 -Wall -Wextra -Werror -o $@ $<

$(TESTOUT)/%$(comma)e1f: $(TESTOUT)/%.elf
	$(STRIP) -o $@ $<

-include $(wildcard $(OBJ)/*.d) $(wildcard $(TESTOUT)/*.d)

# --- the ports -----------------------------------------------------------
#
# The ported libraries (Doc.Plans.SDK, "Porting libraries"), each built on
# the SDK with its own tests and installed into it, in the order they need
# each other.  Making the SDK again starts it afresh, so they go in again.
# C++ (gmake cxx) comes first, for HarfBuzz.
PORTS := zlib bzip2 libpng libjpeg freetype libxml2 openssl curl harfbuzz libffi wayland

ports: sdk cxx
	@for p in $(PORTS); do $(MAKE) -C ../$$p install || exit 1; done

# Into the toolchain's own lib directory (or DESTDIR), where the compiler
# looks for startfiles, so that -specs=riscos64.specs needs no -B.
DESTDIR  ?= $(abspath $(dir $(shell $(CC) -print-libgcc-file-name))../../../../$(patsubst %-,%,$(CROSS))/lib)

# What has been made, as it is: making the SDK again would start it afresh
# and lose the ports and C++ installed into it.
install:
	@test -e $(SDKDIR)/lib/libc.a || { echo "CLib: gmake sdk (and ports) first"; exit 1; }
	mkdir -p $(DESTDIR)
	rm -rf $(DESTDIR)/riscos64
	cp -a $(SDKDIR) $(SPECS) $(DESTDIR)/

# --- C++ and GCC's run-time files -------------------------------------------
#
# C++ (Doc.Plans.SDK, "C++"): from stages made by cxx/mkgcc, the runtime
# built on this SDK (libgcc with its unwinder, crtbegin and crtend,
# libsupc++, libstdc++ and its headers) into the SDK, and the C++ driver and
# compiler beside the C ones in the toolchain (TOOLCHAIN).  The specs file
# links libgcc and the crt files from riscos64/lib, so C programs share them.
# The runtime (CXX_STAGE) is libstdc++ configured as glibc's: the gnu-linux
# ctype masks and the gnu locale model on CLib's glibc-compatible locale
# layer, so that one libstdc++.so.6 serves Debian's C++ programs and ours
# (Doc.Plans.LinuxBinaries 2.6), and libgcc's unwinder finds unwind tables
# through dl_iterate_phdr as well as registered ones.  The compiler
# (GCC_STAGE) is unchanged by that.  libstdc++-symbols.ver is its version
# script, which the clib recipe gives libstdc++.so.6.
#
# The run-time files are part of "sdk" itself, not only of "cxx" (its stamp
# is outside work/sdk, which the ports' clib recipe hashes): every program
# the specs file links takes crtbegin.o, crtend.o and libgcc.a from
# riscos64/lib, so an SDK without them made programs that
# either failed to link ("cannot find riscos64/lib/crtbegin.o", on a machine
# with a stock aarch64-elf toolchain) or picked up whatever copy an older
# "gmake install" had left in the toolchain, which made a program differ
# with the order things were built in (BUILDING.md, 18/12/2026).
#
# Where they come from, the first that is there:
#   SDK_RUNTIME   a directory laid out as lib/ (the files) and include/c++/;
#                 by default <toolchain>/riscos64-runtime, which the
#                 toolchain archive ("./build toolchain";
#                 Tools/build/packtoolchain) carries
#   CXX_STAGE     mkgcc's stage, configured for STAGE_PREFIX (default
#                 $(RISCOS64_HOME)/gccbuild/stage-cxxrt, Tools/mk/home.mk)
# SDK_BOOTSTRAP=1 takes the compiler's own crtbegin, crtend and libgcc
# instead, only to build the runtime itself from source (Tools/build/
# mktoolchain, before mkgcc).
include $(TOOLS)/mk/home.mk
GCC_VER   := 16.2.0
CXX_HOST  := aarch64-unknown-linux-gnu
# The toolchain's prefix, wherever it is installed: the directory above the
# bin that the PATH's $(CC) is in (through any link to it).
GCC_PREFIX := $(abspath $(dir $(realpath $(shell command -v $(CC) 2>/dev/null)))..)
TOOLCHAIN ?= $(GCC_PREFIX)
GCCBUILD  ?= $(RISCOS64_HOME)/gccbuild
GCC_STAGE ?= $(GCCBUILD)/stage
CXX_STAGE ?= $(GCCBUILD)/stage-cxxrt
# The --prefix mkgcc configured, which is part of every path in its stages.
STAGE_PREFIX ?= /opt/aarch64-elf
SDK_RUNTIME ?= $(firstword $(wildcard $(TOOLCHAIN)/riscos64-runtime))
ifneq ($(SDK_RUNTIME),)
RT_GCC := $(SDK_RUNTIME)/lib
RT_CXX := $(SDK_RUNTIME)/lib
RT_INC := $(SDK_RUNTIME)/include/c++/$(GCC_VER)
else
RT_GCC := $(CXX_STAGE)$(STAGE_PREFIX)/lib/gcc/aarch64-elf/$(GCC_VER)
RT_CXX := $(CXX_STAGE)$(STAGE_PREFIX)/$(CXX_HOST)/lib
RT_INC := $(CXX_STAGE)$(STAGE_PREFIX)/$(CXX_HOST)/include/c++/$(GCC_VER)
endif
RT_FILES  := libgcc.a crtbegin.o crtend.o
CXX_LIBS  := libstdc++.a libsupc++.a libstdc++exp.a libstdc++fs.a libstdc++-symbols.ver
# The C++ driver: on the PATH if it has been linked there, else the
# toolchain's own.
CXX       := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(TOOLCHAIN)/bin/$(CROSS)g++)

$(WORK)/sdk-runtime.stamp: $(SDKDIR)/lib/libc.a $(wildcard $(addprefix $(RT_GCC)/,$(RT_FILES)) $(addprefix $(RT_CXX)/,$(CXX_LIBS)))
ifeq ($(SDK_BOOTSTRAP),1)
	@echo "CLib: SDK_BOOTSTRAP: the compiler's own crtbegin, crtend and libgcc (no C++ runtime yet)"
	cp -p $(shell $(CC) -print-file-name=crtbegin.o) $(shell $(CC) -print-file-name=crtend.o) \
	   $(shell $(CC) -print-libgcc-file-name) $(SDKDIR)/lib/
else
	@for f in $(addprefix $(RT_GCC)/,$(RT_FILES)) $(addprefix $(RT_CXX)/,$(CXX_LIBS)) $(RT_INC)/cstdlib; do \
	  [ -e "$$f" ] && continue; \
	  echo "CLib: ERROR: the SDK runtime is missing: no $$f" >&2; \
	  echo "CLib: every program links crtbegin.o, crtend.o and libgcc.a built for RiscOS-64 (GCC 16.2" >&2; \
	  echo "CLib: built on this C library), which a stock aarch64-elf toolchain does not have." >&2; \
	  echo "CLib: Get them with \"./build toolchain\" at the top of the tree (BUILDING.md), or name" >&2; \
	  echo "CLib: a directory holding them: SDK_RUNTIME=<dir> (lib/, include/c++/)." >&2; \
	  exit 1; done
	cp -p $(addprefix $(RT_GCC)/,$(RT_FILES)) $(SDKDIR)/lib/
	cp -p $(addprefix $(RT_CXX)/,$(CXX_LIBS)) $(SDKDIR)/lib/
	rm -rf $(SDKDIR)/include/c++
	mkdir -p $(SDKDIR)/include/c++
	cp -a $(RT_INC) $(SDKDIR)/include/c++/
endif
	touch $@

# The C++ driver and compiler into the toolchain, from mkgcc's stage, where
# there is one (a toolchain from "./build toolchain" has them already).
cxx: sdk
	@if [ -d $(GCC_STAGE)$(STAGE_PREFIX)/bin ]; then \
	  cmp -s $(GCC_STAGE)$(STAGE_PREFIX)/bin/aarch64-elf-g++ $(TOOLCHAIN)/bin/aarch64-elf-g++ || \
	    cp $(GCC_STAGE)$(STAGE_PREFIX)/bin/aarch64-elf-g++ $(GCC_STAGE)$(STAGE_PREFIX)/bin/aarch64-elf-c++ \
	       $(TOOLCHAIN)/bin/; \
	  cmp -s $(GCC_STAGE)$(STAGE_PREFIX)/libexec/gcc/aarch64-elf/$(GCC_VER)/cc1plus \
	         $(TOOLCHAIN)/libexec/gcc/aarch64-elf/$(GCC_VER)/cc1plus || \
	    cp $(GCC_STAGE)$(STAGE_PREFIX)/libexec/gcc/aarch64-elf/$(GCC_VER)/cc1plus \
	       $(TOOLCHAIN)/libexec/gcc/aarch64-elf/$(GCC_VER)/; \
	elif ! [ -x $(TOOLCHAIN)/libexec/gcc/aarch64-elf/$(GCC_VER)/cc1plus ]; then \
	  echo "CLib: ERROR: no C++ compiler in $(TOOLCHAIN) and no mkgcc stage in $(GCC_STAGE)" >&2; \
	  echo "CLib: (\"./build toolchain\" at the top of the tree installs one: BUILDING.md)" >&2; \
	  exit 1; \
	fi

$(TESTOUT)/t_cxx.elf: test/cxx/t_cxx $(SPECS) $(SDKDIR)/lib/libstdc++.a $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a
	@mkdir -p $(TESTOUT)
	$(CXX) $(USE_SDK) -std=c++17 -O2 -g -Wall -Wextra -Werror -x c++ -o $@ $<

# t_cxxrt (test/cxxrt): the shared C++ runtime, linked dynamically as a port
# with link=shared is, against the clib recipe's libstdc++.so.6 and
# libgcc_s.so.1 (CXXRT=<their directory>, e.g. Ports'
# work/p/clib/root/usr/lib), with a shared object of its own that throws.
# Run on the board with the runtime beside it (LD_LIBRARY_PATH).
CXXRTOUT := $(TESTOUT)/cxxrt
cxxrttest: cxx
	@test -n "$(CXXRT)" || { echo "CLib: cxxrttest needs CXXRT=<directory of libstdc++.so.6>"; exit 1; }
	@mkdir -p $(CXXRTOUT)
	ln -sf $(abspath $(CXXRT))/libstdc++.so.6 $(CXXRTOUT)/libstdc++.so
	ln -sf $(abspath $(CXXRT))/libgcc_s.so.1 $(CXXRTOUT)/libgcc_s.so
	$(CXX) $(DYN_SDK) -std=c++17 -O2 -g -Wall -Wextra -Werror -fPIC -shared -o $(CXXRTOUT)/libt_cxxrt.so \
	  test/cxxrt/libt_cxxrt.cc -L$(CXXRTOUT) -lstdc++ -lgcc_s
	$(CXX) $(DYN_SDK) -std=c++17 -O2 -g -Wall -Wextra -Werror -o $(CXXRTOUT)/t_cxxrt \
	  test/cxxrt/t_cxxrt.cc -L$(CXXRTOUT) -lt_cxxrt -lstdc++ -lgcc_s
	rm -f $(CXXRTOUT)/libstdc++.so $(CXXRTOUT)/libgcc_s.so

clean:
	rm -rf $(WORK)
