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
# The native boot programs (ReadMe): work/Utils/<Name>,e1f, for
# !Boot.RO800Hook.Utils (Tools.mkboot puts them there).

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

WORK     := work
OBJ      := $(WORK)/o
PROGRAMS := BootVars:bootvars SetChoices:setchoices HOn:hon HOff:hoff SysPaths:syspaths \
            FontChange:fontchange Scrap:scrap IconChange:iconchange ClrMonitor:clrmonitor ThemeDefs:themedefs
NAMES    := $(foreach p,$(PROGRAMS),$(firstword $(subst :, ,$(p))))

.PHONY: all clean
.SECONDARY:

all: $(foreach n,$(NAMES),$(WORK)/Utils/$(n),e1f)

# h/common as the compiler looks for it, common.h.
$(WORK)/inc/common.h: h/common
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(WORK)/inc/common.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

# setchoices also does what c.retireapps says.
EXTRA_setchoices := $(OBJ)/retireapps.o $(OBJ)/repairchoices.o

define program
$(WORK)/$(1).elf: $(OBJ)/$(2).o $(OBJ)/common.o $(EXTRA_$(2)) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $$@ $(OBJ)/$(2).o $(OBJ)/common.o $(EXTRA_$(2))

$(WORK)/Utils/$(1),e1f: $(WORK)/$(1).elf
	@mkdir -p $(WORK)/Utils
	$(CROSS)strip -o $$@ $$<
endef
$(foreach p,$(PROGRAMS),$(eval $(call program,$(firstword $(subst :, ,$(p))),$(lastword $(subst :, ,$(p))))))

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
