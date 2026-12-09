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
# TaskWindow's host test (Doc.Plans.TaskWindow, 6): c.vt (the ANSI and
# RISC OS terminals) fed what bash, ls --color, less and nano send, and
# c.config (the choices and the rule of which task windows use them),
# built for this computer.  The checks are c.selftest's, which the
# machine runs too (*TaskWindow -selftest, from the kernel's *SelfTest).
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc -D_DEFAULT_SOURCE -DTASKWINDOW_HOST

all: work/vttest
	./work/vttest

work/inc:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done

work/vttest: vttest.c ../c/vt ../c/config ../c/selftest ../h/vt ../h/taskwindow | work/inc
	$(CC) $(CFLAGS) -o $@ vttest.c -x c ../c/vt -x c ../c/config -x c ../c/tabbar -x c ../c/selftest

clean:
	rm -rf work
