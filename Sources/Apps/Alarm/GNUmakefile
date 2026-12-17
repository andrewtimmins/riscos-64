# Copyright 1996 Acorn Computers Ltd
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
# !Alarm, the clock and alarm system: RISC OS Open's Sources.Apps.Alarm
# (BBC BASIC with an assembler browser) rewritten in C as a native static
# program on the SDK, with the original's Templates, Messages, !Help,
# !Boot and empty Alarms file.
#
#   gmake          work/!Alarm: the application, ready for !Boot.RO800Hook.Apps
#   gmake test     the host tests (the alarm file against 5.30's, recurrence)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK    := work
OBJ     := $(WORK)/o
APPDIR  := $(WORK)/!Alarm
LOCALE  ?= UK
SOURCES := main alarms clock dialogues records utils
OBJECTS := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))
VERSION := $(shell sed -n 's/.*Module_MajorVersion  *"\(.*\)"/\1/p' VersionNum)
VDATE   := $(shell sed -n 's/.*Module_ApplicationDate  *"\(.*\)"/\1/p' VersionNum)
# 5.30's own Alarms file test (Apps.Alarm Test.Alarms, 903 alarms) and the disc's empty one
ORIG    ?= ../../../../RiscOS/Sources/Apps/Alarm/Test/Alarms,ae9

.PHONY: all app test clean
.SECONDARY:

all app: $(APPDIR)/!RunImage,e1f $(APPDIR)/Templates,fec $(APPDIR)/Messages,fff \
         $(APPDIR)/!Help,fff $(APPDIR)/!Run,feb $(APPDIR)/!Boot,feb $(APPDIR)/Alarms,ae9 \
         $(WORK)/AlarmMsg,e1f

# AlarmMsg: sends Message_AlarmSet; the Oak tools Alarm.Set and Alarm.Cancel run it
$(WORK)/AlarmMsg,e1f: $(OBJ)/alarmmsg.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $(WORK)/AlarmMsg $<
	$(CROSS)strip -o $@ $(WORK)/AlarmMsg

$(WORK)/inc/alarm.h: h/alarm
	@mkdir -p $(WORK)/inc
	ln -sf ../../h/alarm $@

$(OBJ)/%.o: c/% $(WORK)/inc/alarm.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -Wno-shadow -x c -c -o $@ $<

$(WORK)/Alarm: $(OBJECTS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS) -lm

$(APPDIR)/!RunImage,e1f: $(WORK)/Alarm
	@mkdir -p $(APPDIR)
	$(CROSS)strip -o $@ $<

$(APPDIR)/Templates,fec: Resources/$(LOCALE)/Templates,fec
	@mkdir -p $(APPDIR)
	cp $< $@
$(APPDIR)/Messages,fff: Resources/$(LOCALE)/Messages VersionNum
	@mkdir -p $(APPDIR)
	sed 's/^_Version:.*/_Version:$(VERSION) ($(VDATE))/' $< > $@
$(APPDIR)/!Help,fff: Resources/$(LOCALE)/!Help
	@mkdir -p $(APPDIR)
	cp $< $@
$(APPDIR)/%: Resources/%
	@mkdir -p $(APPDIR)
	cp $< $@

test: $(WORK)/alarmtest
	$(WORK)/alarmtest $(ORIG) Resources/Alarms,ae9

$(WORK)/alarmtest: c/records test/alarmtest.c $(WORK)/inc/alarm.h
	gcc -std=c11 -O1 -Wall -Wextra -Werror -DALARM_HOST_TEST -I$(WORK)/inc -o $@ -x c c/records -x c test/alarmtest.c

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf work
