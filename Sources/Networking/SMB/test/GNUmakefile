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
# SMB's host test: the server's protocol (c.server, c.files, c.auth,
# c.rpc, c.names, c.crypt) with KernelLib's c.ntlm and c.shares and
# mbedTLS built on this computer, its SWIs answered by c/hostshim over a
# directory here, serving TCP on 127.0.0.1:$(PORT); test/run drives
# smbclient against it.  The worker, discovery and the client half need
# RISC OS and are proved on the boards.

HOSTCC  ?= cc
WORK    := work
KL      := ../../../Lib/KernelLib
MBED    := ../../../Lib/mbedTLS/upstream
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -DSMB_HOST_TEST -DFSNAMES_HOST -DSMB_CLIENT_PORT=4450 -O1 -g -Wall -Wextra \
           -Wno-unused-parameter -I$(WORK)/inc -I../h -I$(MBED)/include
SOURCES := ../c/client ../c/server ../c/files ../c/auth ../c/rpc ../c/names ../c/crypt $(KL)/c/ntlm $(KL)/c/shares $(KL)/c/drives $(KL)/c/fsnames c/hostshim
MBED_SRC := $(wildcard $(MBED)/library/*.c)
MBED_OBJ := $(patsubst $(MBED)/library/%.c,$(WORK)/mbed/%.o,$(MBED_SRC))

.PHONY: all test clean

all: $(WORK)/smb-host

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath $(KL)/h/vfs) $(WORK)/inc/vfs.h
	ln -sf $(abspath $(KL)/h/shares) $(WORK)/inc/shares.h
	ln -sf $(abspath $(KL)/h/ntlm) $(WORK)/inc/ntlm.h
	ln -sf $(abspath $(KL)/h/fsnames) $(WORK)/inc/fsnames.h
	ln -sf $(abspath $(KL)/h/drives) $(WORK)/inc/drives.h
	ln -sf $(abspath ../h/smbmod) $(WORK)/inc/smbmod.h
	ln -sf $(abspath ../h/srv) $(WORK)/inc/srv.h
	ln -sf $(abspath ../h/client) $(WORK)/inc/client.h
	printf '#ifndef kernel_h\n#define kernel_h\n#include <stdint.h>\ntypedef struct { int errnum; char errmess[252]; } _kernel_oserror;\ntypedef struct { long r[10]; } _kernel_swi_regs;\n#endif\n' > $(WORK)/inc/kernel.h
	printf '#include "kernel.h"\nextern _kernel_oserror *_swix(int, unsigned int, ...);\n#define _IN(i) (1U << (i))\n#define _INR(i,j) (~0U << (i) ^ ~0U << ((j) + 1))\n#define _OUT(i) (1U << (31 - (i)))\n#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))\n#define OS_File 0x08\n#define OS_VFS 0x80\n' > $(WORK)/inc/swis.h
	printf 'int _kernel_simd_begin(void);\nvoid _kernel_simd_end(void);\n' > $(WORK)/inc/simd.h
	touch $@

$(WORK)/mbed/%.o: $(MBED)/library/%.c
	@mkdir -p $(WORK)/mbed
	@$(HOSTCC) -O1 -I$(MBED)/include -I$(MBED)/library -c -o $@ $<

$(WORK)/libmbed.a: $(MBED_OBJ)
	rm -f $@
	ar rcs $@ $^

$(WORK)/smb-host: $(SOURCES) ../h/smbmod ../h/srv ../h/client $(WORK)/libmbed.a | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -o $@ $(foreach s,$(SOURCES),-x c $(s)) -x none $(WORK)/libmbed.a

test: $(WORK)/smb-host
	./run

clean:
	rm -rf $(WORK)
