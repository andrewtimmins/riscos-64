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
# NFS's host test: c.xdr, c.names (with a few MimeMap lines of its own)
# and KernelLib's c.shares built on this computer and checked by
# c/hostmain.  The server and client need the VFS and the Internet module
# and are proved on the boards (*NFS SelfTest, *SelfTest).

HOSTCC ?= cc
WORK   := work
CFLAGS := -std=c11 -D_DEFAULT_SOURCE -DNFS_HOST_TEST -DFSNAMES_HOST -O1 -g -Wall -Wextra -Werror -I$(WORK)/inc

.PHONY: all test clean

all: test

$(WORK)/inc/.made: GNUmakefile
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/xdr) $(WORK)/inc/xdr.h
	ln -sf $(abspath ../h/nfsmod) $(WORK)/inc/nfsmod.h
	ln -sf $(abspath ../../../Lib/KernelLib/h/shares) $(WORK)/inc/shares.h
	ln -sf $(abspath ../../../Lib/KernelLib/h/vfs) $(WORK)/inc/vfs.h
	ln -sf $(abspath ../../../Lib/KernelLib/h/fsnames) $(WORK)/inc/fsnames.h
	printf 'typedef struct { int errnum; char errmess[252]; } _kernel_oserror;\n' > $(WORK)/inc/kernel.h
	touch $@

$(WORK)/nfs-host: c/hostmain ../c/xdr ../c/names ../../../Lib/KernelLib/c/shares ../../../Lib/KernelLib/c/fsnames ../h/xdr ../h/nfsmod $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -include strings.h -o $@ -x c c/hostmain -x c ../c/xdr -x c ../c/names \
	          -x c ../../../Lib/KernelLib/c/shares -x c ../../../Lib/KernelLib/c/fsnames

test: $(WORK)/nfs-host
	$(WORK)/nfs-host

clean:
	rm -rf $(WORK)
