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
# Btrfs, the Btrfs format driver, read only (Doc.Plans.Btrfs): a module, built
# as any module is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then
# modlink), with the zlib and zstd decoders from ArchiveFS's upstream/ built
# into work/libupstream.a (upstream.mk).
#
#   gmake          build work/Btrfs
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module csum volume file decomp riscos free tree write compress mkfs check
OBJECTS  := $(OBJ)/BtrfsHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

include upstream.mk
UOBJ     := $(WORK)/u
UOBJECTS := $(addprefix $(UOBJ)/,$(subst /,_,$(UPSTREAM:.c=.o)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc \
            $(addprefix -isystem ,$(UINC))
# Upstream's: unchanged sources, their own warnings not ours to fix (as ArchiveFS builds them).
UCFLAGS  := $(filter-out -Werror -Wall -Wextra -Wshadow -Wstrict-prototypes -std=c11,$(PRIVILEGED_CFLAGS)) \
            -std=gnu11 -w -DZSTD_DISABLE_ASM -I$(KERNELLIB)/$(WORK)/inc $(addprefix -isystem ,$(UINC))

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Btrfs

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/BtrfsHdr.s $(OBJ)/BtrfsHdr.h &: cmhg/BtrfsHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/BtrfsHdr.s -d $(OBJ)/BtrfsHdr.h cmhg/BtrfsHdr

$(OBJ)/BtrfsHdr.o: $(OBJ)/BtrfsHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/BtrfsHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

define upstream_rule
$(UOBJ)/$(subst /,_,$(1:.c=.o)): $(U)/$(1) | libraries headers
	@mkdir -p $(UOBJ)
	$(CC) $(UCFLAGS) -c -o $$@ $$<
endef
$(foreach f,$(UPSTREAM),$(eval $(call upstream_rule,$(f))))

$(WORK)/libupstream.a: $(UOBJECTS)
	rm -f $@
	$(AR) rcs $@ $^

$(WORK)/Btrfs.elf: $(OBJECTS) $(WORK)/libupstream.a $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) \
	      $(WORK)/libupstream.a $(LIBRARIES) $(LIBGCC)

$(WORK)/Btrfs: $(WORK)/Btrfs.elf | tools
	$(BIN)/modlink -o $@ $<

RES_NAME  := Btrfs
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d) $(wildcard $(UOBJ)/*.d)

clean:
	rm -rf $(WORK)
