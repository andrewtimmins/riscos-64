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
#                  with libcurl, OpenSSL, liblzma and zlib from a sysroot of
#                  the ports' -dev packages: SYSROOT=<dir>, or work/sysroot
#                  extracted from curl-dev, openssl-dev, xz-dev and zlib-dev
#                  in PKGS (default ../work/pkgs, mkpkg's)
#   gmake host     work/host/pkg, on the host's libcurl, libcrypto and liblzma
#   gmake test     the host's unit tests (test/unit) and the transaction
#                  tests (test/run: packages made and signed there, installed,
#                  upgraded, removed, killed at each step and recovered)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

# PKG_WORK (where everything is made) and SYSROOT may come from the
# environment, as the pkg recipe gives them: on the command line make would
# pass them on to the SDK's own make as well.
PKG_WORK  ?= work
WORK      := $(PKG_WORK)
OBJ       := $(WORK)/o
SOURCES   := util control version manifest archive sig context db repo rpk resolve txn main
LIBSRC    := $(filter-out main,$(SOURCES))
HEADERS   := $(wildcard h/*)

# The sysroot: usr/include and usr/lib holding libcurl, libssl, libcrypto,
# liblzma and libz, as mkpkg's sysroot for a recipe holds its makedepends.
# SYSROOT=<dir> uses one already made (the pkg recipe passes $sysroot);
# otherwise work/sysroot is made from the -dev packages in PKGS.
PKGS        ?= ../work/pkgs
DEVPKGS     := curl-dev openssl-dev xz-dev zlib-dev
ifeq ($(SYSROOT),)
SYSROOT     := $(WORK)/sysroot
SYSROOT_DEP := $(WORK)/sysroot/.made
endif
STAGE_LIBS  := curl ssl crypto lzma z

.PHONY: all host test clean headers sysroot-check
.SECONDARY:

all: $(WORK)/pkg,e1f

headers:
	@mkdir -p $(WORK)/inc
	@for h in $(notdir $(HEADERS)); do ln -sf $(CURDIR)/h/$$h $(WORK)/inc/$$h.h; done

# The newest package of each name in PKGS, extracted by rpk.py (which
# checks every file against the package's Files as it writes it).
newest = ls $(PKGS)/$(1)-[0-9]*.rpk 2>/dev/null | sort -V | tail -1

$(WORK)/sysroot/.made: $(wildcard $(addprefix $(PKGS)/,$(addsuffix -[0-9]*.rpk,$(DEVPKGS))))
	@for p in $(DEVPKGS); do test -n "$$($(call newest,$$p))" || \
	  { echo "pkg: no $$p package in $(PKGS) (./mkpkg curl xz zlib, or gmake PKGS=<dir> or SYSROOT=<dir>)"; exit 1; }; done
	rm -rf $(WORK)/sysroot
	@mkdir -p $(WORK)/sysroot
	@for p in $(DEVPKGS); do f=$$($(call newest,$$p)); echo "pkg: sysroot: $$(basename $$f)"; \
	  python3 -I ../lib/rpk.py extract $$f $(WORK)/sysroot || exit 1; done
	@touch $@

sysroot-check: $(SYSROOT_DEP)
	@test -e "$(SYSROOT)/usr/lib/liblzma.a" -a -e "$(SYSROOT)/usr/lib/libcurl.a" || \
	  { echo "pkg: $(SYSROOT) has no liblzma.a or libcurl.a (curl-dev, openssl-dev, xz-dev, zlib-dev)"; exit 1; }

# --- for the machine ---------------------------------------------------

TCFLAGS := $(SDK_CFLAGS) -DPKG_RISCOS -I$(WORK)/inc -isystem $(SYSROOT)/usr/include

$(OBJ)/%.o: c/% $(SDK_LIBS) | headers sysroot-check
	@mkdir -p $(OBJ)
	$(CC) $(TCFLAGS) -x c -c -o $@ $<

$(WORK)/pkg.elf: $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(SDK_LIBS) | sysroot-check
	$(CC) $(SDK_LDFLAGS) -o $@ $(filter %.o,$^) -L$(SYSROOT)/usr/lib \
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
