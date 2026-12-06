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
# The kernel's test modules, TestLegacy and TestSMP, which the
# kernel's self-test calls (c.testmodules), and TestPDriver, which the
# DrawFile self-test declares fonts to (c.testdrawfile), built as any
# module is: cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink; and
# TestProg, a program, built as any program was (Tools.mk.program/ld,
# on KernelLib: below); TestApp is built on CLib (Tools.mk.sdk/mk).
# Images.BCM2837 puts the modules in the image as ROM modules, and
# TestLegacy carries TestProg and TestSMP as files, and the !TestApp
# application.
#
#   gmake          build them all, in work
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
MODULES  := TestLegacy TestSMP TestPDriver TestFS
PROGRAMS := TestProg TestApp TestDyn TestInterp TestPIE TestBigPIE TestOverArea

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the modules are
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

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
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/$*Hdr.s -d $(OBJ)/$*Hdr.h cmhg/$*Hdr

$(OBJ)/%Hdr.o: $(OBJ)/%Hdr.s
	$(AS) -o $@ $<

$(OBJ)/testlegacy.o: c/testlegacy $(OBJ)/TestLegacyHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/testsmp.o: c/testsmp $(OBJ)/TestSMPHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/testpdriver.o: c/testpdriver $(OBJ)/TestPDriverHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The FP/SIMD claim test's register patterns, shared with the kernel's
# self-test (Kernel s.testsimd): in TestSMP and TestProg.
$(OBJ)/testsimd.o: ../s/testsimd
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

# *SIMDBench: the harness, and its vector half, which alone is built
# without -mgeneral-regs-only (Doc.Plans.KernelSIMD, 4).
# With Desktop.Wimp's compositor rows (c.surfacev), to time and check them.
$(OBJ)/surfacev.h: ../../Desktop/Wimp/h/surfacev
	@mkdir -p $(OBJ)
	ln -sf "$$(pwd)/$<" $@

$(OBJ)/bench.o: c/bench $(OBJ)/surfacev.h $(OBJ)/jpegv.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/surfacev.o: ../../Desktop/Wimp/c/surfacev $(OBJ)/surfacev.h | libraries
	$(CC) $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS)) -x c -c -o $@ $<

$(OBJ)/jpegv.h: ../../Video/Render/SprExtend/h/jpegv
	@mkdir -p $(OBJ)
	ln -sf "$$(pwd)/$<" $@

$(OBJ)/jpegv.o: ../../Video/Render/SprExtend/c/jpegv $(OBJ)/jpegv.h | libraries
	$(CC) $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS)) -x c -c -o $@ $<

# And the Internet module's checksum (c.cksum), as that module builds it.
$(OBJ)/cksum.o: ../../Networking/Internet/c/cksum | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# And ADFS's map bit search (c.mapbits), as that module builds it.
$(OBJ)/mapbits.o: ../../FileSys/ADFS/c/mapbits | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/benchv.o: c/benchv | libraries
	@mkdir -p $(OBJ)
	$(CC) $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS)) -x c -c -o $@ $<

$(OBJ)/testfs.o: c/testfs $(OBJ)/TestFSHdr.h | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/testapp.o: c/testapp $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ) -x c -c -o $@ $<

# TestProg calls TestSMP's SWIs by name, from SWIs as swigen makes them.
$(OBJ)/testswis.h: SWIs | tools
	@mkdir -p $(OBJ)
	$(BIN)/swigen -n $@ SWIs

$(OBJ)/testprog.o: c/testprog $(OBJ)/testswis.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# TestProg, a program: an ELF executable at &8000 (Tools.mk.program/ld),
# entered at the C library's _start.  It stays on KernelLib, alone of the
# tree's programs (16/11/2026): it is the kernel's self-test of its own
# interface through KernelLib's POSIX names, which carry the kernel's
# blocks untranslated (sigset_t as the kernel's mask, struct stat's
# st_load and st_access, TIME_ACTIVE, timerfd_settime_ns, thrd_os_id),
# and on musl those names mean Linux's blocks: 79 errors, and a port
# would be a rewrite that tested something else.
$(WORK)/TestProg: $(OBJ)/testprog.o $(OBJ)/testsimd.o $(PROGRAM_LD) $(LIBRARIES)
	$(LD) $(PROGRAM_LDFLAGS) -T $(PROGRAM_LD) -u _start -o $@ $(OBJ)/testprog.o $(OBJ)/testsimd.o \
	      $(LIBRARIES) $(LIBGCC)

# TestLegacy carries TestProg and a copy of TestSMP as files, typed by
# their names' suffixes (Tools.resgen), for the self-tests to run and
# load (TestProg without its debugging information):
# Resources:$.Resources.Test.TestProg (&E1F) and .TestSMP (&FFA).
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

# TestPIE: the same program as TestDyn, linked position-independent, as a
# dynamic program is: the linker gives it PT_PHDR, and TestInterp checks
# that AT_PHDR is its headers where it was loaded (Doc.Plans.UnixEnv 1.2 a).
$(WORK)/TestPIE: $(OBJ)/testdyn.o
	$(LD) -pie -e _start -z max-page-size=4096 -o $@ $(OBJ)/testdyn.o

$(WORK)/TestPIE,e1f: $(WORK)/TestPIE
	$(CROSS)strip -o $@ $<

# TestBigPIE: a position-independent program with a 40 MB .bss, too big
# for application space, which the kernel must load high, above 4 GB
# (c.elf, elf_load).  No interpreter: it is entered in itself.
$(OBJ)/testbigpie.o: s/testbigpie
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(WORK)/TestBigPIE: $(OBJ)/testbigpie.o
	$(LD) -pie --no-dynamic-linker -e _start -z max-page-size=4096 -o $@ $(OBJ)/testbigpie.o

$(WORK)/TestBigPIE,e1f: $(WORK)/TestBigPIE
	$(CROSS)strip -o $@ $<

# TestOverArea: a native program at &8000 whose 50 MB .bss runs over the
# shared 32-bit module area, which the kernel must take out of its space
# for it (c.elf, h.process no_area32).
$(OBJ)/testoverarea.o: s/testoverarea
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(WORK)/TestOverArea: $(OBJ)/testoverarea.o
	$(LD) -static -Ttext=0x8000 -e _start -z max-page-size=4096 -o $@ $(OBJ)/testoverarea.o

$(WORK)/TestOverArea,e1f: $(WORK)/TestOverArea
	$(CROSS)strip -o $@ $<

RES_NAME  := TestLegacy
RES_FILES :=
# TestLegacy carries the test files and the !TestApp application, which
# is what puts an application in Resources:$$.Apps for the Apps icon on
# the icon bar to show (FileSys.ResFiler).  An application directory is
# its files: ResourceFS has no directories of its own, and a directory
# there exists because something in it does.
RES_EXTRA := $(WORK)/TestProg,e1f Resources.Test.TestProg \
             $(WORK)/TestSMP,ffa Resources.Test.TestSMP \
             $(WORK)/TestPDriver,ffa Resources.Test.TestPDriver \
             $(WORK)/TestInterp Resources.Test.TestInterp \
             $(WORK)/TestDyn,e1f Resources.Test.TestDyn \
             $(WORK)/TestPIE,e1f Resources.Test.TestPIE \
             $(WORK)/TestBigPIE,e1f Resources.Test.TestBigPIE \
             $(WORK)/TestOverArea,e1f Resources.Test.TestOverArea \
             $(WORK)/TestApp,e1f Resources.Test.!TestApp.TestApp \
             Resources/Apps/!Run,feb Resources.Test.!TestApp.!Run \
             Resources/Apps/!Boot,feb Resources.Test.!TestApp.!Boot \
             $(WORK)/!Sprites,ff9 Resources.Test.!TestApp.!Sprites
# !TestApp is a test fixture (c.testprocesses, c.testfiler and the card
# boot tests run it), so it stays in the ROM, but under Resources.Test
# where the Apps window does not show it: Andy, 12/11/2026, "can we not
# have these in rom/firmware but on the sd card instead" was about the
# Apps window.  The card carries a user copy as $.Apps.!TestApp.
include $(TOOLS)/mk/resources.mk

# Named, so they are never taken as intermediate files (.SECONDARY above),
# which make would not remake once gone.
all: $(RES_SOURCES) $(WORK)/TestApp,e1f $(WORK)/!Sprites,ff9

# Floating point, which TestApp checks: assembled apart from the C, which
# is -mgeneral-regs-only as all the tree's is.
$(OBJ)/testappfp.o: s/testappfp
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(WORK)/TestLegacy.elf: $(OBJ)/TestLegacyHdr.o $(OBJ)/testlegacy.o $(OBJ)/resources.s.o \
                        $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestLegacyHdr.o \
	      $(OBJ)/testlegacy.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

# TestApp, a program: an application, not a module.  It is built like
# any other program and shipped as !TestApp, with the !Run and !Boot that
# make an application directory an application.
# TestApp strings (c.testappstr): CLib's string functions checked, and
# timed against musl's generic C and old AArch64 memcpy/memset, renamed in.
MUSL_STRING := strlen strnlen memchr memrchr memcmp strchr strchrnul strrchr strcmp strncmp \
               strcpy stpcpy memmove
MUSL_OBJS   := $(addprefix $(OBJ)/sdk/musl_,$(addsuffix .o,$(MUSL_STRING))) $(OBJ)/sdk/muslcopy.o

$(OBJ)/sdk/musl_%.o: ../../Lib/CLib/upstream/src/string/%.c c/musl_rename $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(filter-out -Wall -Wextra -Werror -Wshadow,$(SDK_CFLAGS)) -w -include c/musl_rename -c -o $@ $<

$(OBJ)/sdk/muslcopy.o: s/muslcopy $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -w -x assembler-with-cpp -c -o $@ $<

$(OBJ)/sdk/testappstr.o: c/testappstr $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -D_GNU_SOURCE -fno-builtin -x c -c -o $@ $<

$(WORK)/TestApp: $(OBJ)/sdk/testapp.o $(OBJ)/sdk/testappstr.o $(MUSL_OBJS) $(OBJ)/testappfp.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/testapp.o $(OBJ)/sdk/testappstr.o $(MUSL_OBJS) $(OBJ)/testappfp.o

$(WORK)/TestApp,e1f: $(WORK)/TestApp
	$(CROSS)strip -o $@ $<

# The application's icon, made here rather than kept as a binary in the
# tree, so that what is in it can be read (Resources.Apps.mksprites).
$(WORK)/!Sprites,ff9: Resources/Apps/mksprites
	@mkdir -p $(WORK)
	python3 $< $@

$(WORK)/TestSMP.elf: $(OBJ)/TestSMPHdr.o $(OBJ)/testsmp.o $(OBJ)/testsimd.o $(OBJ)/bench.o \
                     $(OBJ)/benchv.o $(OBJ)/surfacev.o $(OBJ)/cksum.o $(OBJ)/mapbits.o $(OBJ)/jpegv.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestSMPHdr.o \
	      $(OBJ)/testsmp.o $(OBJ)/testsimd.o $(OBJ)/bench.o $(OBJ)/benchv.o $(OBJ)/surfacev.o $(OBJ)/cksum.o $(OBJ)/mapbits.o $(OBJ)/jpegv.o $(LIBRARIES) $(LIBGCC)

# TestPDriver, only ever a file in TestLegacy (above), never a ROM module:
# a printer driver's chunk in the ROM would tell every program there is a
# printer.
$(WORK)/TestPDriver.elf: $(OBJ)/TestPDriverHdr.o $(OBJ)/testpdriver.o $(TOOLS)/mk/module.ld \
                         $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestPDriverHdr.o \
	      $(OBJ)/testpdriver.o $(LIBRARIES) $(LIBGCC)

# TestFS, a filing system module with entry points (OS_FSControl 12 and
# 35), only ever a file loaded by TestProg's addfs test: its filing system
# number and image file type are private to our test builds (c.testfs), so
# it is never in a release image nor carried by TestLegacy.
$(WORK)/TestFS.elf: $(OBJ)/TestFSHdr.o $(OBJ)/testfs.o $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJ)/TestFSHdr.o \
	      $(OBJ)/testfs.o $(LIBRARIES) $(LIBGCC)

$(WORK)/%: $(WORK)/%.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
