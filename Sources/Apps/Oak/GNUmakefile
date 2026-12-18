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
# !Oak, the assistant (Doc.Plans.AI 7): Tools.mkdiscapps puts it in $.Apps.
#
#   gmake          work/OakApp (static ELF), work/Sprites,ff9 and
#                  work/Sprites11,ff9 (the theme's "oak" tile, mktile)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK := work
AI   := ../../Desktop/AI
PAPER := ../../SystemRes/DesktopBoot/Themes/mkpaper

.PHONY: all clean

all: $(WORK)/OakApp $(WORK)/Sprites,ff9 $(WORK)/Templates

$(WORK)/inc/aiswi.h: $(AI)/h/aiswi
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/OakApp: c/main $(WORK)/inc/aiswi.h $(SDK_LIBS)
	$(CC) $(SDK_FLAGS) -O2 -std=gnu11 -Wall -Wextra -Werror -I$(WORK)/inc -o $@ -x c c/main

$(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 &: mktile $(PAPER)
	@mkdir -p $(WORK)
	python3 -I mktile oak '!oak' $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9

$(WORK)/Templates: mktemplates
	@mkdir -p $(WORK)
	python3 -I mktemplates $@

clean:
	rm -rf $(WORK)
