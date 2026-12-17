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
# The MIDI module's host test: its packing (c.midicore).

HOSTCC ?= cc
WORK   := work

.PHONY: all clean

all: $(WORK)/miditest
	./$(WORK)/miditest

$(WORK)/miditest: miditest.c ../c/midicore ../h/midicore
	@mkdir -p $(WORK)/inc
	ln -sf ../../../h/midicore $(WORK)/inc/midicore.h
	$(HOSTCC) -std=c11 -O1 -Wall -Wextra -Werror -I$(WORK)/inc -include $(WORK)/inc/midicore.h -o $@ miditest.c -x c ../c/midicore

clean:
	rm -rf $(WORK)
