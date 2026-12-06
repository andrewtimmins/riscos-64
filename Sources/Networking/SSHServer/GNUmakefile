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
# SSHServer (Doc.Plans.SSH, ReadMe): the module, and in its ResourceFS
# files the programs it runs.
#
#   upstream/dropbear   dropbear 2026.94 as released, untouched.
#   upstream/openssh    OpenSSH portable 10.6p2 as released, untouched.
#   riscos64/           dropbear.patch (the RISC OS calls in place of the
#                       Unix ones), config.h (what configure wrote, shadow
#                       taken out), localoptions.h, and session.c
#                       and glue.c (main, and what the patch calls).
#
# Each upstream is built by its own build system, in work/, on the SDK:
# dropbear (a copy with the patch applied, its configure run, then our
# config.h put in its place) for dropbear and dropbearkey; OpenSSH
# (configure --without-openssl) for sftp-server and scp.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
HERE      := $(abspath .)
SDKCC     := $(CC) $(SDK_FLAGS)

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

# The programs' directory in ResourceFS: Resources:$.Resources.$(RESDIR),
# with the module's Messages, as every module keeps its files.  Another
# name only for testing a rebuilt module without a reboot: ResourceFS keeps
# a file's VFS node, and so its cached pages, across *RMKill and *RMLoad,
# so a program of the same name would still be the old one.
RESDIR    ?= SSHServer
CFLAGS    += -DRESDIR='"$(RESDIR)"'

DB_SRC    := $(WORK)/dropbear
DB_BUILD  := $(WORK)/dropbear-build
OS_BUILD  := $(WORK)/openssh-build

# dropbear's configure, as riscos64/config.h says it was run.
DB_CONFIGURE := --host=aarch64-linux-musl --disable-pam --disable-lastlog --disable-utmp \
                --disable-utmpx --disable-wtmp --disable-wtmpx --disable-pututline \
                --disable-pututxline --disable-syslog --disable-harden --disable-zlib \
                --enable-bundled-libtom
# Upstream's warnings, without -Wsystem-headers and -Wundef, which only
# find the C library's headers (__cplusplus, __AARCH64EB__ tested by #if).
DB_CFLAGS := -O2 -fno-strict-overflow -Wno-pointer-sign -DRISCOS64

OS_CONFIGURE := --host=aarch64-linux-musl --without-openssl --without-zlib --without-pam \
                --without-selinux --without-kerberos5 --without-libedit \
                --without-security-key-builtin --disable-lastlog --disable-utmp \
                --disable-utmpx --disable-wtmp --disable-wtmpx --without-hardening \
                --without-sandbox --with-privsep-path=/tmp/empty ac_cv_func_prctl=no
# ac_cv_func_prctl=no: CLib's prctl gives EINVAL for PR_SET_DUMPABLE, which
# sftp-server takes as fatal (platform_disable_tracing); nothing here dumps
# core, and the kernel's OS_Debug attaches only by a debugger the user runs.

.PHONY: all libraries tools clean FORCE


all: $(WORK)/SSHServer $(WORK)/testuser,e1f

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# --- dropbear ---------------------------------------------------------------

$(DB_SRC)/.patched: riscos64/dropbear.patch | $(SDK_LIBS)
	rm -rf $(DB_SRC)
	@mkdir -p $(WORK)
	cp -a upstream/dropbear $(DB_SRC)
	cd $(DB_SRC)/src && patch -s -p1 < $(HERE)/riscos64/dropbear.patch
	sed -i 's/ -Wsystem-headers//' $(DB_SRC)/libtommath/makefile_include.mk
	touch $@

$(DB_BUILD)/Makefile: $(DB_SRC)/.patched
	rm -rf $(DB_BUILD)
	@mkdir -p $(DB_BUILD)
	cd $(DB_BUILD) && $(HERE)/$(DB_SRC)/configure $(DB_CONFIGURE) CC="$(SDKCC)" \
	    CFLAGS="$(DB_CFLAGS)" > configure.log 2>&1
	sed -i 's/-Wundef //' $(DB_BUILD)/Makefile

$(OBJ)/session.o: riscos64/session.c riscos64/riscos64.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I riscos64 -c -o $@ $<

$(OBJ)/glue.o: riscos64/glue.c riscos64/riscos64.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I riscos64 -c -o $@ $<

# main (session.o) is taken from the archive only by dropbear, whose
# svr-main.c is dropbear_main under RISCOS64; dropbearkey has its own.
$(OBJ)/libsession.a: $(OBJ)/session.o $(OBJ)/glue.o
	rm -f $@
	$(AR) rcs $@ $^

$(DB_BUILD)/dropbear $(DB_BUILD)/dropbearkey &: $(DB_BUILD)/Makefile riscos64/config.h \
        riscos64/localoptions.h riscos64/riscos64.h $(OBJ)/libsession.a $(WORK)/resdir.$(RESDIR)
	cp riscos64/config.h riscos64/riscos64.h $(DB_BUILD)/
	sed 's|/Resources/Resources/SSHServer|/Resources/Resources/$(RESDIR)|g' riscos64/localoptions.h > $(DB_BUILD)/localoptions.h
	rm -rf $(DB_BUILD)/obj           # upstream's objects do not depend on localoptions.h
	$(MAKE) -C $(DB_BUILD) PROGRAMS="dropbear dropbearkey" LIBS="$(HERE)/$(OBJ)/libsession.a" \
	    WARNFLAGS="-Wall -Wsign-compare -Wextra -Wshadow" dropbear dropbearkey > $(DB_BUILD)/make.log 2>&1 \
	    || (tail -40 $(DB_BUILD)/make.log; false)
	@! grep -n 'warning:' $(DB_BUILD)/make.log | grep -v '/libtom' || (echo "dropbear: warnings above"; false)

$(WORK)/dropbear,e1f: $(DB_BUILD)/dropbear
	$(CROSS)strip -o $@ $<

$(WORK)/dropbearkey,e1f: $(DB_BUILD)/dropbearkey
	$(CROSS)strip -o $@ $<

# --- OpenSSH's sftp-server and scp -------------------------------------------

$(OS_BUILD)/Makefile: | $(SDK_LIBS)
	rm -rf $(OS_BUILD)
	@mkdir -p $(OS_BUILD)
	@# A fresh checkout's times are the checkout's: configure refuses to run
	@# if m4/openssh.m4 looks newer than it ("run autoreconf"), 23/11/2026.
	touch $(HERE)/upstream/openssh/configure
	cd $(OS_BUILD) && $(HERE)/upstream/openssh/configure $(OS_CONFIGURE) CC="$(SDKCC)" \
	    CFLAGS="-O2" > configure.log 2>&1

# Upstream's makefile does not know the SDK's libraries: a changed one
# relinks by removing the programs first.
$(OS_BUILD)/sftp-server $(OS_BUILD)/scp &: $(OS_BUILD)/Makefile $(SDK_LIBS)
	rm -f $(OS_BUILD)/sftp-server $(OS_BUILD)/scp
	$(MAKE) -C $(OS_BUILD) sftp-server scp > $(OS_BUILD)/make.log 2>&1 \
	    || (tail -40 $(OS_BUILD)/make.log; false)

$(WORK)/sftp-server,e1f: $(OS_BUILD)/sftp-server
	$(CROSS)strip -o $@ $<

$(WORK)/scp,e1f: $(OS_BUILD)/scp
	$(CROSS)strip -o $@ $<

# The board test's account maker (test/testuser.c), not in the ROM.
$(OBJ)/testuser.o: test/testuser.c $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -c -o $@ $<

$(WORK)/testuser,e1f: $(OBJ)/testuser.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/testuser.elf $<
	$(CROSS)strip -o $@ $(WORK)/testuser.elf

# --- the module ---------------------------------------------------------------

$(OBJ)/SSHServerHdr.s $(OBJ)/SSHServerHdr.h &: cmhg/SSHServerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SSHServerHdr.s -d $(OBJ)/SSHServerHdr.h cmhg/SSHServerHdr

$(OBJ)/SSHServerHdr.o: $(OBJ)/SSHServerHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module $(OBJ)/SSHServerHdr.h $(WORK)/resdir.$(RESDIR) | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/resdir.$(RESDIR):
	@mkdir -p $(WORK)
	rm -f $(WORK)/resdir.*
	touch $@

$(WORK)/keygen: Resources/UK/keygen $(WORK)/resdir.$(RESDIR)
	sed 's|/Resources/Resources/SSHServer|/Resources/Resources/$(RESDIR)|g' $< > $@

RES_NAME  := SSHServer
RES_FILES := Messages
RES_EXTRA := $(WORK)/dropbear,e1f Resources.$(RESDIR).dropbear \
             $(WORK)/dropbearkey,e1f Resources.$(RESDIR).dropbearkey \
             $(WORK)/sftp-server,e1f Resources.$(RESDIR).sftp-server \
             $(WORK)/keygen Resources.$(RESDIR).keygen \
             $(WORK)/scp,e1f Resources.$(RESDIR).scp
include $(TOOLS)/mk/resources.mk

$(WORK)/SSHServer.elf: $(OBJ)/SSHServerHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                       $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/SSHServerHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/SSHServer: $(WORK)/SSHServer.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
