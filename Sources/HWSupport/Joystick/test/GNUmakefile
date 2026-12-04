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
# The Joystick module's host test: the report readers and evdev, with the
# host's compiler (no controller needed).

HOSTCC ?= cc
WORK   := work
INC    := $(WORK)/inc

# evtest, a native program for the machine (on the SDK's CLib): what
# /dev/input/event0 answers and the events it gives (*JoystickFake makes
# a pad to try it on with no hardware).
include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

.PHONY: all clean evtest

all: $(WORK)/joytest
	$(WORK)/joytest

$(WORK)/joytest: joytest.c ../c/gamepad ../c/evdev ../c/selftest ../h/gamepad ../h/evdev ../h/selftest
	@mkdir -p $(INC)
	@for h in gamepad evdev selftest; do ln -sf "$$(cd ../h && pwd)/$$h" $(INC)/$$h.h; done
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror -Wshadow -fsanitize=address,undefined -I$(INC) \
	    joytest.c -x c ../c/gamepad ../c/evdev ../c/selftest -o $@

evtest: $(WORK)/evtest,ff8

$(WORK)/evtest,ff8: evtest.c $(SDK_LIBC)
	@mkdir -p $(WORK)
	$(CC) $(SDK_CFLAGS) -o $(WORK)/evtest.elf evtest.c
	$(CROSS)strip -o $@ $(WORK)/evtest.elf

clean:
	rm -rf $(WORK)
