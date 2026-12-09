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
# The RiscOS-64 host tools.  GNU make 4 or later ("gmake" on the Mac) and
# any C99 compiler; set HOSTCC to choose one (default cc).
#
#   gmake          build every tool into work/bin
#   gmake test     build, then run the tools' own tests
#   gmake clean

include mk/base.mk

HOSTCC   ?= cc
CFLAGS   := -std=c99 -pedantic -Wall -Wextra -Werror -Wshadow \
            -Wstrict-prototypes -Wmissing-prototypes -O2 -g

WORK     := work
BIN      := $(WORK)/bin
INC      := $(WORK)/inc
TOOLS    := cmhg swigen resgen modlink romlink asmport portcheck dde

# What the tools that read ELF share (shared/): files and failure, byte
# order, ELF.  cmhg reads only text and needs none of it.
SHARED   := $(wildcard shared/c/*)
SHAREDH  := $(wildcard shared/h/*)
ELFTOOLS := modlink romlink

.PHONY: all headers test clean
all: $(addprefix $(BIN)/,$(TOOLS))

headers:
	$(call link_headers,$(INC),shared)

# Each tool is one source file, <tool>/c/<tool>.  cmhg, swigen, resgen and
# asmport read only text and files, and need nothing shared.
$(BIN)/cmhg: cmhg/c/cmhg | $(BIN)
	$(HOSTCC) $(CFLAGS) -x c -o $@ $<

$(BIN)/swigen: swigen/c/swigen | $(BIN)
	$(HOSTCC) $(CFLAGS) -x c -o $@ $<

$(BIN)/resgen: resgen/c/resgen | $(BIN)
	$(HOSTCC) $(CFLAGS) -x c -o $@ $<

$(BIN)/asmport: asmport/c/asmport | $(BIN)
	$(HOSTCC) $(CFLAGS) -x c -o $@ $<

$(BIN)/portcheck: portcheck/c/portcheck | $(BIN)
	$(HOSTCC) $(CFLAGS) -x c -o $@ $<

$(BIN)/dde: dde/c/dde | $(BIN)
	$(HOSTCC) $(CFLAGS) -x c -o $@ $<

.SECONDEXPANSION:
$(addprefix $(BIN)/,$(ELFTOOLS)): $(BIN)/%: $$*/c/$$* $(SHARED) $(SHAREDH) | $(BIN) headers
	$(HOSTCC) $(CFLAGS) -I$(INC) -x c -o $@ $< $(SHARED)

$(BIN):
	mkdir -p $@

test: all
	$(MAKE) -C test

clean:
	rm -rf $(WORK)
	$(MAKE) -C test clean
