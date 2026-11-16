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
# VCHIQ, the VideoCore's message queues: a module, built as any module is
# (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink).
# vc04_services is RISC OS 5.30's copy of Linux's, built as 5.30 builds
# it (__riscos, USE_VCHIQ_ARM, __VCCOREVER__), with the warnings its
# style gives switched off for it alone.
#
#   gmake          build work/VCHIQ
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
VC04     := vc04_services/interface
SOURCES  := module riscos swis
CORE     := vchiq_core vchiq_shim vchiq_util vchiq_kern_lib
OBJECTS  := $(OBJ)/VCHIQHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES) $(CORE)))

DEFINES  := -D__riscos -DUSE_VCHIQ_ARM -D__VCCOREVER__=0x04000000
CFLAGS   := $(PRIVILEGED_CFLAGS) $(DEFINES) -I$(OBJ) -I$(WORK)/inc -I$(WORK)/inc/interface/vchiq_arm \
            -I$(KERNELLIB)/$(WORK)/inc
CORE_CFLAGS := -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VCHIQ

# h/x as work/inc/x.h, and vc04_services' headers as
# work/inc/interface/<dir>/<name>.h, which is how they include each other.
headers:
	$(call link_headers,$(WORK)/inc)
	@for h in $$(find $(VC04) -path '*/h/*' -type f); do \
	   d=$$(dirname $$(dirname $$h)); \
	   d=$${d#vc04_services/}; \
	   mkdir -p $(WORK)/inc/$$d; \
	   ln -sf $$(pwd)/$$h $(WORK)/inc/$$d/$$(basename $$h).h; \
	 done

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VCHIQHdr.s $(OBJ)/VCHIQHdr.h &: cmhg/VCHIQHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VCHIQHdr.s -d $(OBJ)/VCHIQHdr.h cmhg/VCHIQHdr

$(OBJ)/VCHIQHdr.o: $(OBJ)/VCHIQHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/VCHIQHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.o: $(VC04)/vchiq_arm/c/% $(OBJ)/VCHIQHdr.h | libraries headers
	$(CC) $(CFLAGS) $(CORE_CFLAGS) -x c -c -o $@ $<

$(WORK)/VCHIQ.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VCHIQ: $(WORK)/VCHIQ.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
