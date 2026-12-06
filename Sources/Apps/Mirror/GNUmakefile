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
# !Mirror, an Android phone's screen in a window (Doc.Plans.PhoneLink 8):
# a native static program on the SDK (c.main, c.scrcpy, c.decode), its
# Classic sprites (mkapp); scrcpy's server, unchanged, with its licence
# (Resources).  Carried in the ADB module's ResourceFS as Apps.!Mirror
# (HWSupport.ADB GNUmakefile).
#
#   gmake          work/MirrorApp,e1f, work/Sprites,ff9
#   gmake test     the ADB host and scrcpy client on this computer (test/)

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
WORK     := work
OBJ      := $(WORK)/o
CFG      := ../../SystemRes/DesktopBoot/Configure
SOURCES  := main scrcpy decode pipeline connect qrcode rate
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/uikit.o

.PHONY: all headers test clean
.SECONDARY:

all: $(WORK)/MirrorApp,e1f $(WORK)/Sprites,ff9

headers:
	$(call link_headers,$(WORK)/inc)
	@ln -sf $(abspath $(CFG)/h/uipage) $(WORK)/inc/uipage.h

$(OBJ)/%.o: c/% h/scrcpy h/decode h/pipeline h/connect h/qrcode h/rate $(CFG)/h/uipage $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -I../../Lib/CLib/riscos64/h -x c -c -o $@ $<

# The Connect window's rows and cards: Configure's c.uikit (h.uipage), as
# Desktop.Printers and Desktop.RemoteDesktop take it.
$(OBJ)/uikit.o: $(CFG)/c/uikit $(CFG)/h/uipage $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/MirrorApp: $(OBJECTS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS)

$(WORK)/MirrorApp,e1f: $(WORK)/MirrorApp
	$(CROSS)strip -o $@ $<

$(WORK)/Sprites,ff9: mkapp ../../Networking/PhoneLink/App/mkapp
	@mkdir -p $(WORK)
	@python3 mkapp $@

test:
	$(MAKE) -C test test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf work
