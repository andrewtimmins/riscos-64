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
# !Web, the native browser: a Wimp front end (c.main) in front of Ladybird's
# engine (the hub and its helpers, built in the Ladybird tree, which it
# starts with --headless=riscos; LibWebView RiscOSBridgeWebView).  Its
# pictures are mkres's, which Ports.apps.mkappsunix also gives the WebKit
# !Web in place of Adwaita's icon.
#
#   gmake          work/!Web: !RunImage, !Run, !Boot, !Help, sprites
#   gmake preview  work/preview.png, every picture at 1:1 and 2x
#   gmake clean
#   SDK=<dir>      another SDK than Sources.Lib.CLib's (a specs file and riscos64/)

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk
ifdef SDK
SDK_FLAGS  := -B$(SDK)/ -specs=riscos64.specs
SDK_LIBS   :=
endif

WORK   := work
APP    := $(WORK)/!Web
THEMES := ../../SystemRes/DesktopBoot/Themes/mkicons

.PHONY: all preview clean
.SECONDARY:

all: $(APP)/Messages,fff $(APP)/Templates,fec $(APP)/!RunImage,e1f $(APP)/!Run,feb $(APP)/!Boot,feb $(APP)/!Help,fff $(WORK)/res/.made
	@mkdir -p $(APP)
	cp $(WORK)/res/*,ff9 $(APP)/

$(WORK)/o/main.o: c/main c/menus c/bars c/engine c/save c/find c/scroll c/lists c/choices c/help $(SDK_LIBS)
	@mkdir -p $(WORK)/o $(WORK)/inc
	@ln -sf $(abspath ../../Lib/KernelLib/h/filerbar) $(WORK)/inc/filerbar.h
	$(CC) $(SDK_FLAGS) -I$(WORK)/inc -std=gnu11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -D_GNU_SOURCE -x c -c -o $@ $<

$(WORK)/Web: $(WORK)/o/main.o $(SDK_LIBS)
	$(CC) $(SDK_FLAGS) -o $@ $(WORK)/o/main.o

$(APP)/!RunImage,e1f: $(WORK)/Web
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

$(APP)/Templates,fec: mktemplates
	@mkdir -p $(APP)
	python3 -I mktemplates $@

$(APP)/%: Resources/%
	@mkdir -p $(APP)
	cp $< $@

$(APP)/Messages,fff: Resources/Messages
	@mkdir -p $(APP)
	cp $< $@

$(APP)/!Help,fff: Resources/!Help
	@mkdir -p $(APP)
	cp $< $@

$(WORK)/res/.made: mkres $(THEMES)
	python3 -I mkres $(WORK)/res
	@touch $@

preview: mkres $(THEMES)
	python3 -I mkres $(WORK)/res $(WORK)/preview.png

clean:
	rm -rf $(WORK)
