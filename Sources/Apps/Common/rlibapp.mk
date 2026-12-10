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
# What an application in RISC_OSLib's C (Draw, Paint: Doc.SDK 16.7) shares:
# the SDK, RISC_OSLib's headers and library (Sources.Lib.RISC_OSLib), the
# Global and Interface headers (Common.h, from mkglobal), and the rules.
# The including GNUmakefile sets COMPONENT (Draw), SOURCES (the files in c,
# by name) and, optionally, EXTRA_CFLAGS, then includes this.
#
#   gmake          work/!<COMPONENT>: the application, ready for $.Apps
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK     := work
OBJ      := $(WORK)/o
APP      := $(WORK)/!$(COMPONENT)
LOCALE   ?= UK
STD      ?= gnu89
ROL      := ../../Lib/RISC_OSLib
COMMON   := ../Common
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))
HDRS     := $(wildcard h/*)
# Files an application may or may not have (Edit has no Sprites, but !Sprites22).
SPR      := Sprites,ff9
SPR22    := !Sprites22,ff9
OPT_FILES := $(if $(wildcard Resources/$(LOCALE)/$(SPR) Resources/$(SPR)),$(APP)/$(SPR)) \
             $(if $(wildcard Resources/$(SPR22)),$(APP)/$(SPR22))

# RISC_OSLib's own dialect (its ReadMe: gnu89, the old style's warnings off),
# its allocator (what the Wimp reads through a 32-bit word lies below 4 GB).
RCFLAGS  := -B$(SDK_DIR)/ -specs=riscos64.specs -MMD -MP -std=$(STD) -O2 -g -fno-strict-aliasing \
            -fno-builtin -D_GNU_SOURCE -include appspace.h \
            -Dmalloc=appspace_malloc -Dcalloc=appspace_calloc \
            -Drealloc=appspace_realloc -Dfree=appspace_free \
            -Wall -Wno-unused -Wno-comment -Wno-parentheses -Wno-pointer-sign -Wno-switch \
            -Wno-unknown-pragmas -Wno-misleading-indentation -Wno-format-overflow \
            -Wno-int-conversion -Wno-incompatible-pointer-types \
            -I$(WORK)/inc -I$(ROL)/work/inc $(EXTRA_CFLAGS)

.PHONY: all app headers clean
.SECONDARY:

all app: $(APP)/!RunImage,e1f $(APP)/Templates,fec $(APP)/Messages,fff $(APP)/!Help,fff \
         $(APP)/!Run,feb $(APP)/!Boot,feb $(APP)/!Sprites,ff9 $(OPT_FILES) $(EXTRA_FILES)

$(ROL)/work/libriscoslib.a: | $(SDK_LIBS)
	$(MAKE) -s -C $(ROL)

headers: $(WORK)/inc/.stamp
$(WORK)/inc/.stamp: $(HDRS) $(wildcard $(COMMON)/h/*/*)
	@mkdir -p $(WORK)/inc
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(COMMON))
	@touch $@

$(OBJ)/%.o: c/% $(WORK)/inc/.stamp $(ROL)/work/libriscoslib.a $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(RCFLAGS) -x c -c -o $@ $<

$(WORK)/$(COMPONENT): $(OBJECTS) $(ROL)/work/libriscoslib.a $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS) $(ROL)/work/libriscoslib.a -lm

$(APP)/!RunImage,e1f: $(WORK)/$(COMPONENT)
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

$(APP)/Templates,fec: Resources/$(LOCALE)/Templates,fec
	@mkdir -p $(APP); cp $< $@
$(APP)/Messages,fff: Resources/$(LOCALE)/Messages
	@mkdir -p $(APP); cp $< $@
$(APP)/!Help,fff: Resources/$(LOCALE)/!Help
	@mkdir -p $(APP); cp $< $@
$(APP)/!Run,feb: Resources/$(LOCALE)/!Run,feb
	@mkdir -p $(APP); cp $< $@
$(APP)/!Boot,feb: Resources/!Boot,feb
	@mkdir -p $(APP); cp $< $@
$(APP)/!Sprites,ff9: $(firstword $(wildcard Resources/!Sprites,ff9 Resources/$(LOCALE)/!Sprites,ff9))
	@mkdir -p $(APP); cp $< $@
$(APP)/!Sprites22,ff9: Resources/!Sprites22,ff9
	@mkdir -p $(APP); cp $< $@
$(APP)/Sprites,ff9: $(firstword $(wildcard Resources/$(LOCALE)/Sprites,ff9 Resources/Sprites,ff9))
	@mkdir -p $(APP); cp $< $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf work
