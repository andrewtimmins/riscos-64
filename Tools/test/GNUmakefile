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
# Tests for cmhg and modlink: build TestMod with the GNU toolchain, then
# check the module modlink makes against expected, a description
# checked by hand against Doc.Interface.ABI.  And for swigen: what it
# makes from swigen/Test, against swigen/expected, and that it refuses
# swigen/Duplicate and swigen/BadType.  Run from Tools with
# "gmake test".
#
#   gmake              build and check
#   gmake expected     rewrite expected (then check it by hand!)

include ../mk/aarch64.mk
include ../mk/sdk.mk

BIN      := ../work/bin
WORK     := ../work/test
INC      := $(WORK)/inc

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(INC) -I$(WORK)

.PHONY: all expected clean headers reject swigen resgen asmport portcheck dde
.SECONDARY:

all: $(WORK)/TestMod.dump reject swigen resgen asmport portcheck dde
	diff -u expected $<
	@echo "cmhg and modlink: TestMod as expected"

SWIGEN_OUT := numbers.h handlers.h table.c reference errnos.c veneers.h veneers2.h

$(WORK)/swigen/numbers.h: swigen/Test $(BIN)/swigen
	@mkdir -p $(WORK)/swigen
	$(BIN)/swigen -n $(WORK)/swigen/numbers.h -H $(WORK)/swigen/handlers.h \
	              -t $(WORK)/swigen/table.c -r $(WORK)/swigen/reference \
	              -e $(WORK)/swigen/errnos.c -o $(WORK)/swigen/veneers.h swigen/Test
	$(BIN)/swigen -o $(WORK)/swigen/veneers2.h swigen/Veneers

swigen: $(WORK)/swigen/numbers.h
	@for f in $(SWIGEN_OUT); do diff -u swigen/expected/$$f $(WORK)/swigen/$$f || exit 1; done
	@echo "swigen: what it makes from swigen/Test is as expected"
	@if $(BIN)/swigen swigen/Duplicate 2> $(WORK)/swigen/Duplicate.err; then \
	  echo "swigen accepted two SWIs with one number"; exit 1; fi
	@grep -q "is already OS_A's" $(WORK)/swigen/Duplicate.err
	@if $(BIN)/swigen swigen/BadType 2> $(WORK)/swigen/BadType.err; then \
	  echo "swigen accepted an unknown type"; exit 1; fi
	@grep -q "'float' is not a type" $(WORK)/swigen/BadType.err
	@echo "swigen: refuses two SWIs with one number, and an unknown type"

# resgen: two files, as pairs and as a -via list, against resgen/expected,
# which must assemble; and it refuses a name given with "$.".
resgen: $(BIN)/resgen
	@mkdir -p $(WORK)/resgen
	$(BIN)/resgen TestResources $(WORK)/resgen/Pairs.s resgen/files/Hello Test.Hello \
	              resgen/files/Three,ffd Test.Deeper.Three
	$(BIN)/resgen TestResources $(WORK)/resgen/Via.s -via resgen/List
	@diff -u resgen/expected/Test.s $(WORK)/resgen/Pairs.s
	@diff -u resgen/expected/Test.s $(WORK)/resgen/Via.s
	$(AS) -o $(WORK)/resgen/Test.o $(WORK)/resgen/Pairs.s
	@echo "resgen: what it makes from resgen/files is as expected, and assembles"
	@if $(BIN)/resgen Bad $(WORK)/resgen/Bad.s resgen/files/Hello '$$.Bad' \
	  2> $(WORK)/resgen/Bad.err; then echo "resgen accepted a name with \$$."; exit 1; fi
	@grep -q "is not a ResourceFS name" $(WORK)/resgen/Bad.err
	@echo "resgen: refuses a name given with \$$."

# asmport: assembler fragments converted, compiled for this machine and run
# (asmport/run), and the same C compiled for AArch64 with the SDK.
asmport: $(BIN)/asmport $(SDK_LIBS)
	@CC='$(CC)' SDK_CFLAGS='$(SDK_CFLAGS)' SDK_DIR='$(SDK_DIR)' sh asmport/run $(BIN)/asmport $(WORK)/asmport

# portcheck: each hazard in portcheck/old.c and old.s is found, on its line and
# of its kind, and nothing else (comments and strings are not code).
portcheck: $(BIN)/portcheck
	@mkdir -p $(WORK)/portcheck
	@cd portcheck && $(abspath $(BIN))/portcheck -swis swis.h -q old.c old.s | cut -c1-30 > $(abspath $(WORK))/portcheck/got; true
	@diff portcheck/expected $(WORK)/portcheck/got && echo "portcheck: every hazard found, no false alarm"

# dde: the DDE-style commands (ddecc, ddelink, amu, ddeproject) translate as
# expected (dde/run).
dde: $(BIN)/dde
	@mkdir -p $(WORK)/dde
	@sh dde/run $(BIN)/dde $(abspath $(WORK))/dde

# modlink must refuse a relocation in read-only data.
reject: $(WORK)/BadRO.elf $(BIN)/modlink
	@if $(BIN)/modlink -o $(WORK)/BadRO $< 2> $(WORK)/BadRO.err; then \
	  echo "modlink accepted a relocation in read-only data"; exit 1; fi
	@grep -q "outside the initialised writable data" $(WORK)/BadRO.err
	@echo "modlink: refuses a relocation in read-only data"

$(WORK)/badro.o: s/badro
	$(AS) -o $@ $<

$(WORK)/BadRO.elf: $(WORK)/TestModHdr.o $(WORK)/testmod.o $(WORK)/badro.o ../mk/module.ld
	$(LD) -pie --no-dynamic-linker -T ../mk/module.ld -o $@ \
	      $(WORK)/TestModHdr.o $(WORK)/testmod.o $(WORK)/badro.o

expected: $(WORK)/TestMod.dump $(WORK)/swigen/numbers.h
	cp $< expected
	@mkdir -p swigen/expected
	for f in $(SWIGEN_OUT); do cp $(WORK)/swigen/$$f swigen/expected/$$f; done
	@mkdir -p resgen/expected
	$(BIN)/resgen TestResources resgen/expected/Test.s resgen/files/Hello Test.Hello \
	              resgen/files/Three,ffd Test.Deeper.Three

headers:
	$(call link_headers,$(INC))

$(WORK)/TestModHdr.s $(WORK)/TestModHdr.h &: cmhg/TestModHdr VersionNum $(BIN)/cmhg | headers
	$(BIN)/cmhg -I $(INC) -o $(WORK)/TestModHdr.s -d $(WORK)/TestModHdr.h cmhg/TestModHdr

$(WORK)/TestModHdr.o: $(WORK)/TestModHdr.s
	$(AS) -o $@ $<

$(WORK)/testmod.o: c/testmod $(WORK)/TestModHdr.h | headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/TestMod.elf: $(WORK)/TestModHdr.o $(WORK)/testmod.o ../mk/module.ld
	$(LD) -pie --no-dynamic-linker -T ../mk/module.ld -o $@ \
	      $(WORK)/TestModHdr.o $(WORK)/testmod.o

$(WORK)/TestMod: $(WORK)/TestMod.elf $(BIN)/modlink
	$(BIN)/modlink -o $@ $<

$(WORK)/TestMod.dump: $(WORK)/TestMod
	$(BIN)/modlink --dump $< > $@

-include $(wildcard $(WORK)/*.d)

clean:
	rm -rf $(WORK)
