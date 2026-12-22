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
# !Mail, the native email client, version 0 (Doc.Plans.Mail): a native
# static program on the SDK (c.main, the task; c.imap, the connection;
# c.mime, a message made text), its Templates and sprites (mkapp), the
# list Configure's c.plugin/c.uikit/c.uipage compiled in as !CrashRep's
# is.
#
#   gmake          work/!Mail, the whole application
#   gmake test     c.mime on this computer, over test.mockimap's messages
#   gmake mock     test.mockimap on port 1143 (plain text, no TLS)
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS   := ../../../Tools
WORK    := work
OBJ     := $(WORK)/o
APP     := $(WORK)/!Mail
CFG     := ../../SystemRes/DesktopBoot/Configure
SOURCES := main imap mime ical caldav calnet calview calevent
CFG_SOURCES := plugin uikit uipage
OBJECTS := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES) $(CFG_SOURCES)))
HEADERS := $(OBJ)/inc/imap.h $(OBJ)/inc/mime.h $(OBJ)/inc/ical.h $(OBJ)/inc/caldav.h $(OBJ)/inc/calnet.h \
           $(OBJ)/inc/calview.h $(OBJ)/inc/calevent.h $(OBJ)/inc/plugin.h $(OBJ)/inc/uipage.h

# gmake CALTEST=1: c.calevent's test hook (Mail$CalTest; never in the default build)
CALTEST_DEFS := $(if $(CALTEST),-DCALEVENT_TEST)

.PHONY: all clean test mock caltest calmock
.SECONDARY:

all: $(APP)/ToolSprites,ff9 $(APP)/!RunImage,e1f $(APP)/Templates,fec $(APP)/!Sprites,ff9 $(APP)/!Sprites11,ff9 $(APP)/Messages,fff \
     $(APP)/!Run,feb $(APP)/!Boot,feb $(APP)/!Help,fff $(WORK)/calfetch,e1f

$(OBJ)/inc/%.h: h/%
	@mkdir -p $(OBJ)/inc
	cp $< $@
$(OBJ)/inc/plugin.h: $(CFG)/h/plugin
	@mkdir -p $(OBJ)/inc
	cp $< $@
$(OBJ)/inc/uipage.h: $(CFG)/h/uipage
	@mkdir -p $(OBJ)/inc
	cp $< $@

$(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))): $(OBJ)/%.o: c/% $(HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) $(CALTEST_DEFS) -Wall -Wextra -Werror -I$(OBJ)/inc -x c -c -o $@ $<

$(addprefix $(OBJ)/,$(addsuffix .o,$(CFG_SOURCES))): $(OBJ)/%.o: $(CFG)/c/% $(HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/inc -x c -c -o $@ $<

# test.calfetch: c.caldav over c.calnet from the command line (QEMU, with
# test.mockcaldav on the host: calfetch http://10.0.2.2:18443/ test secret 2026-12)
$(OBJ)/calfetch.o: test/calfetch.c $(HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(OBJ)/inc -x c -c -o $@ $<
$(WORK)/calfetch,e1f: $(OBJ)/calfetch.o $(OBJ)/ical.o $(OBJ)/caldav.o $(OBJ)/calnet.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(filter %.o,$^)

$(WORK)/Mail: $(OBJECTS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS)

$(APP)/!RunImage,e1f: $(WORK)/Mail
	@mkdir -p $(APP)
	$(CROSS)strip -o $@ $<

$(APP)/Templates,fec $(APP)/!Sprites,ff9 $(APP)/!Sprites11,ff9 &: mkapp $(TOOLS)/mk/wimpgrid.py $(CFG)/mkicons
	@mkdir -p $(APP)
	@python3 mkapp $(APP)/Templates,fec $(APP)/!Sprites,ff9 $(APP)/!Sprites11,ff9 > /dev/null

# The toolbar's pictures (Bin.mktoolbar), merged into the Wimp's pool.
$(APP)/ToolSprites,ff9: Bin/mktoolbar
	@mkdir -p $(APP)
	python3 Bin/mktoolbar $@ > /dev/null

$(APP)/Messages,fff: Resources/Messages
	@mkdir -p $(APP)
	cp $< $@
$(APP)/!Help,fff: Resources/!Help
	@mkdir -p $(APP)
	cp '$<' '$@'
$(APP)/!Run,feb: Resources/!Run,feb
	@mkdir -p $(APP)
	cp '$<' '$@'
$(APP)/!Boot,feb: Resources/!Boot,feb
	@mkdir -p $(APP)
	cp '$<' '$@'

# c.mime on this computer: each of the mock server's messages made text,
# in UTF-8 and in Latin-1.
HOSTCC ?= cc
test: $(WORK)/host/mimetest
	python3 test/mockimap.py --dump $(WORK)/host/msgs
	$(WORK)/host/mimetest $(WORK)/host/msgs/m1 $(WORK)/host/msgs/m2 $(WORK)/host/msgs/m3 $(WORK)/host/msgs/m4
	$(WORK)/host/mimetest -latin1 $(WORK)/host/msgs/m2 $(WORK)/host/msgs/m3 > /dev/null
	@echo "Mail: mime test ran"

$(WORK)/host/mimetest: c/mime h/mime test/mimetest.c
	@mkdir -p $(WORK)/host/inc
	cp h/mime $(WORK)/host/inc/mime.h
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wshadow -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/mime -x c test/mimetest.c -o $@

mock:
	python3 test/mockimap.py 1143

# c.ical and c.caldav on this computer (c.caldav against test.mockcaldav).
caltest: $(WORK)/host/icaltest $(WORK)/host/caldavtest
	$(WORK)/host/icaltest test/ics
	python3 test/mockcaldav.py 18443 test/ics & pid=$$!; sleep 1; $(WORK)/host/caldavtest 18443; r=$$?; kill $$pid; exit $$r

$(WORK)/host/icaltest: c/ical h/ical test/icaltest.c
	@mkdir -p $(WORK)/host/inc
	cp h/ical $(WORK)/host/inc/ical.h
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/ical -x c test/icaltest.c -o $@
$(WORK)/host/caldavtest: c/ical c/caldav h/ical h/caldav test/caldavtest.c
	@mkdir -p $(WORK)/host/inc
	cp h/ical $(WORK)/host/inc/ical.h
	cp h/caldav $(WORK)/host/inc/caldav.h
	$(HOSTCC) -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/host/inc \
	          -x c c/ical -x c c/caldav -x c test/caldavtest.c -o $@

calmock:
	python3 test/mockcaldav.py 18443 test/ics

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
