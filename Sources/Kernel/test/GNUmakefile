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
# The kernel's test modules, TestLegacy, TestSMP and TestApp, which the
# kernel's self-test calls (c.testmodules), built as any module is: cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink; and
# TestProg, a program, built as any program is (Tools.mk.program/ld).
# Images.BCM2837 puts the modules in the image as ROM modules, and
# TestLegacy carries TestProg, TestSMP and TestApp as files.
#
#   gmake          build them all, in work
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
CLIB     := ../../Lib/CLib
WORK     := work
OBJ      := $(WORK)/o
MODULES  := TestLegacy TestSMP TestApp
PROGRAMS := TestProg TestDyn TestInterp

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(CLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the modules are
# relinked when one of them has changed.
LIBRARIES := $(CLIB)/$(WORK)/libclib.a

.PHONY: all libraries tools clean FORCE
.SECONDARY:

all: $(addprefix $(WORK)/,$(MODULES) $(PROGRAMS))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# cmhg reads its description with the C library's headers
# (services.h) and this directory's VersionNum.
$(OBJ)/%Hdr.s $(OBJ)/%Hdr.h &: cmhg/%Hdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(CLIB)/$(WORK)/inc -o $(OBJ)/$*Hdr.s -d $(OBJ)/$*Hdr.h cmhg/$*Hdr

$(OBJ)/%Hdr.o: $(OBJ)/%Hdr.s
	$(AS) -o $@ $<

$(OBJ)/testlegacy.o: c/testlegacy $(OBJ)/TestLegacyHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/testsmp.o: c/testsmp $(OBJ)/TestSMPHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/testapp.o: c/testapp $(OBJ)/TestAppHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/testprog.o: c/testprog | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# TestProg, a program: an ELF executable at &8000 (Tools.mk.program/ld),
# entered at the C library's _start.
$(WORK)/TestProg: $(OBJ)/testprog.o $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(OBJ)/testprog.o \
	      $(LIBRARIES) $(LIBGCC)

# TestLegacy carries TestProg and copies of TestSMP and TestApp as files,
# typed by their names' suffixes (Tools.resgen), for the self-tests to run
# and load (TestProg without its debugging information):
# Resources:$.Resources.Test.TestProg (&E1F), .TestSMP and .TestApp (&FFA).
$(WORK)/TestProg,e1f: $(WORK)/TestProg
	$(CROSS)strip -o $@ $<

# TestInterp, a program's interpreter: a position-independent object the
# kernel loads into a task's private range and begins in (c.elf,
# load_interpreter).  It is entered before anything has relocated it, so
# it is assembly that forms every address from the program counter and
# needs no relocation of its own.
$(OBJ)/testinterp.o: s/testinterp
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(WORK)/TestInterp: $(OBJ)/testinterp.o
	$(LD) -shared -e _start -o $@ $<

# TestDyn, a program that names TestInterp as its interpreter, so that
# the kernel has one to load.  Its own code is never reached.
$(OBJ)/testdyn.o: s/testdyn
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

INTERP_LD := $(TOOLS)/mk/interp.ld

$(WORK)/TestDyn: $(OBJ)/testdyn.o $(INTERP_LD)
	$(LD) $(PROGRAM_LDFLAGS) -T $(INTERP_LD) -e _start -o $@ $(OBJ)/testdyn.o

$(WORK)/%,ffa: $(WORK)/%
	cp $< $@

$(WORK)/TestDyn,e1f: $(WORK)/TestDyn
	$(CROSS)strip -o $@ $<

RES_NAME  := TestLegacy
RES_FILES :=
RES_EXTRA := $(WORK)/TestProg,e1f Resources.Test.TestProg \
             $(WORK)/TestSMP,ffa Resources.Test.TestSMP \
             $(WORK)/TestApp,ffa Resources.Test.TestApp \
             $(WORK)/TestInterp Resources.Test.TestInterp \
             $(WORK)/TestDyn,e1f Resources.Test.TestDyn
include $(TOOLS)/mk/resources.mk

# Named, so they are never taken as intermediate files (.SECONDARY above),
# which make would not remake once gone.
all: $(RES_SOURCES)

# Floating point, which TestApp checks: assembled apart from the C, which
# is -mgeneral-regs-only as all the tree's is.
$(OBJ)/testappfp.o: s/testappfp
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(WORK)/TestLegacy.elf: $(OBJ)/TestLegacyHdr.o $(OBJ)/testlegacy.o $(OBJ)/resources.s.o \
                        $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestLegacyHdr.o \
	      $(OBJ)/testlegacy.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/TestApp.elf: $(OBJ)/TestAppHdr.o $(OBJ)/testapp.o $(OBJ)/testappfp.o \
                     $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestAppHdr.o \
	      $(OBJ)/testapp.o $(OBJ)/testappfp.o $(LIBRARIES) $(LIBGCC)

$(WORK)/TestSMP.elf: $(OBJ)/TestSMPHdr.o $(OBJ)/testsmp.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestSMPHdr.o \
	      $(OBJ)/testsmp.o $(LIBRARIES) $(LIBGCC)

$(WORK)/%: $(WORK)/%.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
