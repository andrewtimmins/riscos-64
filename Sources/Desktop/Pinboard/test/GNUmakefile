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
# The Pinboard's host test: the weather card's plain C (c.weather,
# c.wxcard) against Open-Meteo's replies captured in files/, its words in
# each state, its drawing kept inside the card, and that drawing put in
# work/shots/weather-*.png by cardrender (Python 3 and PIL), in Paper
# light and dark and Classic, to be looked at.
#
#   gmake                     build and run
#   gmake SHOTS=<directory>   the PNG files copied there too

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes -Iwork/inc -D_DEFAULT_SOURCE -fsanitize=address,undefined

all: work/weathertest work/systest work/panelstest
	@mkdir -p work/shots
	./work/panelstest
	./work/weathertest
	./work/systest
	python3 -I cardrender work/shots
	python3 -I cardrender work/shots sys
ifneq ($(SHOTS),)
	@mkdir -p $(SHOTS)
	cp work/shots/weather-*.png work/shots/sys-*.png $(SHOTS)/
endif

work/inc/weather.h: ../h/weather
	@mkdir -p work/inc
	cp $< $@

work/inc/wxcard.h: ../h/wxcard
	@mkdir -p work/inc
	cp $< $@

work/weathertest: weathertest.c ../c/weather ../c/wxcard work/inc/weather.h work/inc/wxcard.h
	$(CC) $(CFLAGS) -o $@ weathertest.c -x c ../c/weather -x c ../c/wxcard

work/inc/syscards.h: ../h/syscards
	@mkdir -p work/inc
	cp $< $@

# The Battery, System and Network widgets (c.syscards).
work/systest: systest.c ../c/syscards work/inc/syscards.h work/inc/wxcard.h work/inc/weather.h
	$(CC) $(CFLAGS) -o $@ systest.c -x c ../c/syscards -lm

# The panels' plain C: the placement and Panels files (c.panelfile), the
# declared lists' checker and layout (c.paneldecl), the registry
# (c.panelreg), with KernelLib's property lists (c.fsx).
KLIB := ../../../Lib/KernelLib
PANEL_HEADERS := work/inc/panelfile.h work/inc/paneldecl.h work/inc/panelreg.h work/inc/pinpanels.h work/inc/fsx.h

work/inc/%.h: ../h/%
	@mkdir -p work/inc
	cp $< $@

work/inc/pinpanels.h: $(KLIB)/h/pinpanels
	@mkdir -p work/inc
	cp $< $@

work/inc/fsx.h: $(KLIB)/h/fsx
	@mkdir -p work/inc
	cp $< $@

work/panelstest: panelstest.c ../c/panelfile ../c/paneldecl ../c/panelreg $(KLIB)/c/fsx $(PANEL_HEADERS)
	$(CC) $(CFLAGS) -o $@ panelstest.c -x c ../c/panelfile -x c ../c/paneldecl -x c ../c/panelreg -x c $(KLIB)/c/fsx

clean:
	rm -rf work

.PHONY: all clean
