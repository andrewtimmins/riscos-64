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
# pkg (Doc.Plans.Packages 3): one static C program on CLib, for !Unix's
# /usr/bin, and the same source built for the host, where it is the
# repository's tester and makes !Unix for a card image (pkg --root).
#
#   gmake          work/pkg,e1f for the machine: CLib (Tools.mk.sdk/mk),
#                  with libcurl, OpenSSL and liblzma as ports/mkunix stages
#                  them (PORTS_STAGE, its <work>/stage)
#   gmake host     work/host/pkg, on the host's libcurl, libcrypto and liblzma
#   gmake test     the host's unit tests (test/unit) and the transaction
#                  tests (test/run: packages made and signed there, installed,
#                  upgraded, removed, killed at each step and recovered)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK      := work
OBJ       := $(WORK)/o
SOURCES   := util control version manifest archive sig context db repo rpk resolve txn main
LIBSRC    := $(filter-out main,$(SOURCES))
HEADERS   := $(wildcard h/*)

# Where ports/mkunix staged its libraries (<work>/stage): libcurl, libssl,
# libcrypto, liblzma and libz, and their headers in usr/include.
PORTS_STAGE ?=
STAGE_LIBS  := curl ssl crypto lzma z

.PHONY: all host test clean headers stage-check
.SECONDARY:

all: $(WORK)/pkg,e1f

headers:
	@mkdir -p $(WORK)/inc
	@for h in $(notdir $(HEADERS)); do ln -sf ../../h/$$h $(WORK)/inc/$$h.h; done

stage-check:
	@test -n "$(PORTS_STAGE)" -a -e "$(PORTS_STAGE)/usr/lib/liblzma.a" || \
	  { echo "pkg: gmake PORTS_STAGE=<ports/mkunix work>/stage (it needs libcurl, OpenSSL and liblzma from there)"; exit 1; }

# --- for the machine ---------------------------------------------------

TCFLAGS := $(SDK_CFLAGS) -DPKG_RISCOS -I$(WORK)/inc -isystem $(PORTS_STAGE)/usr/include

$(OBJ)/%.o: c/% $(SDK_LIBC) | headers stage-check
	@mkdir -p $(OBJ)
	$(CC) $(TCFLAGS) -x c -c -o $@ $<

$(WORK)/pkg.elf: $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(SDK_LIBC) | stage-check
	$(CC) $(SDK_LDFLAGS) -o $@ $(filter %.o,$^) -L$(PORTS_STAGE)/usr/lib \
	      $(addprefix -l,$(STAGE_LIBS))

$(WORK)/pkg,e1f: $(WORK)/pkg.elf
	$(CROSS)strip -o $@ $<

# --- for the host ------------------------------------------------------

HOSTCC     ?= cc
HOSTCFLAGS := -std=c11 -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes \
              -I$(WORK)/inc
HOSTLIBS   := -lcurl -lcrypto -llzma
HOBJ       := $(WORK)/host/o
# gmake host SAN=1: with AddressSanitizer and UBSan (whose inserted checks
# make GCC see a NULL format in vsnprintf that is not there).
ifneq ($(SAN),)
HOSTCFLAGS += -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-format-truncation
endif

$(HOBJ)/%.o: c/% $(HEADERS) | headers
	@mkdir -p $(HOBJ)
	$(HOSTCC) $(HOSTCFLAGS) -x c -c -o $@ $<

$(WORK)/host/libpkg.a: $(addprefix $(HOBJ)/,$(addsuffix .o,$(LIBSRC)))
	rm -f $@
	ar rcs $@ $^

$(WORK)/host/pkg: $(HOBJ)/main.o $(WORK)/host/libpkg.a
	$(HOSTCC) $(HOSTCFLAGS) -o $@ $^ $(HOSTLIBS)

$(WORK)/host/unit: test/unit $(WORK)/host/libpkg.a $(HEADERS) | headers
	$(HOSTCC) $(HOSTCFLAGS) -x c -o $@ test/unit -x none $(WORK)/host/libpkg.a $(HOSTLIBS)

host: $(WORK)/host/pkg

test: $(WORK)/host/pkg $(WORK)/host/unit
	$(WORK)/host/unit
	python3 -I test/run $(WORK)/host/pkg

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
