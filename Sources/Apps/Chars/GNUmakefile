# Copyright 2015 Castle Technology Ltd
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
# !Chars, the character finder: RISC OS Open's Sources.Apps.Chars (a BBC
# BASIC program) rewritten in C as a native static program on the SDK
# (c.chars), with the original's Templates, Messages and !Help.
#
#   gmake          work/!Chars: the application, ready for $.Apps
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK    := work
OBJ     := $(WORK)/o
APPDIR  := $(WORK)/!Chars
LOCALE  ?= UK

.PHONY: all app clean
.SECONDARY:

all app: $(APPDIR)/!RunImage,e1f $(APPDIR)/Templates,fec $(APPDIR)/Messages,fff \
         $(APPDIR)/!Help,fff $(APPDIR)/!Run,feb

$(OBJ)/chars.o: c/chars $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -x c -c -o $@ $<

$(WORK)/Chars: $(OBJ)/chars.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $<

$(APPDIR)/!RunImage,e1f: $(WORK)/Chars
	@mkdir -p $(APPDIR)
	$(CROSS)strip -o $@ $<

$(APPDIR)/Templates,fec: Resources/$(LOCALE)/Templates,fec
	@mkdir -p $(APPDIR)
	cp $< $@
$(APPDIR)/Messages,fff: Resources/$(LOCALE)/Messages
	@mkdir -p $(APPDIR)
	cp $< $@
$(APPDIR)/!Help,fff: Resources/$(LOCALE)/!Help
	@mkdir -p $(APPDIR)
	cp $< $@
$(APPDIR)/!Run,feb: Resources/$(LOCALE)/!Run,feb
	@mkdir -p $(APPDIR)
	cp $< $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf work
