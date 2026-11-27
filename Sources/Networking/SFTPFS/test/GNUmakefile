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
# SFTPFS's host test: the module's SSH and SFTP client (c.wire, c.crypto,
# c.curve25519, c.transport, c.auth, c.channel, c.sftp, c.keys,
# c.knownhosts, c.names, c.url) built on this computer with mbedTLS, as
# the module has them.  "sftp-host unit" checks the encodings, the names,
# known_hosts and the crypto against published vectors; test/run starts a
# throwaway sshd on a high port and drives the client against it (every
# cipher and host key type, rekeying, trust on first use, a changed key,
# key and password log-in).  The VFS driver and the module need RISC OS
# and are proved on the boards.

HOSTCC  ?= cc
WORK    := work
KL      := ../../../Lib/KernelLib
MBED    := ../../../Lib/mbedTLS/upstream
DROPBEAR := $(abspath ../../SSHServer/upstream/dropbear/src/curve25519.c)
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -DSFTP_HOST_TEST -O1 -g -Wall -Wextra \
           -Wno-unused-parameter -I$(WORK)/inc -I../h -I$(MBED)/include $(EXTRA)
SOURCES := ../c/wire ../c/crypto ../c/transport ../c/auth ../c/channel ../c/sftp ../c/keys \
           ../c/knownhosts ../c/names ../c/url c/hosttest
MBED_SRC := $(wildcard $(MBED)/library/*.c)
MBED_OBJ := $(patsubst $(MBED)/library/%.c,$(WORK)/mbed/%.o,$(MBED_SRC))

.PHONY: all test clean

all: $(WORK)/sftp-host $(WORK)/sftp-driver

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/ssh) $(WORK)/inc/ssh.h
	ln -sf $(abspath ../h/sftp) $(WORK)/inc/sftp.h
	ln -sf $(abspath ../h/sftpfs) $(WORK)/inc/sftpfs.h
	printf 'int _kernel_simd_begin(void);\nvoid _kernel_simd_end(void);\n' > $(WORK)/inc/simd.h
	mkdir -p $(WORK)/drv
	ln -sf $(abspath $(KL)/h/vfs) $(WORK)/drv/vfs.h
	printf '#ifndef kernel_h\n#define kernel_h\n#include <stdint.h>\ntypedef struct { int errnum; char errmess[252]; } _kernel_oserror;\ntypedef struct { long r[10]; } _kernel_swi_regs;\n#endif\n' > $(WORK)/drv/kernel.h
	printf '#include "kernel.h"\nextern _kernel_oserror *_swix(int, unsigned int, ...);\n#define _IN(i) (1U << (i))\n#define _INR(i,j) (~0U << (i) ^ ~0U << ((j) + 1))\n#define _OUT(i) (1U << (31 - (i)))\n#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))\n#define OS_VFS 0x80\n#define OS_ServiceCall 0x30\n#define OS_CLI 0x05\n' > $(WORK)/drv/swis.h
	printf '#define Service_DiscDismounted 0x7D\n' > $(WORK)/drv/services.h
	touch $@

$(WORK)/mbed/%.o: $(MBED)/library/%.c
	@mkdir -p $(WORK)/mbed
	@$(HOSTCC) -O2 -I$(MBED)/include -I$(MBED)/library -c -o $@ $<

$(WORK)/libmbed.a: $(MBED_OBJ)
	rm -f $@
	ar rcs $@ $^

$(WORK)/curve25519.o: ../c/curve25519 $(DROPBEAR) | $(WORK)/inc/.made
	$(HOSTCC) -std=c11 -O2 -g -I$(MBED)/include -DDROPBEAR_CURVE25519_C='"$(DROPBEAR)"' -x c -c -o $@ $<

$(WORK)/sftp-host: $(SOURCES) ../h/ssh ../h/sftp ../h/sftpfs $(WORK)/curve25519.o $(WORK)/libmbed.a | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -o $@ $(foreach s,$(SOURCES),-x c $(s)) -x none $(WORK)/curve25519.o $(WORK)/libmbed.a

# The driver test: c.sftpfs as the module has it (no SFTP_HOST_TEST), its
# SWIs and sockets given by c/drivertest; the protocol files as above.
DRV_CORE := ../c/wire ../c/crypto ../c/transport ../c/auth ../c/channel ../c/sftp ../c/keys \
            ../c/knownhosts ../c/url
$(WORK)/names.o: ../c/names ../h/sftpfs | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -c -o $@ -x c $<

$(WORK)/sftp-driver: ../c/sftpfs c/drivertest $(DRV_CORE) ../h/ssh ../h/sftp ../h/sftpfs \
                     $(WORK)/names.o $(WORK)/curve25519.o $(WORK)/libmbed.a | $(WORK)/inc/.made
	$(HOSTCC) -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation \
	  -I$(WORK)/drv -I$(WORK)/inc -I../h -I$(MBED)/include -o $@ \
	  -x c ../c/sftpfs -x c c/drivertest $(foreach s,$(DRV_CORE),-x c $(s)) \
	  -x none $(WORK)/names.o $(WORK)/curve25519.o $(WORK)/libmbed.a

test: $(WORK)/sftp-host $(WORK)/sftp-driver
	./work/sftp-host unit
	./run

clean:
	rm -rf $(WORK)
