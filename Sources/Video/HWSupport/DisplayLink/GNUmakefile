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
# DisplayLink, the USB 2 DisplayLink display driver: a module, built as any
# module is (cmhg, KernelLib, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/DisplayLink
#   gmake test     the encoder's checks on the host (no adapter needed)
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../../Lib/KernelLib
USB      := ../../../HWSupport/USB
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module dlproto dldecode dltest
OBJECTS  := $(OBJ)/DisplayLinkHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/DisplayLink

# Our own headers, and the USB module's (h.usbclient and what it includes).
headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(USB))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/DisplayLinkHdr.s $(OBJ)/DisplayLinkHdr.h &: cmhg/DisplayLinkHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/DisplayLinkHdr.s -d $(OBJ)/DisplayLinkHdr.h cmhg/DisplayLinkHdr

$(OBJ)/DisplayLinkHdr.o: $(OBJ)/DisplayLinkHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/DisplayLinkHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/DisplayLink.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/DisplayLink: $(WORK)/DisplayLink.elf | tools
	$(BIN)/modlink -o $@ $<

# The host test: the protocol files with the host's compiler and C library.
HOSTCC   ?= cc
HOSTINC  := $(WORK)/hostinc

test:
	@mkdir -p $(HOSTINC)
	@for h in dlproto dldecode dltest; do ln -sf "$$(pwd)/h/$$h" $(HOSTINC)/$$h.h; done
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror -Wshadow -I$(HOSTINC) -x c c/dlproto c/dldecode \
	      c/dltest test/c/hosttest -o $(WORK)/hosttest
	$(WORK)/hosttest

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
