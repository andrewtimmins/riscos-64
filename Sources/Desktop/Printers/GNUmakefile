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
# !Printers: the print queue's desktop face (Doc.Plans.Printing 1), on
# Configure's c.plugin and the Network page's c.uikit and c.uipage.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK := work
OBJ  := $(WORK)/o
APP  := $(WORK)/!Printers
CFG  := ../../SystemRes/DesktopBoot/Configure
KLIB := ../../Lib/KernelLib
OBJS := $(OBJ)/printers.o $(OBJ)/qlayout.o $(OBJ)/plugin.o $(OBJ)/uikit.o $(OBJ)/uipage.o
HEADERS := $(WORK)/inc/plugin.h $(WORK)/inc/uipage.h $(WORK)/inc/qpage.h $(WORK)/inc/printspool.h

.PHONY: all clean
all: $(APP)/!RunImage,e1f $(APP)/Templates,fec $(APP)/Messages,fff $(APP)/!Run,feb \
     $(APP)/!Boot,feb $(APP)/!Help,fff $(APP)/!Sprites,ff9

$(WORK)/inc/plugin.h: $(CFG)/h/plugin
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/uipage.h: $(CFG)/h/uipage
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/qpage.h: h/qpage
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/printspool.h: $(KLIB)/h/printspool
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(HEADERS) $(SDK_LIBC)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/plugin.o: $(CFG)/c/plugin $(HEADERS) $(SDK_LIBC)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/uikit.o: $(CFG)/c/uikit $(HEADERS) $(SDK_LIBC)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/uipage.o: $(CFG)/c/uipage $(HEADERS) $(SDK_LIBC)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/Printers.elf: $(OBJS) $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJS)

$(APP)/!RunImage,e1f: $(WORK)/Printers.elf
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<
$(APP)/Templates,fec: mkres ../../../Tools/mk/wimpgrid.py
	@mkdir -p $(APP)
	python3 -I mkres $@
$(APP)/!Sprites,ff9: mksprite
	@mkdir -p $(APP)
	python3 mksprite $@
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

clean:
	rm -rf $(WORK)
