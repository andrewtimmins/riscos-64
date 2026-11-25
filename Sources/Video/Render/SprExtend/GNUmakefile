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
# SprExtend, colours between what a program means and what a screen
# shows: a module, built as any module is (cmhg, the C library, GNU ld
# with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/SprExtend
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := sprextend area plot image inflate png jpeg jpegv
OBJECTS  := $(OBJ)/SprExtendHdr.o $(OBJ)/vector.s.o \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/SprExtend

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/SprExtendHdr.s $(OBJ)/SprExtendHdr.h &: cmhg/SprExtendHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/SprExtendHdr.s -d $(OBJ)/SprExtendHdr.h cmhg/SprExtendHdr

$(OBJ)/SprExtendHdr.o: $(OBJ)/SprExtendHdr.s
	$(AS) -o $@ $<

# The NEON parts of the JPEG decoder alone are built without
# -mgeneral-regs-only, and called only inside an OS_SIMD claim
# (Doc.Plans.KernelSIMD, 4).
$(OBJ)/jpegv.o: CFLAGS := $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS))

$(OBJ)/%.o: c/% $(OBJ)/SprExtendHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.s.o: s/% | libraries headers
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(WORK)/SprExtend.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/SprExtend: $(WORK)/SprExtend.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
