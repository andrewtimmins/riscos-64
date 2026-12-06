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
# !Remote, the remote desktop client (Doc.Plans.RemoteDesktop): work/!Remote,
# for the card's Apps (Tools.pi.mkimage.list), its files typed by ,xxx
# endings.  On the SDK (Tools.mk.sdk.mk) and the native Configure pages'
# c.plugin, as !Network is; VNCServer's c.des and Lib.zlib's inflate
# compiled in.  "gmake test": test.rfbtest on this computer.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK := work
OBJ  := $(WORK)/o
APP  := $(WORK)/!Remote
CFG  := ../../SystemRes/DesktopBoot/Configure
VNC  := ../../Networking/VNCServer
ZLIB := ../../Lib/zlib/upstream
ZSRC := adler32 crc32 inflate inffast inftrees zutil
OBJS := $(OBJ)/remote.o $(OBJ)/rfb.o $(OBJ)/zrle.o $(OBJ)/net.o $(OBJ)/plugin.o $(OBJ)/des.o \
        $(addprefix $(OBJ)/z_,$(addsuffix .o,$(ZSRC)))
HEADERS := $(WORK)/inc/plugin.h $(WORK)/inc/uipage.h $(WORK)/inc/rfb.h $(WORK)/inc/net.h $(WORK)/inc/vnc.h

.PHONY: all clean test
all: $(APP)/!RunImage,e1f $(APP)/Templates,fec $(APP)/Messages,fff $(APP)/!Run,feb \
     $(APP)/!Boot,feb $(APP)/!Help,fff $(APP)/!Sprites,ff9

$(WORK)/inc/plugin.h: $(CFG)/h/plugin
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/uipage.h: $(CFG)/h/uipage
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/rfb.h: h/rfb
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/net.h: h/net
	@mkdir -p $(WORK)/inc
	cp $< $@
# VNCServer's c.des includes its module's header for its own prototypes;
# here they are h.rfb's.
$(WORK)/inc/vnc.h:
	@mkdir -p $(WORK)/inc
	printf '#include "rfb.h"\n' > $@

$(OBJ)/%.o: c/% $(HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(ZLIB) -x c -c -o $@ $<
$(OBJ)/plugin.o: $(CFG)/c/plugin $(HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/des.o: $(VNC)/c/des $(HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/z_%.o: $(ZLIB)/%.c $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_FLAGS) -O2 -DHAVE_UNISTD_H -DHAVE_STDARG_H -I$(ZLIB) -c -o $@ $<

$(WORK)/Remote.elf: $(OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJS)

$(APP)/!RunImage,e1f: $(WORK)/Remote.elf
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<
$(APP)/Templates,fec: mkres ../../../Tools/mk/wimpgrid.py
	@mkdir -p $(APP)
	python3 -I mkres $@
$(APP)/Messages,fff: Messages
	@mkdir -p $(APP)
	cp $< $@
$(APP)/!Run,feb: !Run,feb
	@mkdir -p $(APP)
	cp '$<' '$@'
$(APP)/!Boot,feb: !Boot,feb
	@mkdir -p $(APP)
	cp '$<' '$@'
$(APP)/!Help,fff: !Help,fff
	@mkdir -p $(APP)
	cp '$<' '$@'
# The application's picture is the Wimp pool's own "display" (no new
# sprites, Andy 25/11/2026), copied as "!remote", as mknetwork does.
$(APP)/!Sprites,ff9: ../Wimp/Resources/UK/Sprites,ff9
	@mkdir -p $(APP)
	python3 -I mksprite '$<' '$@' display '!remote'

test:
	$(MAKE) -C test

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
