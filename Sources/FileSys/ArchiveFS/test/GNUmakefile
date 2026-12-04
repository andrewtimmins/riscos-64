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
# ArchiveFS's host test: its entries and formats compiled for the host
# (host.c does the SWIs on a host file), run on archives made here by the
# host's own tools and on the 32-bit tree's (run).
#
#   gmake          build work/t_archive and run the test
#   gmake clean

HOSTCC   ?= gcc
WORK     := work
U        := ../upstream
include ../upstream.mk

OURS     := entries tree sink probe tmpfile fmtzip fmtlib $(notdir $(wildcard ../c/fmtspark ../c/fmtarcfs ../c/lzw))
UINC     := -isystem $(U)/zlib -isystem $(U)/bzip2 -isystem $(U)/xz/liblzma/api \
            -isystem $(U)/zstd -isystem $(U)/lz4 -isystem $(U)/libarchive
UPRIV    := -I$(U)/xz/liblzma/common -I$(U)/xz/liblzma/check -I$(U)/xz/liblzma/lz \
            -I$(U)/xz/liblzma/lzma -I$(U)/xz/liblzma/rangecoder -I$(U)/xz/liblzma/delta \
            -I$(U)/xz/liblzma/simple -I$(U)/xz/common
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -D_DEFAULT_SOURCE -D_GNU_SOURCE -Iinc -I$(WORK)/inc $(UINC)
UCFLAGS  := -std=gnu11 -O1 -g -w -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -D_DEFAULT_SOURCE -D_GNU_SOURCE -DHAVE_CONFIG_H -DBZ_NO_STDIO \
            -DZSTD_DISABLE_ASM -I. $(UINC) $(UPRIV)

OBJECTS  := $(addprefix $(WORK)/o/,$(addsuffix .o,$(OURS))) \
            $(addprefix $(WORK)/u/,$(subst /,_,$(UPSTREAM:.c=.o))) $(WORK)/o/host.o $(WORK)/o/hostcompat.o

.PHONY: all clean
all: $(WORK)/t_archive
	./run

$(WORK)/inc:
	@mkdir -p $@
	@for h in ../h/*; do ln -sf ../../$$h $@/$$(basename $$h).h; done

$(WORK)/o/%.o: ../c/% | $(WORK)/inc
	@mkdir -p $(WORK)/o
	$(HOSTCC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/o/host.o: host.c | $(WORK)/inc
	@mkdir -p $(WORK)/o
	$(HOSTCC) $(CFLAGS) -c -o $@ $<

$(WORK)/o/hostcompat.o: hostcompat.c | $(WORK)/inc
	@mkdir -p $(WORK)/o
	$(HOSTCC) $(CFLAGS) -c -o $@ $<

define upstream_rule
$(WORK)/u/$(subst /,_,$(1:.c=.o)): $(U)/$(1) config.h
	@mkdir -p $(WORK)/u
	$(HOSTCC) $(UCFLAGS) $(2) -c -o $$@ $$<
endef
$(foreach f,$(filter-out libarchive/archive_write_set_format_7zip.c libarchive/archive_util.c lz4/%,$(UPSTREAM)),$(eval $(call upstream_rule,$(f),)))
# lz4's own xxhash beside zstd's: its names prefixed.
$(foreach f,$(filter lz4/%,$(UPSTREAM)),$(eval $(call upstream_rule,$(f),-DXXH_NAMESPACE=LZ4_)))
$(eval $(call upstream_rule,libarchive/archive_write_set_format_7zip.c,-D__archive_mktemp=afs_tmp_mktemp -Dwrite=afs_tmp_write -Dread=afs_tmp_read -Dlseek=afs_tmp_lseek -Dclose=afs_tmp_close))
$(eval $(call upstream_rule,libarchive/archive_util.c,-D__archive_mktemp=__archive_mktemp_unused))

$(WORK)/t_archive: $(OBJECTS)
	$(HOSTCC) -o $@ $^

clean:
	rm -rf $(WORK)
