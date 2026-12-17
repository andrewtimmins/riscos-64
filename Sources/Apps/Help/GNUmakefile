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
# !Help, interactive help: 5.30's (Acorn's Help2) in C on the Wimp, with
# Oak's "Explain this".  Tools.mkdiscapps puts it in $.Apps.
#
#   gmake          work/!Help, the application
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK    := work
OBJ     := $(WORK)/o
APP     := $(WORK)/!Help
AI      := ../../Desktop/AI
SOURCES := main help common
OBJECTS := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

.PHONY: all clean
.SECONDARY:

all: $(APP)/!RunImage,e1f $(APP)/Templates,fec $(APP)/Messages,fff $(APP)/!Help,fff \
     $(APP)/!Run,feb $(APP)/!Boot,feb $(APP)/!Sprites,ff9 $(APP)/!Sprites22,ff9

$(WORK)/inc/aiswi.h: $(AI)/h/aiswi
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/%.h: h/%
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(WORK)/inc/aiswi.h $(WORK)/inc/defines.h $(WORK)/inc/help.h $(WORK)/inc/common.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wno-shadow -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/HelpApp: $(OBJECTS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS)

$(APP)/!RunImage,e1f: $(WORK)/HelpApp
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

$(APP)/Templates,fec: mkapp ../../../Tools/mk/wimpgrid.py
	@mkdir -p $(APP)
	python3 -I mkapp $@

$(APP)/Messages,fff: Resources/Messages
	@mkdir -p $(APP)
	cp $< $@
$(APP)/!Help,fff: Resources/!Help
	@mkdir -p $(APP)
	cp $< $@
$(APP)/%: Resources/%
	@mkdir -p $(APP)
	cp $< $@

clean:
	rm -rf $(WORK)
