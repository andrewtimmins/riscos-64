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
# mbedTLS 3.6.8 (upstream/, Mbed TLS's release of 16/11/2026, Apache 2.0:
# upstream/LICENSE), built for modules: one archive, work/libmbedtls.a, of
# its crypto, X.509 and TLS libraries, compiled as privileged code is (no
# SIMD, KernelLib's headers), with riscos64/riscos64_config.h over
# upstream's default configuration and riscos64/platform.c for entropy,
# time and mutexes.  A module adds -I$(MBEDTLS)/riscos64
# -I$(MBEDTLS)/upstream/include and $(MBEDTLS_CONFIG) to its CFLAGS.
#
# upstream/ is the release less its tests/, framework/, programs/ and
# visualc/ directories (test suites and Windows project files, not built
# here); nothing in it is changed.

include ../../../Tools/mk/aarch64.mk

KERNELLIB := ../KernelLib
WORK      := work
OBJ       := $(WORK)/o
UP        := upstream

MBEDTLS_CONFIG := -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'

# Upstream's code is compiled as it is: the privileged code generation
# flags, without the tree's own -Werror and -Wshadow, which are for ours.
UP_CFLAGS := $(filter-out -Werror -Wshadow -Wstrict-prototypes,$(PRIVILEGED_CFLAGS)) \
             -Wno-unused-parameter -Wno-sign-compare \
             -Iriscos64 -I$(UP)/include -I$(UP)/library -I$(KERNELLIB)/$(WORK)/inc $(MBEDTLS_CONFIG) \
             -include riscos64/fastmem.h
OUR_CFLAGS := $(PRIVILEGED_CFLAGS) -Iriscos64 -I$(UP)/include -I$(KERNELLIB)/$(WORK)/inc \
              $(MBEDTLS_CONFIG)

# The Cryptography Extension's files (riscos64_config.h), with the SIMD
# registers and +crypto (CRYPTO_CFLAGS, Tools.mk aarch64.mk): aes, gcm and
# aesce through aesce.c's Linux detection (getauxval, riscos64/sys/
# auxv.h), sha256 and sha512 with that header forced in.  A module calls
# mbedTLS only inside a claim of the SIMD unit (KernelLib h.simd).
# CRYPTO_ON=0 builds them as the rest, with the extension off.
CRYPTO_ON ?= 1
ifeq ($(CRYPTO_ON),1)
CRYPTO_UP := $(filter-out -Werror -Wshadow -Wstrict-prototypes -fno-builtin,$(CRYPTO_CFLAGS)) \
             -Wno-unused-parameter -Wno-sign-compare \
             -Iriscos64 -I$(UP)/include -I$(UP)/library -I$(KERNELLIB)/$(WORK)/inc $(MBEDTLS_CONFIG) \
             -include riscos64/fastmem.h
$(OBJ)/aes.o $(OBJ)/gcm.o $(OBJ)/aesce.o: UP_FLAGS = $(CRYPTO_UP) -D__linux__
$(OBJ)/sha256.o $(OBJ)/sha512.o: UP_FLAGS = $(CRYPTO_UP) -include riscos64/sys/auxv.h
else
UP_CFLAGS += -DRISCOS64_NO_CRYPTO
endif
UP_FLAGS ?= $(UP_CFLAGS)

UP_SOURCES := $(notdir $(wildcard $(UP)/library/*.c))
OBJECTS    := $(addprefix $(OBJ)/,$(UP_SOURCES:.c=.o)) $(OBJ)/platform.o

.PHONY: all clean libraries FORCE
all: $(WORK)/libmbedtls.a

libraries:
	@$(MAKE) -s -C $(KERNELLIB)

$(OBJ)/%.o: $(UP)/library/%.c riscos64/riscos64_config.h riscos64/threading_alt.h \
            riscos64/sys/auxv.h riscos64/fastmem.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(UP_FLAGS) -c -o $@ $<

$(OBJ)/platform.o: riscos64/platform.c riscos64/riscos64_config.h riscos64/mbedtls_riscos64.h \
                   riscos64/threading_alt.h | libraries
	@mkdir -p $(OBJ)
	$(CC) $(OUR_CFLAGS) -x c -c -o $@ $<

$(WORK)/libmbedtls.a: $(OBJECTS)
	rm -f $@
	$(AR) rcs $@ $^

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
