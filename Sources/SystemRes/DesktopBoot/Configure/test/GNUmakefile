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
# The Screen page's host test: c.screenfiles, the text of the PreDesk
# configure file (Choices:Boot.PreDesk.Configure.Monitor) and of
# Choices:Boot.Tasks.ScrnSetup, built for this computer.  It holds the
# 21/11/2026 fault: Set with the monitor type Auto wrote an empty Monitor
# file (the next boot came up in mode 28) and dropped the screen saver.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc -D_DEFAULT_SOURCE

all: work/screentest
	./work/screentest

work/inc/screenfiles.h: ../h/screenfiles
	@mkdir -p work/inc
	cp $< $@

work/screentest: screentest.c ../c/screenfiles work/inc/screenfiles.h
	$(CC) $(CFLAGS) -o $@ screentest.c -x c ../c/screenfiles

clean:
	rm -rf work
