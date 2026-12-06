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
# Wimp, the Window Manager: a module, built as any module is (cmhg, the
# C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/Wimp
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES := wimp config task closedown message errors errorbox screenlock window open iconstate buffers paint icontext redraw pages input caret keys menu sprites template region tools border textop command filter tiling planes measure watchdog displays surface surfacev effects motion desks theme frame aa panel switch
OBJECTS  := $(OBJ)/WimpHdr.o $(OBJ)/resources.s.o \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Wimp

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/WimpHdr.s $(OBJ)/WimpHdr.h &: cmhg/WimpHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/WimpHdr.s -d $(OBJ)/WimpHdr.h cmhg/WimpHdr

$(OBJ)/WimpHdr.o: $(OBJ)/WimpHdr.s
	$(AS) -o $@ $<

# The compositor's NEON rows alone are built without -mgeneral-regs-only,
# and called only inside an OS_SIMD claim (Doc.Plans.KernelSIMD, 4).
$(OBJ)/surfacev.o: CFLAGS := $(filter-out -mgeneral-regs-only -mstrict-align,$(CFLAGS))

$(OBJ)/%.o: c/% $(OBJ)/WimpHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := Wimp
RES_FILES :=
# The WIMPSymbol font, where 5.30's Wimp registers it (s.Wimp08:2551-2556,
# RegisterWIMPSymbolFont): Resources:$.Fonts, beside the ROM fonts.
RES_EXTRA := Resources/UK/Sprites,ff9 Resources.Wimp.Sprites \
             Resources/UK/Tools,ff9 Resources.Wimp.Tools \
             Resources/UK/Templates,fec Resources.Wimp.Templates \
             Resources/UK/Messages Resources.Wimp.Messages \
             Resources/UK/Fonts/WIMPSymbol/Encoding Fonts.WIMPSymbol.Encoding \
             Resources/UK/Fonts/WIMPSymbol/f240x120,ff6 Fonts.WIMPSymbol.f240x120 \
             Resources/UK/Fonts/WIMPSymbol/IntMetrics,ff6 Fonts.WIMPSymbol.IntMetrics \
             Resources/UK/Fonts/WIMPSymbol/Outlines,ff6 Fonts.WIMPSymbol.Outlines
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/Wimp.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Wimp: $(WORK)/Wimp.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
