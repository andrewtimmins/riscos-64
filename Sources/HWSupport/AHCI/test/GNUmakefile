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
# The host test of the AHCI driver core (c.ahci) against a simulated HBA.
# gmake runs it.

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc -pthread -D_DEFAULT_SOURCE

all: work/ahcitest
	./work/ahcitest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(abspath ../h/ahci) work/inc/ahci.h

work/ahcitest: ahcitest.c ../c/ahci ../h/ahci | work/inc
	$(CC) $(CFLAGS) -o $@ ahcitest.c -x c ../c/ahci -x none

clean:
	rm -rf work
