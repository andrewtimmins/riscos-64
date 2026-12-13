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
# V3D: the kernel side of Linux's vc4 driver for the VideoCore IV's 3D
# block, a module, built as any module is (cmhg, the C library, GNU ld
# with Tools.mk.module/ld, then modlink).  The files that are Linux's
# (MIT-licensed: vc4_validate, vc4_validate_shaders, vc4_render_cl,
# vc4_gem, vc4_irq) are built with the warnings their style gives
# switched off for them alone, as VCHIQ's vc04_services is.
#
#   gmake          build work/V3D
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module riscos vc4_bo vc4_v3d selftest qpu test2d shaders2d engine testengine drm timing \
            v7enc v7mem v7hw v7drm v7module v7eng v7engine v7rnd
LINUX    := vc4_validate vc4_validate_shaders vc4_render_cl vc4_gem vc4_irq
OBJECTS  := $(OBJ)/V3DHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES) $(LINUX)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc
LINUX_CFLAGS := -Wno-shadow -Wno-sign-compare -Wno-unused-parameter -Wno-missing-field-initializers

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/V3D

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/V3DHdr.s $(OBJ)/V3DHdr.h &: cmhg/V3DHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/V3DHdr.s -d $(OBJ)/V3DHdr.h cmhg/V3DHdr

$(OBJ)/V3DHdr.o: $(OBJ)/V3DHdr.s
	$(AS) -o $@ $<

$(addprefix $(OBJ)/,$(addsuffix .o,$(LINUX))): $(OBJ)/%.o: c/% $(OBJ)/V3DHdr.h | libraries headers
	$(CC) $(CFLAGS) $(LINUX_CFLAGS) -x c -c -o $@ $<

$(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))): $(OBJ)/%.o: c/% $(OBJ)/V3DHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/V3D.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/V3D: $(WORK)/V3D.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
