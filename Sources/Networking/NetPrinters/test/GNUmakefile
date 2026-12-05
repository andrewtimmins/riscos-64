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
CFLAGS  = -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -DNP_HOST_TEST -O1 -g -Wall -Wextra \
           -Wno-unused-parameter -I../h -I$(WORK)/inc -I$(ZLIB) -I$(FT)/include
PORTABLE := ipp http client mdns raster direct server selftest pdf render convert topdf
ZLIB    := ../../../Lib/zlib/upstream
ZSRC    := $(addprefix $(ZLIB)/,inflate.c inftrees.c inffast.c adler32.c crc32.c zutil.c deflate.c trees.c)
FT      := ../../../Lib/freetype/upstream
FTSRC   := $(addprefix $(FT)/src/,base/ftbase.c base/ftinit.c base/ftdebug.c base/ftsystem.c base/ftbitmap.c base/ftmm.c \
           truetype/truetype.c type1/type1.c cff/cff.c psaux/psaux.c psnames/psnames.c sfnt/sfnt.c)
FTFLAGS := -DFT2_BUILD_LIBRARY '-DFT_CONFIG_MODULES_H=<ftmodule.h>' '-DFT_CONFIG_OPTIONS_H=<ftoption.h>' -I$(abspath ../ft) -I$(abspath $(FT)/include)
SOURCES := $(addprefix ../c/,$(PORTABLE)) c/hostnet

.PHONY: all test fuzz clean prdefs

all: $(WORK)/np-host $(WORK)/prdefstest

# prdefstest: c.prdefs against every printer definition (&FC6) file in
# !Boot's !PrintDefs (RISC OS 5.30's), plus hand-worked values.
PRINTDEFS := ../../../SystemRes/DesktopBoot/HardDisc4/!Boot/Resources/!PrintDefs/Printers
$(WORK)/prdefstest: ../c/prdefs c/prdefstest ../h/netprint | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -fsanitize=address,undefined -o $@ -x c ../c/prdefs -x c c/prdefstest

prdefs: $(WORK)/prdefstest
	$(WORK)/prdefstest '$(PRINTDEFS)'

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/netprint) $(WORK)/inc/netprint.h
	ln -sf $(abspath ../h/pdfint) $(WORK)/inc/pdfint.h
	touch $@

$(WORK)/np-host: $(SOURCES) ../h/netprint ../h/pdfint $(WORK)/libft.a | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -DZ_SOLO -o $@ $(foreach s,$(SOURCES),-x c $(s)) -x c $(ZSRC) -x none $(WORK)/libft.a

$(WORK)/libft.a: | $(WORK)/inc/.made
	@mkdir -p $(WORK)/ft
	cd $(WORK)/ft && for f in $(abspath $(FTSRC)); do $(HOSTCC) -O1 -w $(FTFLAGS) -c $$f || exit 1; done
	ar rcs $@ $(WORK)/ft/*.o

# np-fuzz: the same files under AddressSanitizer and UBSan, fed what other
# machines send, mutated (c/fuzz; "gmake fuzz").
$(WORK)/np-fuzz: $(SOURCES) c/fuzz ../h/netprint ../h/pdfint $(WORK)/libft.a | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize=signed-integer-overflow -fno-sanitize-recover=undefined -DZ_SOLO -Dmain=hostnet_main \
	  -o $@ $(foreach s,$(SOURCES),-x c $(s)) -x c c/fuzz -x c $(ZSRC) -x none $(WORK)/libft.a

fuzz: $(WORK)/np-fuzz
	./fuzz

test: $(WORK)/np-host prdefs
	./run

clean:
	rm -rf $(WORK)
