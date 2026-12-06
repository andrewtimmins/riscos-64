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
# What a ported library's makefile shares (Doc.Plans.SDK, "Porting
# libraries"): the SDK to build on, where the library and its headers
# go in the SDK, and its test programs built with test.c.portrun.
#
# A port is upstream/ (the release as it came, untouched), riscos64/ (what
# upstream's configure would have made: its configuration headers) and a
# GNUmakefile naming upstream's sources, which includes this.  It sets
# PORT (the library's name: libPORT.a), PORT_SOURCES (upstream/'s .c
# files), PORT_HEADERS (the headers a program includes, as upstream path
# = installed name), PORT_CFLAGS and PORT_TESTS (each test's name and
# sources, below).

SDKROOT  := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
SDK      := $(SDKROOT)/work/sdk
SDKDIR   := $(SDK)/riscos64
USE_SDK  := -B$(SDK)/ -specs=riscos64.specs

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
AR       := $(CROSS)ar
STRIP    := $(CROSS)strip

WORK     := work
OBJ      := $(WORK)/o
TESTOUT  := $(WORK)/test
comma    := ,

CFLAGS   := $(USE_SDK) -O2 -g -MMD -MP $(PORT_CFLAGS)

PORT_OBJS := $(patsubst %.c,$(OBJ)/%.o,$(PORT_SOURCES))

.PHONY: all lib tests install clean
.SECONDARY:

all: lib tests

lib: $(WORK)/lib$(PORT).a

# What the specs file links into every program: a test relinks when
# either changes (musl, or our RISC OS layer).
SDK_LINKED := $(SDKDIR)/lib/libc.a $(SDKDIR)/lib/libriscos.a

$(SDK_LINKED):
	@echo "$(PORT): build the SDK first (gmake -C $(SDKROOT))"; exit 1

$(OBJ)/%.o: %.c $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/lib$(PORT).a: $(PORT_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

# Into the SDK beside the C library, so that a program links it with
# -l$(PORT) and includes its headers as upstream names them.  cp -p: an
# install of an unchanged library keeps its time, so what links it is
# not relinked (WaylandServer installs libffi and libwayland every make).
install: lib
	mkdir -p $(SDKDIR)/include $(SDKDIR)/lib
	cp -p $(WORK)/lib$(PORT).a $(SDKDIR)/lib/
	@for h in $(PORT_HEADERS); do \
	  from=$${h%%=*}; to=$${h#*=}; mkdir -p $$(dirname $(SDKDIR)/include/$$to); \
	  echo "cp -p $$from $(SDKDIR)/include/$$to"; cp -p $$from $(SDKDIR)/include/$$to; done

# A test: TEST_<name> names its sources (with or without .c, as the
# tree's own have none); TESTFLAGS_<name> and TESTLIBS_<name> any more
# flags and libraries.  Its main becomes port_main, under test.c.portrun.
tests: $(foreach t,$(PORT_TESTS),$(TESTOUT)/$(t)$(comma)e1f)

$(OBJ)/portrun_%.o: $(SDKROOT)/test/c/portrun $(SDKDIR)/lib/libc.a
	@mkdir -p $(OBJ)
	$(CC) $(USE_SDK) -O2 -Wall -Wextra -Werror -DPORT_NAME='"$*"' -x c -c -o $@ $<

test_obj = $(OBJ)/test_$(1)/$(subst /,_,$(subst ../,,$(2))).o

define port_test_source
$(call test_obj,$(1),$(2)): $(2) $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $$(dir $$@)
	$(CC) $(CFLAGS) $(TESTFLAGS_$(1)) -Dmain=port_main -x c -c -o $$@ $$<
endef

define port_test
$(TESTOUT)/$(1).elf: $(OBJ)/portrun_$(1).o $(foreach f,$(TEST_$(1)),$(call test_obj,$(1),$(f))) $(WORK)/lib$(PORT).a $(SDK_LINKED)
	@mkdir -p $(TESTOUT)
	$(CC) $(USE_SDK) -o $$@ $$(filter-out $(SDK_LINKED),$$^) $(TESTLIBS_$(1)) -lm
$(foreach f,$(TEST_$(1)),$(eval $(call port_test_source,$(1),$(f))))
endef
$(foreach t,$(PORT_TESTS),$(eval $(call port_test,$(t))))

$(TESTOUT)/%$(comma)e1f: $(TESTOUT)/%.elf
	$(STRIP) -o $@ $<

-include $(shell find $(OBJ) -name '*.d' 2>/dev/null)

clean:
	rm -rf $(WORK)
