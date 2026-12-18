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
# InternationalKeyboard's host tests: c.layout and c.compose on this
# computer.  layouttest checks dead keys, Caps Lock, Ctrl and AltGr;
# checklayouts.py every layout file against its source (5.30's layouts
# where RISC_OS_530 has them, xkeyboard-config's symbols in xkb).

# The 32-bit tree's IntKey (RISCOS32, default RiscOS beside this tree).
RISC_OS_530 ?= $(or $(RISCOS32),$(abspath ../../../../..)/RiscOS)/Sources/Internat/IntKey
WORK := work

.PHONY: all clean
all: $(WORK)/layouttest
	$(WORK)/layouttest ../Resources/UK/Layouts
	python3 -I checklayouts.py $(WORK)/layouttest ../Resources/UK/Layouts $(RISC_OS_530) xkb

$(WORK)/layouttest: layouttest.c ../c/layout ../c/compose ../h/layout
	@mkdir -p $(WORK)/inc
	cp ../h/layout $(WORK)/inc/layout.h
	cc -std=c11 -Wall -Wextra -Werror -O1 -I$(WORK)/inc -o $@ layouttest.c -x c ../c/layout ../c/compose

clean:
	rm -rf $(WORK)
