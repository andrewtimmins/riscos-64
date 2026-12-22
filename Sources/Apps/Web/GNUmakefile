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
# !Web, the native browser (Ladybird's engine; Doc.Plans to follow).  For
# now its pictures only: the application and file type sprites and the
# toolbar's (mkres), which Ports.apps.mkappsunix also gives the WebKit
# !Web in place of Adwaita's icon.
#
#   gmake          work/res: !Sprites*, !SpritesP*, ToolSprites*
#   gmake preview  work/preview.png, every picture at 1:1 and 2x
#   gmake clean

WORK := work
THEMES := ../../SystemRes/DesktopBoot/Themes/mkicons

.PHONY: all preview clean

all: $(WORK)/res/.made

$(WORK)/res/.made: mkres $(THEMES)
	python3 -I mkres $(WORK)/res
	@touch $@

preview: mkres $(THEMES)
	python3 -I mkres $(WORK)/res $(WORK)/preview.png

clean:
	rm -rf $(WORK)
