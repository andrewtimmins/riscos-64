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
# The host test of the LUKS2 engine (c.luks2, c.json, with KernelLib's
# ciphers) under the address and undefined behaviour checkers: luksfile,
# and test/interop, which interchanges discs with Linux's cryptsetup (it
# needs cryptsetup, and sudo for dm-crypt).  gmake builds; gmake interop runs it.

CC       := cc
KL       := ../../../Lib/KernelLib
CIPHER   := cipherutil sha256 sha512 blake2b argon2 aes xts chacha poly1305 adiantum
CFLAGS   := -std=c11 -O2 -g -Wall -Wextra -Werror -fsanitize=address,undefined -D_POSIX_C_SOURCE=200809L -Iwork/inc

all: work/luksfile

work/inc:
	@mkdir -p work/inc
	@ln -sf $(abspath ../h/luks2) work/inc/luks2.h
	@ln -sf $(abspath ../h/json) work/inc/json.h
	@ln -sf $(abspath $(KL)/h/cipher) work/inc/cipher.h

work/luksfile: luksfile.c ../c/luks2 ../c/json ../h/luks2 ../h/json $(addprefix $(KL)/c/,$(CIPHER)) | work/inc
	$(CC) $(CFLAGS) -o $@ luksfile.c -x c ../c/luks2 -x c ../c/json $(addprefix -x c $(KL)/c/,$(CIPHER)) -x none

interop: work/luksfile
	./interop

clean:
	rm -rf work
