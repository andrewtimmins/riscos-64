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
# CPUEngine: the CPU's 2D engine (c.module, c.exec, c.rows)
# and its NEON and SVE2 rows (c.rowsneon, c.rowssve), built as any
# module is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then
# modlink).
#
#   gmake          build work/CPUEngine
#   gmake test     the rows' and bands' host tests (test.cpuetest)
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module exec rows rowsneon rowssve
OBJECTS  := $(OBJ)/CPUEngineHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/CPUEngine

headers:
	
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/CPUEngineHdr.s $(OBJ)/CPUEngineHdr.h &: cmhg/CPUEngineHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/CPUEngineHdr.s -d $(OBJ)/CPUEngineHdr.h cmhg/CPUEngineHdr

$(OBJ)/CPUEngineHdr.o: $(OBJ)/CPUEngineHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/cpueng $(OBJ)/CPUEngineHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The vector rows only are built to use the FP/SIMD unit (Tools.mk
# aarch64.mk, SIMD_CFLAGS), and called only inside a claim; SVE2's for any
# vector length, run only where OS_SIMD 4 says every CPU may.
VCFLAGS := $(SIMD_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc
$(OBJ)/rowsneon.o: c/rowsneon h/cpueng | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(VCFLAGS) -x c -c -o $@ $<
$(OBJ)/rowssve.o: c/rowssve h/cpueng | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(VCFLAGS) -march=armv8-a+sve2 -x c -c -o $@ $<

$(WORK)/CPUEngine.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/CPUEngine: $(WORK)/CPUEngine.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
