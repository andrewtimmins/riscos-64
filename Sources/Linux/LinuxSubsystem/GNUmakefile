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
#
# LinuxSubsystem: static Linux AArch64 programs, as members of !Unix
# (Doc.Plans.LinuxBinaries 7.6; ReadMe).  Three things are built: the
# module; its helper (helper/), the ELF interpreter the kernel loads into
# each Linux task, linked with CLib's libc.a for its translation of
# Linux's calls; and LinuxTest (test/), a static Linux program with no C
# library, for the self-test.  The helper and LinuxTest are in the
# module's own ResourceFS files, beside its Messages.

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
KERNEL   := ../../Kernel
WORK     := work
OBJ      := $(WORK)/o
RES      := $(WORK)/res
SOURCES  := module
OBJECTS  := $(OBJ)/LinuxSubsystemHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc \
            -I$(KERNEL)/$(WORK)/export

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

# The helper: EL0 code, position-independent, relocating itself.  Not
# -mgeneral-regs-only: CLib's code may use the SIMD registers, which
# helper_dispatch saves and puts back around it.
HELPER_CFLAGS := -MMD -MP -std=c11 -O2 -g -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes \
                 -fPIE -fvisibility=hidden -ffreestanding -fno-builtin \
                 -fno-tree-loop-distribute-patterns -ffixed-x18 -fno-stack-protector \
                 -mno-outline-atomics
TEST_CFLAGS   := -MMD -MP -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin \
                 -fno-tree-loop-distribute-patterns -fno-stack-protector -mno-outline-atomics \
                 -fno-pie

.PHONY: all libraries tools kernel-headers clean FORCE
.SECONDARY:

all: $(WORK)/LinuxSubsystem

include $(TOOLS)/mk/sdk.mk

kernel-headers:
	@$(MAKE) -s -C $(KERNEL) headers

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/LinuxSubsystemHdr.s $(OBJ)/LinuxSubsystemHdr.h &: cmhg/LinuxSubsystemHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/LinuxSubsystemHdr.s -d $(OBJ)/LinuxSubsystemHdr.h cmhg/LinuxSubsystemHdr

$(OBJ)/LinuxSubsystemHdr.o: $(OBJ)/LinuxSubsystemHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/LinuxSubsystemHdr.h | libraries kernel-headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The helper.
$(OBJ)/helper.o: helper/helper.c
	@mkdir -p $(OBJ)
	$(CC) $(HELPER_CFLAGS) -c -o $@ $<

$(OBJ)/helperstart.o: helper/start.s
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(RES)/Helper,ffd: $(OBJ)/helperstart.o $(OBJ)/helper.o helper/helper.ld $(SDK_LIBC)
	@mkdir -p $(RES)
	$(LD) -pie --no-dynamic-linker -z max-page-size=4096 -T helper/helper.ld -o $@ \
	      $(OBJ)/helperstart.o $(OBJ)/helper.o $(SDK_LIBC) $(LIBGCC)
	@if $(CROSS)readelf -rW $@ | awk 'NR > 3 && $$3 != "" && $$3 != "R_AARCH64_RELATIVE" { bad = 1 } END { exit bad }'; \
	  then :; else echo "the helper has relocations other than RELATIVE"; rm -f $@; exit 1; fi
	@rw=$$($(CROSS)readelf -lW $@ | awk '$$1 == "LOAD" && $$7 == "RW" { sub(/^0x/, "", $$3); print $$3 }'); \
	  if $(CROSS)readelf -rW $@ | awk -v rw="$$rw" 'NR > 3 && $$3 == "R_AARCH64_RELATIVE" && \
	       $$1 < rw { bad = 1 } END { exit bad }'; \
	  then :; else echo "the helper relocates something in its code segment"; rm -f $@; exit 1; fi

# LinuxTest: EI_OSABI 3 (byte 7), as glibc's static programs have.
$(OBJ)/linuxtest.o: test/linuxtest.c
	@mkdir -p $(OBJ)
	$(CC) $(TEST_CFLAGS) -c -o $@ $<

$(RES)/LinuxTest,e1f: $(OBJ)/linuxtest.o test/linuxtest.ld
	@mkdir -p $(RES)
	$(LD) -static -z max-page-size=4096 -T test/linuxtest.ld -o $@.tmp $(OBJ)/linuxtest.o
	printf '\003' | dd of=$@.tmp bs=1 seek=7 conv=notrunc status=none
	mv $@.tmp $@

$(WORK)/LinuxSubsystem.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/LinuxSubsystem: $(WORK)/LinuxSubsystem.elf | tools
	$(BIN)/modlink -o $@ $<

RES_NAME  := LinuxSubsystem
RES_FILES := Messages
RES_EXTRA := $(RES)/Helper,ffd Resources.LinuxSubsystem.Helper \
             $(RES)/LinuxTest,e1f Resources.LinuxSubsystem.LinuxTest
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
