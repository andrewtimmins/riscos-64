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
# !Debug, the source-level debugger (ReadMe): a static ELF on the SDK's C
# library and Lib.DebugLib (no !Unix).
#
#   gmake    work/!Debug

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
WORK     := work
OBJ      := $(WORK)/o
APP      := $(WORK)/!Debug
DEBUGLIB := ../../Lib/DebugLib
SOURCES  := main draw source panes
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))
PINC     := $(WORK)/pinc

.PHONY: all debuglib clean
.SECONDARY:

all: $(APP)/!RunImage,e1f $(APP)/Templates,fec $(APP)/!Sprites,ff9 $(APP)/!Sprites11,ff9 \
     $(WORK)/resources

debuglib:
	@$(MAKE) -s -C $(DEBUGLIB)

$(DEBUGLIB)/$(WORK)/libdebug.a: | debuglib ;

$(PINC)/.done: h/debug | debuglib
	@mkdir -p $(PINC)
	@ln -sf $(abspath h/debug) $(PINC)/debug.h
	@ln -sf $(abspath $(DEBUGLIB)/h/debuglib) $(PINC)/debuglib.h
	@touch $@

$(OBJ)/%.o: c/% h/debug $(DEBUGLIB)/h/debuglib $(PINC)/.done $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(PINC) -x c -c -o $@ $<

$(WORK)/DebugApp: $(OBJECTS) $(DEBUGLIB)/$(WORK)/libdebug.a $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS) $(DEBUGLIB)/$(WORK)/libdebug.a

$(APP)/!RunImage,e1f: $(WORK)/DebugApp
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

$(APP)/Templates,fec $(APP)/!Sprites,ff9 $(APP)/!Sprites11,ff9 &: mkapp $(TOOLS)/mk/wimpgrid.py \
                                   ../../SystemRes/DesktopBoot/Configure/mkicons
	@mkdir -p $(APP)
	@python3 mkapp $(APP)/Templates,fec $(APP)/!Sprites,ff9 $(APP)/!Sprites11,ff9 > /dev/null

$(WORK)/resources: $(wildcard Resources/*) $(wildcard Resources/Fonts/*)
	@mkdir -p $(APP)/Fonts
	cp Resources/!* Resources/Messages $(APP)/
	cp Resources/Fonts/* $(APP)/Fonts/
	@touch $@

clean:
	rm -rf $(WORK)

-include $(wildcard $(OBJ)/*.d)
