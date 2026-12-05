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
# PDriver: the printer driver SWIs and the PDF driver (Doc.Plans.Printing 4).
#
#   gmake          build work/PDriver (in both ROMs)
#   gmake test     the PDF writer and the VDU, Draw and sprite parts on this
#                  computer: test/pdftest makes work/host/test.pdf, which
#                  must be read by pdftoppm and look as test/pdftest says
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
ZLIB      := ../../Lib/zlib/upstream
WORK      := work
OBJ       := $(WORK)/o
SOURCES   := module pdf vdu draw sprite fontswi deflate
ZSOURCES  := adler32 crc32 deflate trees zutil
OBJECTS   := $(OBJ)/PDriverHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(addprefix $(OBJ)/z_,$(addsuffix .o,$(ZSOURCES)))
HEADERS   := $(OBJ)/PDriverHdr.h $(OBJ)/pdriver.h $(OBJ)/printspool.h

CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc -I$(ZLIB)

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/PDriver

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/PDriverHdr.s $(OBJ)/PDriverHdr.h &: cmhg/PDriverHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/PDriverHdr.s -d $(OBJ)/PDriverHdr.h cmhg/PDriverHdr

$(OBJ)/PDriverHdr.o: $(OBJ)/PDriverHdr.s
	$(AS) -o $@ $<

$(OBJ)/pdriver.h: h/pdriver
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/printspool.h: $(KERNELLIB)/h/printspool
	@mkdir -p $(OBJ)
	cp $< $@

$(OBJ)/%.o: c/% $(HEADERS) | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/z_%.o: $(ZLIB)/%.c | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -DHAVE_STDARG_H -Wno-error -w -c -o $@ $<

$(WORK)/PDriver.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/PDriver: $(WORK)/PDriver.elf | tools
	$(BIN)/modlink -o $@ $<

# The host test: c.pdf, c.vdu, c.draw and c.sprite built for this computer,
# driven by test/pdftest.c, which draws a page the way an application
# would and writes work/host/test.pdf; pdftoppm must read it.
HOSTCC   ?= cc
HOSTSRC  := pdf vdu draw sprite deflate

$(WORK)/host/pdftest: test/pdftest.c $(addprefix c/,$(HOSTSRC)) h/pdriver
	@mkdir -p $(WORK)/host
	cp h/pdriver $(WORK)/host/pdriver.h
	$(HOSTCC) -O1 -g -Wall -Wextra -Wno-unused-parameter -Itest -I$(WORK)/host -o $@ \
	    test/pdftest.c $(foreach s,$(HOSTSRC),-x c c/$(s)) -x none -lz

test: $(WORK)/host/pdftest
	cd $(WORK)/host && ./pdftest test.pdf
	pdftoppm -r 50 -png $(WORK)/host/test.pdf $(WORK)/host/page
	@ls -l $(WORK)/host/page*.png

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
