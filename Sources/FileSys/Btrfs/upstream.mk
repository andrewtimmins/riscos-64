# Copyright 2026 RISC OS Developments Ltd; licensed under the Apache License,
# Version 2.0 (see the GNUmakefile).
#
# The decoders Btrfs builds in, for the module and the host test alike:
# the upstream zlib and zstd that ArchiveFS already carries (its
# upstream/, zlib's licence and zstd's BSD; Doc.Licences.NOTICES), the
# decompressing half only.  Paths from this directory or test/.
U        := $(dir $(lastword $(MAKEFILE_LIST)))../ArchiveFS/upstream
UINC     := $(U)/zlib $(U)/zstd $(U)/zstd/common
UPSTREAM := zlib/adler32.c zlib/crc32.c zlib/inffast.c zlib/inflate.c zlib/inftrees.c zlib/zutil.c \
            zstd/common/entropy_common.c zstd/common/error_private.c zstd/common/fse_decompress.c \
            zstd/common/zstd_common.c zstd/common/xxhash.c zstd/common/debug.c \
            zstd/decompress/huf_decompress.c zstd/decompress/zstd_ddict.c \
            zstd/decompress/zstd_decompress.c zstd/decompress/zstd_decompress_block.c
