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
# DNSSD (Doc.Plans.DNSSD): the machine's one Multicast DNS responder and
# querier, DNS-SD's registration, browsing and resolving, and .local
# names for the Resolver.  "gmake test" builds c.wire and c.core on this
# computer and runs them against a simulated link (test/GNUmakefile).

include ../../../Tools/mk/aarch64.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
# -Wframe-larger-than: commands and SWIs run on the caller's kernel stack
# (32 KB): no big frames.
SOURCES   := module net core wire selftest
OBJECTS   := $(OBJ)/DNSSDHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
             $(OBJ)/resources.s.o

CFLAGS    := $(PRIVILEGED_CFLAGS) -Wframe-larger-than=4096 -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
.SECONDARY:

all: $(WORK)/DNSSD

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/DNSSDHdr.s $(OBJ)/DNSSDHdr.h &: cmhg/DNSSDHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DNSSDHdr.s -d $(OBJ)/DNSSDHdr.h cmhg/DNSSDHdr

$(OBJ)/DNSSDHdr.o: $(OBJ)/DNSSDHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/DNSSDHdr.h h/dnssdmod h/core $(KERNELLIB)/h/dnssd | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := DNSSD
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/DNSSD.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/DNSSD: $(WORK)/DNSSD.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
