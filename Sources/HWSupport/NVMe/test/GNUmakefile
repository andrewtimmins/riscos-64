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
# The host test of NVMe driver core (c.nvme) against a simulated controller.
# gmake runs it.

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc

all: work/nvmetest
	./work/nvmetest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(abspath ../h/nvme) work/inc/nvme.h

work/nvmetest: nvmetest.c ../c/nvme ../h/nvme | work/inc
	$(CC) $(CFLAGS) -o $@ nvmetest.c -x c ../c/nvme -x none

clean:
	rm -rf work
