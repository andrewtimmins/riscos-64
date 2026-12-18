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
# Host tests of !Scan and the SANE port (Doc.Plans.Scanners 4):
#   scantest  c.scanimg on SANE's test backend
#   usbtest   sanei_usb's RiscOS-64 method on a fake USB module
# SANE is built for the host from the port's own release and patch, with
# only the test and net backends, in work/sane (a few minutes, once).
# Needs the host's libpng and libjpeg (and their headers).

RECIPE  := ../../../../Ports/recipes/sane-backends
include ../../../../Tools/mk/home.mk
CACHE   ?= $(PORTS_CACHE)
RELEASE := sane-backends-1.4.0
WORK    := work
SANE    := $(abspath $(WORK)/sane/$(RELEASE))
INST    := $(abspath $(WORK)/inst)
CFLAGS  := -O1 -g -Wall -Wno-unused-result

.PHONY: all test clean

all test: $(WORK)/scantest $(WORK)/usbtest
	cd $(WORK) && SANE_CONFIG_DIR=$(INST)/etc/sane.d ./scantest
	cd $(WORK) && ./usbtest

$(INST)/lib/libsane.a: $(RECIPE)/patches/1-riscos64-usb.patch $(RECIPE)/files/sanei_usb_riscos.c
	rm -rf $(WORK)/sane && mkdir -p $(WORK)/sane
	tar xzf $(CACHE)/$(RELEASE).tar.gz -C $(WORK)/sane
	patch -s -d $(SANE) -p1 < $(RECIPE)/patches/1-riscos64-usb.patch
	cp $(RECIPE)/files/sanei_usb_riscos.c $(SANE)/sanei/
	cd $(SANE) && BACKENDS="test net" ./configure -q --prefix=$(INST) --enable-static --disable-shared \
	  --disable-dynamic --without-usb --without-avahi --without-snmp --without-libcurl \
	  --without-poppler-glib --disable-nls --without-gphoto2 --without-v4l --without-usb-record-replay > /dev/null
	$(MAKE) -s -C $(SANE) > /dev/null 2>&1 && $(MAKE) -s -C $(SANE) install > /dev/null 2>&1

$(WORK)/scantest: scantest.c ../c/scanimg ../h/scanimg $(INST)/lib/libsane.a
	@mkdir -p $(WORK)/inc && cp ../h/scanimg $(WORK)/inc/scanimg.h
	$(CC) $(CFLAGS) -I$(WORK)/inc -I$(INST)/include -o $@ scantest.c -x c ../c/scanimg -x none \
	  $(INST)/lib/libsane.a -lpng -ljpeg -lm -lpthread

# sanei_usb.c again, with the RiscOS-64 method and this file's fake SWI.
$(WORK)/usbtest: usbtest.c $(INST)/lib/libsane.a
	$(CC) $(CFLAGS) -I$(SANE)/include -DSANEI_USB_RISCOS64 -DRISCOS_USB_SWI -c \
	  -o $(WORK)/sanei_usb_riscos.o $(SANE)/sanei/sanei_usb.c
	$(CC) $(CFLAGS) -I$(SANE)/include -o $@ usbtest.c $(WORK)/sanei_usb_riscos.o \
	  $(INST)/lib/libsane.a -lm -lpthread

clean:
	rm -rf $(WORK)
