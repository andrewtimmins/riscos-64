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
# ShareFS's host test: the module's engine (c.proto, c.server) as a server
# on this computer (c.hostmain, c.hostfs), and the client from Andrew
# Timmins's riscos-access-server (libsfs and its command line client,
# built here from his tree, which is not copied into ours) run against it
# by "run": list, read, write, filetypes, rename, delete, Freeway, Access+
# and the refusals.  SFS_CLIENT_TREE names his tree.

SFS_CLIENT_TREE ?= /projects/riscos-access-server
HOSTCC          ?= cc
WORK            := work
CFLAGS          := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror \
                   -I$(WORK)/inc

.PHONY: all test clean

all: test

$(WORK)/inc/sfs.h $(WORK)/inc/shares.h:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/sfs) $(WORK)/inc/sfs.h
	ln -sf $(abspath ../../../Lib/KernelLib/h/shares) $(WORK)/inc/shares.h

$(WORK)/sharefs-host: c/hostmain c/hostfs ../c/proto ../c/server ../h/sfs | $(WORK)/inc/sfs.h
	@mkdir -p $(WORK)
	for f in c/hostmain c/hostfs ../c/proto ../c/server; do \
	  $(HOSTCC) $(CFLAGS) -x c -c -o $(WORK)/$$(basename $$f).o $$f || exit 1; done
	$(HOSTCC) -o $@ $(WORK)/hostmain.o $(WORK)/hostfs.o $(WORK)/proto.o $(WORK)/server.o

# The client half's requests (c.sfsclient) as a command.
$(WORK)/sfs-client: c/hostclient ../c/sfsclient ../c/proto ../h/sfs ../h/sfsclient | $(WORK)/inc/sfs.h
	ln -sf $(abspath ../h/sfsclient) $(WORK)/inc/sfsclient.h
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/hostclient -x c ../c/sfsclient -x c ../c/proto

# The shares list's text, on this computer too.
$(WORK)/sharestest: c/sharestest ../../../Lib/KernelLib/c/shares ../../../Lib/KernelLib/h/shares | $(WORK)/inc/shares.h
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/sharestest -x c ../../../Lib/KernelLib/c/shares

$(WORK)/sharefs: $(wildcard $(SFS_CLIENT_TREE)/libsfs/src/*.c) $(SFS_CLIENT_TREE)/client/cli/main.c
	@mkdir -p $(WORK)
	$(HOSTCC) -std=gnu11 -O1 -g -w -I$(SFS_CLIENT_TREE)/libsfs/include -o $@ \
	  $(SFS_CLIENT_TREE)/libsfs/src/*.c $(SFS_CLIENT_TREE)/client/cli/main.c

# Freeway's REQUEST (c.proto).
$(WORK)/freewaytest: c/freewaytest ../c/proto ../h/sfs | $(WORK)/inc/sfs.h
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/freewaytest -x c ../c/proto

test: $(WORK)/sharefs-host $(WORK)/sharefs $(WORK)/sharestest $(WORK)/sfs-client $(WORK)/freewaytest
	$(WORK)/sharestest
	$(WORK)/freewaytest
	python3 -I run $(WORK)

clean:
	rm -rf work
