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
# NetPrinters' host test: c.ipp, c.http, c.client, c.mdns, c.raster,
# c.direct and c.server built on this computer over test/c/hostnet's
# POSIX sockets; test/run drives them against ippeveprinter (CUPS's IPP
# Everywhere test printer) on 127.0.0.1 and, when one answers, a real
# printer found on the LAN (Get-Printer-Attributes and Validate-Job only:
# no paper).

HOSTCC  ?= cc
WORK    := work
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -DNP_HOST_TEST -O1 -g -Wall -Wextra \
           -Wno-unused-parameter -I../h -I$(WORK)/inc -I$(ZLIB)
PORTABLE := ipp http client mdns raster direct server selftest pdf render convert
ZLIB    := ../../../Lib/zlib/upstream
ZSRC    := $(addprefix $(ZLIB)/,inflate.c inftrees.c inffast.c adler32.c crc32.c zutil.c)
SOURCES := $(addprefix ../c/,$(PORTABLE)) c/hostnet

.PHONY: all test clean

all: $(WORK)/np-host

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/netprint) $(WORK)/inc/netprint.h
	ln -sf $(abspath ../h/pdfint) $(WORK)/inc/pdfint.h
	touch $@

$(WORK)/np-host: $(SOURCES) ../h/netprint ../h/pdfint | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -DZ_SOLO -o $@ $(foreach s,$(SOURCES),-x c $(s)) -x c $(ZSRC)

test: $(WORK)/np-host
	./run

clean:
	rm -rf $(WORK)
