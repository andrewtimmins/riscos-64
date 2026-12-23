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
# The RiscOS-64 kernel (AArch64).  See ReadMe.
#
#   gmake          build work/kernel.elf, and export the HAL interface
#                  (h.halapi) to work/export for HALs to include
#   gmake TEST_FAULT=brk|undefined|alignment|null|readonly|noexec|nonx|
#                    baderror|svcimm|overflow|modwrite|rmaexec
#                  a test build, in work/test-<fault>, that provokes that
#                  fault after booting, so the exception report can be
#                  checked (Images.BCM2837, gmake test)
#   gmake BOOT_SELFTESTS=1
#                  the kernel that runs every boot self-test, in work/full
#                  (the QEMU test image, Images.BCM2837 gmake test); the
#                  normal build (BOOT_SELFTESTS=0) makes only the five boot
#                  checks (Backups/diagnostics/Diagnostics.md, phase 1)
#   gmake hosttest the host tests of the kernel's logic alone (hosttest)
#   gmake clean

include ../../Tools/mk/aarch64.mk

AARCH64  := ../Arch/AArch64
KERNELLIB     := ../Lib/KernelLib
WORK     := work
INC      := $(WORK)/inc
EXPORT   := $(WORK)/export

C_SOURCES := start hal cpu ram pages mmu exception spinlock console log riscoslock \
             swi oserror output clock stacks thread sched irq tick smp hotplug ipi profile heap slab area area32 vspace module devices \
             input keyboard inkeytran osbyte cmos configure international cli commands execspool supervisor process environment \
             memcheck mutex lockorder waitq modguard safemode security vectors aborttrap filing vfscore vfskeep fsfeed fschange namecache vfserror vfsfile pagekeep inotify loaderdisc bootpart block blockcache blockbench schedbench drivecmds parttable partsub growdisc formatdone osvfs keystore testkeystore quota testquota elf osprocess prctl describe osthread lz4 swap futex osclock deadline timers ticker worker tasktimers osdebug debugpoints watch terminal osdescriptor ioring ospath pipe fifo mqueue pty epoll filelocks random vm osvm vmshared pagecache progimage reclaim modulelog prefetch fork convert swiname events upcall sysinfo confirm printer prettyprint readargs datetime rtcword intervaltimer heapsort callback daspace dynamicarea memory screen mouse mousebuf inputword vdu sigqueue signal sigframe ossignal crashwalk crashreport crashlog taskgroups kmessages \
             bootscreen sysvars sysvarboot gstrans substargs evaluate varcommands reboot clockkeep watchdog lastwords bootlog hiblz hibernate taskcommands \
             cred loginsession seat bootorder testseat testrdp subsystem simd testsubsystem testcreds testlsess testusers testsharefs testnfs testdnssd testsmb testlocks testramfs testswis testthreads testmodules testprocesses testfiles testspecial testmountpoint testorphans testkeep testimages testinotify testmessages testvars testrun testprogpages testtasks testprogthreads testsignals testtimers testdebug testconvert testplatform testpretty testreadargs testdatetime testheapsort testblockcache testgdate testposixg testfscrypt testpipefs testcallback testaborttrap testpicture testcolour testhourglass testdragasprite testdragan testtaskwindow testfilerswis testshellcli testexec testdynamicarea testmemory teststring testscreen testplot testpinboard testwimpconfig testwimpsurface testmouse testpointer testsprite testspritedata testvdu5 testblock testfont testdraw testfiler testsplash testvideo testdisplays testconsole testkeys testsquash testsquashdata testusage testfree testmimemap testmimemapdata testinet testfontpath testdrawfile testdrawfiledata teststack testv3d testbluetooth testbootlog testsimd stage2 hypdecode hypervisor oshypervisor testhypervisor vmboot
S_SOURCES := header mmu screencopy switch secondary hibernate modcall user testsort testhandler testsimd testhypguest vdsoimage

# The boot self-tests: 0, the normal boot, runs only the kernel's minimum
# checks (c.start: SWIs, threads, files, string, memory, the first three
# trimmed), which is what every board ships; 1 runs every suite as before,
# in a build of its own (work/full), for the QEMU test image.  A fault
# test build runs every suite, as its patterns expect.  The switch back is
# BOOT_SELFTESTS=1 on the board's build too.
BOOT_SELFTESTS ?= 0

# A test build: its own objects and ELF, and c.testfault.
ifneq ($(TEST_FAULT),)
  BUILD    := $(WORK)/test-$(TEST_FAULT)
  C_SOURCES += testfault
  TESTFLAGS := -DKERNEL_TEST_FAULT -DKERNEL_TEST_FAULT_$(TEST_FAULT) -DKERNEL_BOOT_SELFTESTS
else ifeq ($(BOOT_SELFTESTS),1)
  BUILD    := $(WORK)/full
  TESTFLAGS := -DKERNEL_BOOT_SELFTESTS
else
  BUILD    := $(WORK)
endif
OBJ      := $(BUILD)/o
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .s.o,$(S_SOURCES)) $(addsuffix .o,$(C_SOURCES)))

# KERNEL_DEFINES: a test kernel's own -D options (c.screen, BACKSTORE_FORCE).
CFLAGS   := $(PRIVILEGED_CFLAGS) $(TESTFLAGS) $(KERNEL_DEFINES) -I$(INC) -I$(AARCH64)/$(INC) \
            -I$(KERNELLIB)/$(INC)

# The OS's SWIs are described once, in SWIs; Tools.swigen makes the SWI
# table (compiled as swis.gen.o), the handlers' declarations, the test
# modules' SWI numbers, and Doc.Reference.OS from them (Doc.Interface.ABI,
# "The SWI definitions").
TOOLS    := ../../Tools
SWIGEN   := $(TOOLS)/work/bin/swigen
GEN      := $(WORK)/gen
REFERENCE := ../../Doc/Reference/OS
OBJECTS  += $(OBJ)/swis.gen.o

# Its own files, for ResourceFS, as UtilityModule's (Tools.mk.resources/mk):
# Resources.Kernel.Messages, the 32-bit kernel's Messages and CmdHelp, as
# its build merges them; and Resources.Kernel.Dictionary, the first two of
# the dictionary the 32-bit build makes (Internat.Messages Makefile:166-
# 173), CR and "Syntax: *", which those files' ESC 1 and ESC 2 are.
BIN       := $(TOOLS)/work/bin
RES_NAME  := Kernel
RES_FILES := Messages Dictionary
OBJECTS   += $(OBJ)/resources.s.o
LDFLAGS  := -pie --no-dynamic-linker -T ../../Tools/mk/image.ld

.PHONY: all headers libraries generated reference reference-check hosttest clean FORCE
.SECONDARY:

all: $(BUILD)/kernel.elf

# The kernel's own headers, and the one it exports: the HAL interface.
headers:
	$(call link_headers,$(INC))
	@mkdir -p $(EXPORT)
	@ln -sf "$$(pwd)/h/halapi" "$(EXPORT)/halapi.h"
	@ln -sf "$$(pwd)/h/subsystem" "$(EXPORT)/subsystem.h"

# Each library is made by its own makefile, every time; the kernel is
# relinked when one of them has changed.
LIBRARIES := $(AARCH64)/$(WORK)/libaarch64.a $(KERNELLIB)/$(WORK)/libkernellib.a

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

FORCE:

# The vDSO Linux programs are given (vdso/vdso, h.clock): a shared object
# of its own, one segment laid out as its file (vdso/vdso.ld), copied into
# the image by s.vdsoimage.
$(WORK)/vdso.so: vdso/vdso vdso/vdso.lds vdso/vdso.ld
	@mkdir -p $(OBJ)
	$(CC) -x assembler-with-cpp -c -o $(OBJ)/vdso.o vdso/vdso
	$(LD) -shared -nostdlib -soname=linux-vdso.so.1 --hash-style=both \
	    --version-script=vdso/vdso.lds -T vdso/vdso.ld -z max-page-size=4096 --build-id=none \
	    -o $@ $(OBJ)/vdso.o

$(OBJ)/vdsoimage.s.o: $(WORK)/vdso.so

# c.mmu and s.mmu share a name, so assembler objects are .s.o.

$(SWIGEN): FORCE
	@$(MAKE) -s -C $(TOOLS)

generated: $(GEN)/swis.c $(INC)/swihandlers.h $(INC)/testswis.h

$(GEN)/swis.c $(INC)/swihandlers.h &: SWIs $(SWIGEN) | headers
	@mkdir -p $(GEN)
	$(SWIGEN) -t $(GEN)/swis.c -H $(INC)/swihandlers.h SWIs

$(INC)/testswis.h: test/SWIs $(SWIGEN) | headers
	$(SWIGEN) -n $@ test/SWIs

$(OBJ)/swis.gen.o: $(GEN)/swis.c | generated libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The reference is kept in Doc, where it is read; reference-check says if
# it is out of date.
# From the top of the tree, so the reference names its source in full.
reference: SWIs $(SWIGEN)
	@mkdir -p $(dir $(REFERENCE))
	cd ../.. && Tools/work/bin/swigen -r Doc/Reference/OS Sources/Kernel/SWIs

reference-check: SWIs $(SWIGEN)
	@mkdir -p $(GEN)
	@cd ../.. && Tools/work/bin/swigen -r Sources/Kernel/$(GEN)/reference Sources/Kernel/SWIs
	@if ! diff -q $(GEN)/reference $(REFERENCE) > /dev/null; then \
	  echo "Doc/Reference/OS is out of date: run gmake -C Sources/Kernel reference"; exit 1; fi
	@echo "Doc/Reference/OS: up to date with the SWI definitions"

# The splash's "Self-tests: n of m": m is the number of boot self-tests
# c.start reports (h.bootscreen), counted here so that it cannot fall
# behind a test added there.
# BOOT_CHECK is one of the minimum checks, run in every build; BOOT_TEST
# and BOOT_TEST_SCREEN only where every suite runs.
ifneq ($(filter -DKERNEL_BOOT_SELFTESTS,$(TESTFLAGS)),)
BOOT_TESTS := $(shell grep -o 'BOOT_\(CHECK\|TEST\|TEST_SCREEN\)([a-z_0-9]*)' c/start | wc -l)
else
BOOT_TESTS := $(shell grep -o 'BOOT_CHECK([a-z_0-9]*)' c/start | wc -l)
endif
$(OBJ)/bootscreen.o: CFLAGS += -DBOOTSCREEN_SELFTESTS=$(BOOT_TESTS)u
$(OBJ)/bootscreen.o: c/start

$(OBJ)/%.o: c/% | headers libraries generated
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.s.o: s/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

# AArch64 gives the kernel its exception vectors and reports; KernelLib its
# formatter and string functions, and the SWI calls the self-test makes,
# as a module would.
# The build's identity, Sys$Build (c.sysvarboot; Doc.Plans.SystemUpdate):
# the commit, "-dirty" if the tree had changes, and when this kernel was
# linked (UTC), made again whenever the kernel is relinked.  It is in the
# image as "SysBuild:<id>", which Tools.card.mkupdate reads, so that the
# System page can tell after a *TryBoot which kernel is running.
BUILDID_OBJ := $(OBJ)/buildid.o

$(BUILDID_OBJ): $(OBJECTS) ../../Tools/mk/image.ld $(LIBRARIES)
	@mkdir -p $(GEN)
	@id="$$(git rev-parse --short=12 HEAD 2>/dev/null || echo unknown)$$(git diff --quiet HEAD 2>/dev/null || echo -dirty)-$$(date -u +%Y%m%d%H%M%S)"; \
	  printf 'const char kernel_build_id[] = "SysBuild:%s";\n' "$$id" > $(GEN)/buildid.c; echo "kernel build $$id"
	$(CC) $(CFLAGS) -x c -c -o $@ $(GEN)/buildid.c

$(BUILD)/kernel.elf: $(OBJECTS) $(BUILDID_OBJ) ../../Tools/mk/image.ld $(LIBRARIES)
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS) $(BUILDID_OBJ) $(LIBRARIES) $(LIBGCC)

include $(TOOLS)/mk/resources.mk

-include $(DEPENDENCIES)

hosttest:
	@$(MAKE) -s -C hosttest

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C hosttest clean
