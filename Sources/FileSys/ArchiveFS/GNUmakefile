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
# ArchiveFS: archives opened as folders (Doc.Plans.Archives).  A module,
# built as any module is (cmhg, KernelLib, GNU ld with Tools.mk.module.ld,
# then modlink), with libarchive and the compressors from upstream/ built
# into work/libupstream.a with compat/config.h.
#
#   gmake          build work/ArchiveFS
#   gmake test     the host test (test/)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
UOBJ     := $(WORK)/u
SOURCES  := module entries tree sink probe compat tmpfile fmtzip fmtlib $(notdir $(wildcard c/fmtspark c/fmtarcfs c/lzw))
OBJECTS  := $(OBJ)/ArchiveFSHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

U        := upstream
UINC     := -isystem $(U)/zlib -isystem $(U)/bzip2 -isystem $(U)/xz/liblzma/api \
            -isystem $(U)/zstd -isystem $(U)/lz4 -isystem $(U)/libarchive
UPRIV    := -I$(U)/xz/liblzma/common -I$(U)/xz/liblzma/check -I$(U)/xz/liblzma/lz \
            -I$(U)/xz/liblzma/lzma -I$(U)/xz/liblzma/rangecoder -I$(U)/xz/liblzma/delta \
            -I$(U)/xz/liblzma/simple -I$(U)/xz/common

# Our own code: as every module's, compat/ first (its time.h, string.h...).
CFLAGS   := $(PRIVILEGED_CFLAGS) -Icompat -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc $(UINC)
# Upstream's: unchanged sources, their own warnings not ours to fix.
UCFLAGS  := $(filter-out -Werror -Wall -Wextra -Wshadow -Wstrict-prototypes -std=c11,$(PRIVILEGED_CFLAGS)) \
            -std=gnu11 -w -DHAVE_CONFIG_H -DBZ_NO_STDIO -DZSTD_DISABLE_ASM \
            -Icompat -I$(KERNELLIB)/$(WORK)/inc $(UINC) $(UPRIV)

include upstream.mk
UOBJECTS := $(addprefix $(UOBJ)/,$(subst /,_,$(UPSTREAM:.c=.o)))

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/ArchiveFS

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/ArchiveFSHdr.s $(OBJ)/ArchiveFSHdr.h &: cmhg/ArchiveFSHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/ArchiveFSHdr.s -d $(OBJ)/ArchiveFSHdr.h cmhg/ArchiveFSHdr

$(OBJ)/ArchiveFSHdr.o: $(OBJ)/ArchiveFSHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/ArchiveFSHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# Each upstream file by its path, / made _ (two zlibs' names never meet).
define upstream_rule
$(UOBJ)/$(subst /,_,$(1:.c=.o)): $(U)/$(1) compat/config.h | libraries
	@mkdir -p $(UOBJ)
	$(CC) $(UCFLAGS) $(2) -c -o $$@ $$<
endef
$(foreach f,$(filter-out libarchive/archive_write_set_format_7zip.c libarchive/archive_util.c lz4/%,$(UPSTREAM)),$(eval $(call upstream_rule,$(f),)))
# lz4's own xxhash beside zstd's: its names prefixed.
$(foreach f,$(filter lz4/%,$(UPSTREAM)),$(eval $(call upstream_rule,$(f),-DXXH_NAMESPACE=LZ4_)))
# 7-Zip's writer keeps its packed streams in a temporary file: ours, in
# memory (c.compat afs_tmp_*).
$(eval $(call upstream_rule,libarchive/archive_write_set_format_7zip.c,-D__archive_mktemp=afs_tmp_mktemp -Dwrite=afs_tmp_write -Dread=afs_tmp_read -Dlseek=afs_tmp_lseek -Dclose=afs_tmp_close))
$(eval $(call upstream_rule,libarchive/archive_util.c,-D__archive_mktemp=__archive_mktemp_unused))

$(WORK)/libupstream.a: $(UOBJECTS)
	rm -f $@
	$(AR) rcs $@ $^

$(WORK)/ArchiveFS.elf: $(OBJECTS) $(WORK)/libupstream.a $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) \
	      $(WORK)/libupstream.a $(LIBRARIES) $(LIBGCC)

$(WORK)/ArchiveFS: $(WORK)/ArchiveFS.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -s -C test

# The archive types' icons (mksprites, on the Modern theme's mkicons), in
# ResourceFS as Resources.ArchiveFS.Sprites, Sprites22 and Sprites11 for
# the module's *IconSprites at start (c.module).
$(WORK)/spr/Sprites,ff9 $(WORK)/spr/Sprites22,ff9 $(WORK)/spr/Sprites11,ff9 &: mksprites \
               ../../SystemRes/DesktopBoot/Themes/mkicons
	@python3 -I mksprites $(WORK)/spr
RES_NAME  := ArchiveFS
RES_FILES :=
RES_EXTRA := $(WORK)/spr/Sprites,ff9 Resources.ArchiveFS.Sprites \
             $(WORK)/spr/Sprites22,ff9 Resources.ArchiveFS.Sprites22 \
             $(WORK)/spr/Sprites11,ff9 Resources.ArchiveFS.Sprites11
include $(TOOLS)/mk/resources.mk

-include $(wildcard $(OBJ)/*.d) $(wildcard $(UOBJ)/*.d)

clean:
	rm -rf $(WORK)
