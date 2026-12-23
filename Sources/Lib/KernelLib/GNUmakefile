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
# KernelLib, the C library for RiscOS-64 (AArch64): the RISC OS interface and
# standard C, in one library.  See ReadMe.
#
#   gmake          build work/libkernellib.a and the headers in work/inc
#   gmake test     also build the portable parts on the host and compare
#                  them with the host's C library
#   gmake clean

include ../../../Tools/mk/aarch64.mk

HOSTCC   ?= cc

WORK     := work
INC      := $(WORK)/inc
OBJ      := $(WORK)/o

# The RISC OS interface (SWIs, kernel.h, modules' veneers, ResourceFS and
# MessageTrans): it calls nothing but itself, so standard C, built on it,
# never becomes something it needs.  The one exception is main, which
# only a runnable module's start entry (c.modstart) calls.
OS_SOURCES := swi kernel swix modbadswi modstart resourcefiles messages simd
OS_OBJECTS := $(addprefix $(OBJ)/,$(addsuffix .o,$(OS_SOURCES)))
OS_ALLOWED := main

# Disc encryption's cryptography (h.cipher, Doc.Plans.FSFeatures 3).
CIPHER   := cipherutil sha256 sha512 blake2b argon2 aes xts chacha poly1305 adiantum
# Per-home encryption's records (h.fscrypt), on those.
FSCRYPT  := fscrypt
# aesce: the Cryptography Extension's (h.cipher), built with CRYPTO_CFLAGS.
CIPHER_CE := aesce

# Standard C, and the C runtime.
SOURCES  := string format sprintf stdout strtol qsort abs malloc assert abort \
            runtime start errno time threads mtx cnd once tss exit getenv signal fileio stdiofile termios mman posix \
            bands userdb shares ntlm drives machname fsx fsxformat latin1 fsnames \
            $(CIPHER) $(FSCRYPT)
OBJECTS  := $(OS_OBJECTS) $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/errnos.o \
            $(OBJ)/crypt_sha512.o $(OBJ)/memcpy.s.o $(OBJ)/memset.s.o $(OBJ)/aesce.o

# sha512-crypt: musl's own source, unchanged (h.crypt; Doc.Plans.Users2, 4.2).
MUSL_CRYPT := ../CLib/upstream/src/crypt/crypt_sha512.c

# The OS's SWI numbers (swinums_os.h, -n) and each OS error's errno
# (errnos.c, -e; Doc.Interface.Programs, rule 3) come from the kernel's SWI
# definitions, through Tools.swigen (Doc.Interface.ABI, "The SWI
# definitions").
TOOLS    := ../../../Tools
SWIGEN   := $(TOOLS)/work/bin/swigen
OS_SWIS  := ../../Kernel/SWIs

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(INC)

.PHONY: all built headers test test-mem clean FORCE
.SECONDARY:

# One build of it at a time: every component's makefile asks for it
# (FORCE), and two makes writing the same objects at once left a corrupt
# signal.o in the archive on 22/12/2026 (no sigaltstack, so TestProg
# would not link).  The second waits for the first, then finds it built.
all:
	@mkdir -p $(WORK)
	@flock $(WORK)/.build.lock $(MAKE) --no-print-directory built

built: $(WORK)/libkernellib.a

headers: $(INC)/swinums_os.h
	$(call link_headers,$(INC))

$(INC)/swinums_os.h: $(OS_SWIS) $(SWIGEN)
	@mkdir -p $(INC)
	$(SWIGEN) -n $@ $(OS_SWIS)

$(OBJ)/%.o: c/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/aesce.o: c/aesce h/cipher | headers
	@mkdir -p $(OBJ)
	$(CC) $(filter-out -Wshadow,$(CRYPTO_CFLAGS)) -I$(INC) -x c -c -o $@ $<

$(OBJ)/%.s.o: s/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

# musl's warnings are musl's: two its own build does not ask for.
$(OBJ)/crypt_sha512.o: $(MUSL_CRYPT) | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -Wno-sign-compare -Wno-missing-braces -c -o $@ $<

$(SWIGEN): FORCE
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/errnos.c: $(OS_SWIS) $(SWIGEN)
	@mkdir -p $(OBJ)
	$(SWIGEN) -e $@ $(OS_SWIS)

$(OBJ)/errnos.o: $(OBJ)/errnos.c | headers
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/libkernellib.a: $(OBJECTS)
	@defined="$$($(NM) -g --defined-only $(OS_OBJECTS) | awk 'NF == 3 {print $$3}' | tr '\n' ' ')"; \
	 for u in $$($(NM) -u $(OS_OBJECTS) | awk 'NF == 2 {print $$2}' | sort -u); do \
	   case " $$defined $(OS_ALLOWED) " in \
	     *" $$u "*) ;; \
	     *) echo "KernelLib's RISC OS interface calls $$u, which it does not define"; exit 1;; \
	   esac; \
	 done
	rm -f $@
	$(AR) rcs $@ $^

# --- host tests ---------------------------------------------------------
#
# The portable parts, built for the host under renamed symbols
# (test/h/rename) and compared with the host's C library.

HOST     := $(WORK)/host
PORTABLE := string format sprintf strtol qsort abs
HCFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -fno-builtin \
            -fsanitize=address,undefined -fno-sanitize-recover=all

$(HOST)/%.o: c/% test/h/rename | headers
	@mkdir -p $(HOST)
	$(HOSTCC) $(HCFLAGS) -include test/h/rename -I$(INC) -x c -c -o $@ $<

# The test's own deliberate odd formats and clang pragmas, under GCC.
$(HOST)/t_clib.o: test/c/t_clib
	@mkdir -p $(HOST)
	$(HOSTCC) $(HCFLAGS) -Wno-format -Wno-unknown-pragmas -x c -c -o $@ $<

$(HOST)/t_clib: $(HOST)/t_clib.o $(addprefix $(HOST)/,$(addsuffix .o,$(PORTABLE)))
	$(HOSTCC) $(HCFLAGS) -o $@ $^

# The property lists (c.fsx, Doc.Interface.FSExtensions): portable C on
# the host's own headers.
$(HOST)/t_fsx: c/fsx h/fsx test/c/t_fsx
	@mkdir -p $(HOST)/fsxinc
	@ln -sf ../../../h/fsx $(HOST)/fsxinc/fsx.h
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	          -fno-sanitize-recover=all -I$(HOST)/fsxinc -x c c/fsx -x c test/c/t_fsx -o $@

# File names between Unicode discs and the alphabet (h.fsnames).
$(HOST)/t_fsnames: c/fsnames h/fsnames test/c/t_fsnames
	@mkdir -p $(HOST)/fsninc
	@ln -sf ../../../h/fsnames $(HOST)/fsninc/fsnames.h
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	          -fno-sanitize-recover=all -DFSNAMES_HOST -I$(HOST)/fsninc -x c c/fsnames \
	          -x c test/c/t_fsnames -o $@

# Disc encryption's cryptography (h.cipher): published test vectors, and
# test/cipher.py, which checks XTS and HKDF against Python's cryptography.
$(HOST)/t_cipher: $(addprefix c/,$(CIPHER)) h/cipher test/c/t_cipher
	@mkdir -p $(HOST)/cipherinc
	@ln -sf ../../../h/cipher $(HOST)/cipherinc/cipher.h
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	          -fno-sanitize-recover=all -I$(HOST)/cipherinc $(addprefix -x c c/,$(CIPHER)) \
	          -x c test/c/t_cipher -o $@

# The Cryptography Extension's AES (c.aesce) against the portable code, built
# for AArch64 Linux and run under qemu-aarch64 (which has the instructions).
CE_CC := $(shell command -v aarch64-linux-gnu-gcc)
CE_RUN := $(shell command -v qemu-aarch64-static || command -v qemu-aarch64)
$(HOST)/t_cipher_ce: $(addprefix c/,$(CIPHER) $(CIPHER_CE)) h/cipher test/c/t_cipher
	@mkdir -p $(HOST)/cipherinc
	@ln -sf ../../../h/cipher $(HOST)/cipherinc/cipher.h
	$(CE_CC) -std=c11 -O1 -static -march=armv8-a+crypto -Wall -Wextra -Werror -DCIPHER_CE -I$(HOST)/cipherinc \
	          $(addprefix -x c c/,$(CIPHER) $(CIPHER_CE)) -x c test/c/t_cipher -o $@

# Per-home encryption (h.fscrypt): test/fscrypt.py works the same names and
# contents out as Linux's fscrypt does.
$(HOST)/t_fscrypt: $(addprefix c/,$(CIPHER) $(FSCRYPT)) h/cipher h/fscrypt test/c/t_fscrypt
	@mkdir -p $(HOST)/cipherinc
	@ln -sf ../../../h/cipher $(HOST)/cipherinc/cipher.h
	@ln -sf ../../../h/fscrypt $(HOST)/cipherinc/fscrypt.h
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	          -fno-sanitize-recover=all -I$(HOST)/cipherinc $(addprefix -x c c/,$(CIPHER) $(FSCRYPT)) \
	          -x c test/c/t_fscrypt -o $@

# RISC OS's Latin-1 and UTF-8 (h.latin1): the conversion the translator,
# the Wimp and the Wayland bridge share: 5.30's table, ISO 8859-1, round trips.
$(HOST)/t_latin1: c/latin1 h/latin1 test/c/t_latin1
	@mkdir -p $(HOST)/latin1inc
	@ln -sf ../../../h/latin1 $(HOST)/latin1inc/latin1.h
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	          -fno-sanitize-recover=all -DLATIN1_HOST -I$(HOST)/latin1inc -x c c/latin1 \
	          -x c test/c/t_latin1 -o $@

test-ce: $(HOST)/t_cipher_ce
	$(CE_RUN) -cpu max $(HOST)/t_cipher_ce | python3 -I test/cipher.py

# memcpy, memmove and memset as they run on AArch64, the assembler for
# every size, checked for every length to 256 and alignment pair under
# qemu (test.c.t_memfast; T_MEMFAST_BENCH=1 times 1 to 64 bytes).  The
# library's objects, built as here, with their symbols prefixed kl_ so
# they meet nothing of the host's C library.
MEM_FLAGS := -std=c11 -O2 -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns \
             -mgeneral-regs-only -mstrict-align -fno-stack-protector -I$(INC)
$(HOST)/t_memfast: c/string s/memcpy s/memset test/c/t_memfast test/c/memcheck | headers
	@mkdir -p $(HOST)/mem
	$(CE_CC) $(MEM_FLAGS) -c -o $(HOST)/mem/string.o -x c c/string
	$(CE_CC) $(MEM_FLAGS) -c -o $(HOST)/mem/memcpy.o -x assembler-with-cpp s/memcpy
	$(CE_CC) $(MEM_FLAGS) -c -o $(HOST)/mem/memset.o -x assembler-with-cpp s/memset
	for o in string memcpy memset; do \
	  aarch64-linux-gnu-objcopy --prefix-symbols=kl_ $(HOST)/mem/$$o.o $(HOST)/mem/kl_$$o.o || exit 1; \
	done
	$(CE_CC) -std=c11 -O2 -static -Wall -Wextra -Werror -Itest/c -o $@ -x c test/c/t_memfast -x none \
	  $(HOST)/mem/kl_string.o $(HOST)/mem/kl_memcpy.o $(HOST)/mem/kl_memset.o

test-mem: $(HOST)/t_memfast
	$(CE_RUN) $(HOST)/t_memfast

test: all $(HOST)/t_clib $(HOST)/t_fsx $(HOST)/t_fsnames $(HOST)/t_cipher $(HOST)/t_fscrypt $(HOST)/t_latin1
	$(HOST)/t_clib
	$(HOST)/t_latin1
	$(HOST)/t_fsx
	$(HOST)/t_fsnames
	$(HOST)/t_cipher | python3 -I test/cipher.py
	$(HOST)/t_fscrypt | python3 -I test/fscrypt.py

-include $(DEPENDENCIES)

clean:
	rm -rf $(WORK)
