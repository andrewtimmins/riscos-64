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
# !Mirror's host test: the ADB host (HWSupport.ADB c.adb, c.adbkey) and
# the scrcpy client (c.scrcpy) built on this computer with mbedTLS.
# "make test" runs the encodings and the key; test/live (Doc.Plans.
# PhoneLink 9) runs "mirrortest live" against an emulator's adbd and
# decodes what came back with GStreamer to look at.

HOSTCC  ?= cc
WORK    := work
ADB     := ../../../HWSupport/ADB
MBED    := ../../../Lib/mbedTLS/upstream
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -O1 -g -Wall -Wextra -Wno-unused-parameter \
           -I$(WORK)/inc -I$(MBED)/include $(EXTRA)
CORE    := $(ADB)/c/adb $(ADB)/c/adbkey $(ADB)/c/adbtls $(ADB)/c/adbpair $(ADB)/c/spake2 $(ADB)/c/adbmdns ../c/scrcpy ../c/rate
MBED_SRC := $(wildcard $(MBED)/library/*.c)
MBED_OBJ := $(patsubst $(MBED)/library/%.c,$(WORK)/mbed/%.o,$(MBED_SRC))

.PHONY: all test shots clean

all: $(WORK)/mirrortest $(WORK)/qrtest $(WORK)/connflow $(WORK)/phonestest

# qrcheck: c.qrcode module for module against python3-qrcode at every
# mask, and read back by libzbar (Debian's libzbar0).
test: $(WORK)/mirrortest $(WORK)/qrtest $(WORK)/connflow $(WORK)/phonestest
	./$(WORK)/mirrortest unit
	python3 -I qrcheck $(WORK)/qrtest
	./$(WORK)/connflow
	./$(WORK)/phonestest

$(WORK)/qrtest: c/qrtest.c ../c/qrcode ../h/qrcode | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -o $@ c/qrtest.c -x c ../c/qrcode

# The Connect window drawn on this computer (c.connect's layout, Configure's
# c.uikit and uk_cards): work/shots/connect-{qr,other}-{classic,light,dark}.png.
CFG := ../../../SystemRes/DesktopBoot/Configure
$(WORK)/connshots: c/connshots.c ../c/connect ../h/connect ../c/qrcode ../h/qrcode $(CFG)/c/uikit $(CFG)/h/uipage | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -DCONNECT_HOST -o $@ c/connshots.c -x c ../c/connect -x c ../c/qrcode -x c $(CFG)/c/uikit

# connflow: c.connect's way to the phone with its SWIs answered here (a
# pretend ADB module and Wimp): which window, when, which page, what it
# says, for each way a start can go.
SDKINC := ../../../Lib/CLib/work/sdk/riscos64/include
$(WORK)/connflow: c/connflow.c ../c/connect ../h/connect ../c/qrcode ../h/qrcode $(CFG)/c/uikit $(CFG)/h/uipage stub/osthread.h | $(WORK)/inc/.made
	@mkdir -p $(WORK)/sdkinc
	for h in kernel swis swinums swinums_os; do ln -sf $(abspath $(SDKINC))/$$h.h $(WORK)/sdkinc/$$h.h; done
	$(HOSTCC) $(CFLAGS) -pthread -Istub -I$(WORK)/sdkinc -o $@ c/connflow.c -x c ../c/qrcode -x c $(CFG)/c/uikit

# phonestest: the ADB module's phones remembered (c.adbfind), OS_File
# answered from a directory here: what a connect writes is what is read
# after a reboot.
$(WORK)/phonestest: c/phonestest.c $(ADB)/c/adbfind $(ADB)/c/adbmdns $(ADB)/h/adbmod $(ADB)/h/adbmdns | $(WORK)/inc/.made
	@mkdir -p $(WORK)/sdkinc
	for h in kernel swis swinums swinums_os; do ln -sf $(abspath $(SDKINC))/$$h.h $(WORK)/sdkinc/$$h.h; done
	ln -sf $(abspath $(ADB)/h/adbmod) $(WORK)/sdkinc/adbmod.h
	$(HOSTCC) $(CFLAGS) -I$(WORK)/sdkinc -o $@ c/phonestest.c -x c $(ADB)/c/adbmdns

shots: $(WORK)/connshots
	@mkdir -p $(WORK)/shots
	./$(WORK)/connshots $(WORK)/shots
	python3 -I connrender $(WORK)/shots ../../../SystemRes/DesktopBoot/Themes $(WORK)/shots

$(WORK)/inc/.made: GNUmakefile
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath $(ADB)/h/adb) $(WORK)/inc/adb.h
	ln -sf $(abspath $(ADB)/h/adbkey) $(WORK)/inc/adbkey.h
	ln -sf $(abspath $(ADB)/h/adbtls) $(WORK)/inc/adbtls.h
	ln -sf $(abspath $(ADB)/h/adbpair) $(WORK)/inc/adbpair.h
	ln -sf $(abspath $(ADB)/h/spake2) $(WORK)/inc/spake2.h
	ln -sf $(abspath $(ADB)/h/adbmdns) $(WORK)/inc/adbmdns.h
	ln -sf $(abspath ../h/scrcpy) $(WORK)/inc/scrcpy.h
	ln -sf $(abspath ../h/rate) $(WORK)/inc/rate.h
	ln -sf $(abspath ../h/qrcode) $(WORK)/inc/qrcode.h
	ln -sf $(abspath ../h/connect) $(WORK)/inc/connect.h
	ln -sf $(abspath ../../../SystemRes/DesktopBoot/Configure/h/uipage) $(WORK)/inc/uipage.h
	touch $@

$(WORK)/mbed/%.o: $(MBED)/library/%.c
	@mkdir -p $(WORK)/mbed
	@$(HOSTCC) -O2 -I$(MBED)/include -I$(MBED)/library -c -o $@ $<

$(WORK)/libmbed.a: $(MBED_OBJ)
	rm -f $@
	ar rcs $@ $^

$(WORK)/mirrortest: c/mirrortest.c $(CORE) $(ADB)/h/adb $(ADB)/h/adbkey $(ADB)/h/adbtls $(ADB)/h/adbpair $(ADB)/h/spake2 $(ADB)/h/adbmdns ../h/scrcpy ../h/rate $(WORK)/libmbed.a | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -o $@ c/mirrortest.c $(foreach s,$(CORE),-x c $(s)) -x none $(WORK)/libmbed.a

clean:
	rm -rf $(WORK)
