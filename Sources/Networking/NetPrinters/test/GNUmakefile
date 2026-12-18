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

.PHONY: all test fuzz clean prdefs pdumpers

all: $(WORK)/np-host $(WORK)/prdefstest

# prdefstest: c.prdefs against every printer definition (&FC6) file in
# !Boot's !PrintDefs (RISC OS 5.30's), plus hand-worked values.
PRINTDEFS := ../../../SystemRes/DesktopBoot/HardDisc4/!Boot/Resources/!PrintDefs/Printers
$(WORK)/prdefstest: ../c/prdefs c/prdefstest ../h/netprint | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -fsanitize=address,undefined -o $@ -x c ../c/prdefs -x c c/prdefstest

prdefs: $(WORK)/prdefstest
	$(WORK)/prdefstest '$(PRINTDEFS)'

# pdhost: c.pdumper (the older-printer back end) on this computer with RISC
# OS 5.30's own PDumper modules run by the translator's ARM interpreter
# (Programmer.Translator c.arm) and our PDumperSupport (Printing.PDumperSpt)
# built here; the SWIs are c/pdhost's.  "gmake pdumpers" prints
# files/oldprinter.pdf through an HP LaserJet 4 (PDumperLJ, PCL) and an
# Epson FX-80 (PDumperDM, ESC/P), an HP DeskJet 850C in colour (PCL
# planes) and an Epson Stylus Colour (PDumperE2, ESC/P2) to work/*.prn,
# and prncheck decodes each to work/*.png and checks its resolution.  The PDumpers are not in the tree: PDUMPERS is a 5.30
# !Printers.PDumpers (HardDisc4).
TRANSLATOR := ../../../Programmer/Translator
PDUMPSPT   := ../../../Printing/PDumperSpt
include ../../../../Tools/mk/home.mk
PDUMPERS   ?= $(REFERENCE_DIR)/HardDisc4-5.30/HardDisc4/Printing/!Printers/PDumpers
PDSOURCES  := c/pdhost ../c/pdumper ../c/prdefs ../c/pdf ../c/render $(TRANSLATOR)/c/arm $(PDUMPSPT)/c/pdspt \
              $(PDUMPSPT)/c/module
# 5.30's PDumpers are squeezed: the translator's unsqueeze (c.mod32,
# from SQ_NIBS_LONG to the end of unsqueeze), lifted out as it is.
$(WORK)/inc/unsqueeze.c: $(TRANSLATOR)/c/mod32 | $(WORK)/inc/.made
	sed -n '/^#define SQ_NIBS_LONG/,/^  return o == out;/p' $< > $@
	echo '}' >> $@
	grep -q 'static bool unsqueeze' $@

$(WORK)/pdhost: $(PDSOURCES) ../h/netprint ../h/npmod $(wildcard pdshim/*) $(WORK)/libft.a $(WORK)/inc/unsqueeze.c | $(WORK)/inc/.made
	ln -sf $(abspath $(TRANSLATOR)/h/arm) $(WORK)/inc/arm.h
	ln -sf $(abspath $(PDUMPSPT)/h/pdspt) $(WORK)/inc/pdspt.h
	ln -sf $(abspath ../h/npmod) $(WORK)/inc/npmod.h
	$(HOSTCC) $(CFLAGS) -no-pie -fno-pie -iquote pdshim -DZ_SOLO -o $@ $(foreach s,$(PDSOURCES),-x c $(s)) \
	  -x c $(ZSRC) -x none $(WORK)/libft.a

pdumpers: $(WORK)/pdhost
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/HP/LasJet-4,fc6' 2 files/oldprinter.pdf \
	  $(WORK)/lj4.prn iso_a4_210x297mm
	python3 -I prncheck $(WORK)/lj4.prn $(WORK)/lj4.png | tee $(WORK)/lj4.txt
	grep -q 'PCL: 300 dpi, raster width 2344 px' $(WORK)/lj4.txt
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/Epson/FX-80,fc6' 0 files/oldprinter.pdf \
	  $(WORK)/fx80.prn iso_a4_210x297mm
	python3 -I prncheck $(WORK)/fx80.prn $(WORK)/fx80.png | tee $(WORK)/fx80.txt
	grep -q 'ESC/P: 60 x 72 dpi' $(WORK)/fx80.txt
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/HP/DJ850C,fc6' 0 files/oldprinter.pdf \
	  $(WORK)/dj850c.prn iso_a4_210x297mm
	python3 -I prncheck $(WORK)/dj850c.prn $(WORK)/dj850c.png | tee $(WORK)/dj850c.txt
	grep -q 'PCL: 300 dpi, raster width 2344 px, .* 4 planes' $(WORK)/dj850c.txt
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/Epson/Stylus-Col,fc6' 2 files/oldprinter.pdf \
	  $(WORK)/stylus.prn iso_a4_210x297mm
	python3 -I prncheck $(WORK)/stylus.prn $(WORK)/stylus.png | tee $(WORK)/stylus.txt
	grep -q 'ESC/P2: 360 x 360 dpi' $(WORK)/stylus.txt
	@# the other four of 5.30's seven: each loads, registers and prints a page
	@# (Canon BJ and ImageWriter streams are not decoded here)
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/Canon/BJC-210,fc6' 0 files/shapes.pdf \
	  $(WORK)/cx.prn iso_a4_210x297mm
	test -s $(WORK)/cx.prn
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/Canon/BJC5500_A2,fc6' 0 files/shapes.pdf \
	  $(WORK)/cx2.prn iso_a4_210x297mm
	test -s $(WORK)/cx2.prn
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/Apple/ImgWriteII,fc6' 0 files/shapes.pdf \
	  $(WORK)/iw.prn iso_a4_210x297mm
	test -s $(WORK)/iw.prn
	$(WORK)/pdhost '$(PDUMPERS)' $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/Canon/MF4690PL,fc6' 0 files/shapes.pdf \
	  $(WORK)/pcl.prn iso_a4_210x297mm
	python3 -I prncheck $(WORK)/pcl.prn $(WORK)/pcl.png | tee $(WORK)/pcl.txt
	grep -q 'PCL: 150 dpi, raster width 1176 px' $(WORK)/pcl.txt
	@# a PDumper that is nowhere: the job fails with an error that says where it belongs
	@mkdir -p $(WORK)/nodumpers
	! $(WORK)/pdhost $(WORK)/nodumpers $(PDUMPSPT)/Resources/Palettes '$(PRINTDEFS)/HP/LasJet-4,fc6' 2 files/shapes.pdf \
	  $(WORK)/none.prn > $(WORK)/none.txt 2>&1
	grep -q 'needs the printer dumper PDumperLJ, which is not in !Boot.Resources.!PrintDefs.PDumpers' $(WORK)/none.txt

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/netprint) $(WORK)/inc/netprint.h
	ln -sf $(abspath ../h/pdfint) $(WORK)/inc/pdfint.h
	ln -sf $(abspath ../../../Lib/KernelLib/h/machname) $(WORK)/inc/machname.h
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
