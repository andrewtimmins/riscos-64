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
# The Wimp's drag host test (dragtest.c): a solid title-bar drag of a
# task's window, every open done by the Wimp's own c.window, built for
# this computer.  c.window makes no SWI calls (host/swis.h is empty) and
# what else it calls is stubbed (stubs.c).
#
# icontexttest.c: the copies of icons' text (c.icontext), 29/11/2026.
#
# cornertest.c: the adjust-size icon without scroll bars (WF2_ADJUSTCORNER)
# against the same c.window.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc -Ihost -D_DEFAULT_SOURCE

all: work/dragtest work/cornertest work/icontexttest
	./work/dragtest
	./work/cornertest
	./work/icontexttest

work/inc:
	@mkdir -p work/inc
	@for h in wimp buffers planes effects surface; do ln -sf "$$(cd ../.. && pwd)/h/$$h" work/inc/$$h.h; done
	@ln -sf "$$(cd ../../../../Lib/KernelLib && pwd)/h/kernel" work/inc/kernel.h

# c.window as the module has it, its own warnings not this test's.
work/window.o: ../../c/window ../../h/wimp | work/inc
	$(CC) -std=c11 -O1 -g -w -Iwork/inc -Ihost -c -x c ../../c/window -o $@

work/dragtest: dragtest.c stubs.c work/window.o | work/inc
	$(CC) $(CFLAGS) -o $@ dragtest.c stubs.c work/window.o

work/cornertest: cornertest.c stubs.c work/window.o | work/inc
	$(CC) $(CFLAGS) -o $@ cornertest.c stubs.c work/window.o

# icontexttest.c: how much of an icon's text the Wimp copies (c.icontext),
# under AddressSanitizer so a copy too short for its typing shows.
work/icontexttest: icontexttest.c ../../c/icontext ../../h/wimp | work/inc
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ icontexttest.c -x c ../../c/icontext

clean:
	rm -rf work
