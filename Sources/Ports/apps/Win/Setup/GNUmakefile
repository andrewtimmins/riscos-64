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
# !Win.Setup: the first-run window (c.winsetup, Doc.Plans.WindowsSubsystem
# 8.3), on the Configure pages' c.plugin, and bin/rostool (types the
# ",xxx" names winapps writes) and bin/wintheme (the desktop's look in a
# Wine prefix's registry: c.wintheme, c.winpaper, Doc.Plans.WindowsSubsystem
# 7.12): work/Setup/, work/rostool and work/wintheme, which mkwin copies
# into !Win.

include ../../../../../Tools/mk/aarch64.mk
include ../../../../../Tools/mk/sdk.mk

WORK := work
OBJ  := $(WORK)/o
CFG  := ../../../../SystemRes/DesktopBoot/Configure

.PHONY: all clean
all: $(WORK)/Setup/winsetup $(WORK)/Setup/Templates $(WORK)/Setup/Messages $(WORK)/rostool $(WORK)/wintheme

$(WORK)/inc/plugin.h: $(CFG)/h/plugin
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/uipage.h: $(CFG)/h/uipage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/winsetup.o: c/winsetup $(WORK)/inc/plugin.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(OBJ)/plugin.o: $(CFG)/c/plugin $(WORK)/inc/plugin.h $(WORK)/inc/uipage.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/inc/winpaper.h: h/winpaper
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/winereg.h: $(CFG)/h/winereg
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/wintheme.o: c/wintheme $(WORK)/inc/winpaper.h $(WORK)/inc/winereg.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(OBJ)/winpaper.o: c/winpaper $(WORK)/inc/winpaper.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(OBJ)/winereg.o: $(CFG)/c/winereg $(WORK)/inc/winereg.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/wintheme: $(OBJ)/wintheme.o $(OBJ)/winpaper.o $(OBJ)/winereg.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@.elf $(OBJ)/wintheme.o $(OBJ)/winpaper.o $(OBJ)/winereg.o
	$(CROSS)strip -o $@ $@.elf
	rm -f $@.elf

$(OBJ)/rostool.o: ../../AppStore/rostool.c $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -x c -c -o $@ $<

$(WORK)/Setup/winsetup: $(OBJ)/winsetup.o $(OBJ)/plugin.o $(SDK_LIBS)
	@mkdir -p $(WORK)/Setup
	$(CC) $(SDK_LDFLAGS) -o $@.elf $(OBJ)/winsetup.o $(OBJ)/plugin.o
	$(CROSS)strip -o $@ $@.elf
	rm -f $@.elf

$(WORK)/rostool: $(OBJ)/rostool.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@.elf $(OBJ)/rostool.o
	$(CROSS)strip -o $@ $@.elf
	rm -f $@.elf

$(WORK)/Setup/Templates: mkres ../../../../../Tools/mk/wimpgrid.py
	@mkdir -p $(WORK)/Setup
	python3 -I mkres $@

$(WORK)/Setup/Messages: Messages
	@mkdir -p $(WORK)/Setup
	cp $< $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
