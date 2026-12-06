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
# Keyring: each account's saved passwords (Doc.Plans.Keyring).  The module
# and its Messages in ResourceFS, on mbedTLS (Lib.mbedTLS) for PBKDF2 and
# ChaCha20-Poly1305.
#
#   gmake            build work/Keyring
#   gmake test-host  c.store and c.items on the host (test.keyring)

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
MBEDTLS  := ../../Lib/mbedTLS
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module store items selftest
HEADERS  := keyring
OBJECTS  := $(OBJ)/KeyringHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ)/inc -I$(OBJ) -I$(MBEDTLS)/riscos64 -I$(MBEDTLS)/upstream/include \
            -I$(KERNELLIB)/$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"riscos64_config.h"'

LIBRARIES := $(MBEDTLS)/$(WORK)/libmbedtls.a $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all libraries tools clean FORCE test-host
.SECONDARY:

all: $(WORK)/Keyring $(WORK)/bin/keyring,e1f

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/KeyringHdr.s $(OBJ)/KeyringHdr.h &: cmhg/KeyringHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/KeyringHdr.s -d $(OBJ)/KeyringHdr.h cmhg/KeyringHdr

$(OBJ)/KeyringHdr.o: $(OBJ)/KeyringHdr.s
	$(AS) -o $@ $<

# The headers in h/ are included as "types.h".
$(OBJ)/inc/%.h: h/%
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(OBJ)/KeyringHdr.h $(addprefix $(OBJ)/inc/,$(addsuffix .h,$(HEADERS))) | libraries
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Keyring.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Keyring: $(WORK)/Keyring.elf | tools
	$(BIN)/modlink -o $@ $<

# keyring (c.keyring): the keyring from a shell, a program on CLib for
# !Unix's bin, as Users' passwd is.
$(OBJ)/sdk/%.o: c/% $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -x c -c -o $@ $<

$(WORK)/bin/%,e1f: $(OBJ)/sdk/%.o $(SDK_LIBS)
	@mkdir -p $(WORK)/bin
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/$*.elf $<
	$(CROSS)strip -o $@ $(WORK)/$*.elf

RES_NAME  := Keyring
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

# The file and the items on the host, against mbedTLS built for the host
# with its default configuration.
HOSTCC   ?= cc
HOST     := $(WORK)/host
MB_SRC   := $(wildcard $(MBEDTLS)/upstream/library/*.c)
MB_OBJ   := $(patsubst $(MBEDTLS)/upstream/library/%.c,$(HOST)/mb/%.o,$(MB_SRC))

test-host: $(HOST)/keyring
	$(HOST)/keyring

$(HOST)/mb/%.o: $(MBEDTLS)/upstream/library/%.c
	@mkdir -p $(HOST)/mb
	$(HOSTCC) -O1 -I$(MBEDTLS)/upstream/include -I$(MBEDTLS)/upstream/library -c -o $@ $<

$(HOST)/libmb.a: $(MB_OBJ)
	ar rcs $@ $^

$(HOST)/keyring: c/store c/items test/keyring h/keyring $(HOST)/libmb.a
	@mkdir -p $(HOST)/inc
	@ln -sf ../../../h/keyring $(HOST)/inc/keyring.h
	$(HOSTCC) -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I$(HOST)/inc \
	          -I$(MBEDTLS)/upstream/include -x c c/store -x c c/items -x c test/keyring \
	          -x none $(HOST)/libmb.a -o $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
