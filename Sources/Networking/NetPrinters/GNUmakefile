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
# NetPrinters (Doc.Plans.Printing P3, P4, P7): printers on the network,
# PrintSpool's IPP, Socket and LPR back ends, and printers shared over
# IPP.  "gmake test" runs the protocol files on this computer against
# ippeveprinter and the LAN's printers (test/GNUmakefile).

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module net jobs ipp http client mdns raster direct server selftest pdf render convert
ZLIB      := ../../Lib/zlib/upstream
ZSOURCES  := inflate inftrees inffast adler32 crc32 zutil
OBJECTS   := $(OBJ)/NetPrintersHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(addprefix $(OBJ)/z_,$(addsuffix .o,$(ZSOURCES)))

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
.SECONDARY:

all: $(WORK)/NetPrinters

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/NetPrintersHdr.s $(OBJ)/NetPrintersHdr.h &: cmhg/NetPrintersHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/NetPrintersHdr.s -d $(OBJ)/NetPrintersHdr.h cmhg/NetPrintersHdr

$(OBJ)/NetPrintersHdr.o: $(OBJ)/NetPrintersHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/NetPrintersHdr.h h/netprint h/npmod h/pdfint | libraries headers
	$(CC) $(CFLAGS) -I$(ZLIB) -x c -c -o $@ $<

# zlib's inflate (Sources.Lib.zlib, unchanged) for c.pdf, built as a
# module's code: Z_SOLO, with c.pdf's allocator.
$(OBJ)/z_%.o: $(ZLIB)/%.c | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -DZ_SOLO -Wno-error -w -c -o $@ $<

$(WORK)/NetPrinters.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/NetPrinters: $(WORK)/NetPrinters.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
