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
# The UFSFS driver on the host (c.host), against images made by makefs (the
# NetBSD tool, package makefs) and checked by ufschk, a UFS checker written
# for this test.  The host's own C compiler, with the address and undefined
# behaviour sanitisers.
#
#   gmake          build work/ufsfs
#   gmake test     make the images and compare (needs makefs: apt-get
#                  download makefs and unpack it; UFS_MAKEFS=path)
#   gmake clean

HOSTCC   ?= cc
WORK     := work
INC      := $(WORK)/inc
SOURCES  := $(addprefix ../c/,crc volume inode alloc map file dir xattr riscos mkfs check) c/host
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
            -fno-sanitize-recover=all -I$(INC)

.PHONY: all test clean

all: $(WORK)/ufsfs $(WORK)/partsub

$(INC)/.made: ../h/ufs ../h/riscos h/kernel ../../../Lib/KernelLib/h/vfs
	@mkdir -p $(INC)
	ln -sf ../../../h/ufs $(INC)/ufs.h
	ln -sf ../../../h/riscos $(INC)/riscos.h
	ln -sf ../../h/kernel $(INC)/kernel.h
	ln -sf ../../../../../Lib/KernelLib/h/vfs $(INC)/vfs.h
	@touch $@

$(WORK)/ufsfs: $(SOURCES) ../h/ufs ../h/riscos $(INC)/.made
	$(HOSTCC) $(CFLAGS) -x c $(SOURCES) -o $@

$(WORK)/partsub: c/partsub_host ../../../Kernel/c/partsub ../../../Kernel/h/partsub $(INC)/.made
	ln -sf ../../../../../Kernel/h/partsub $(INC)/partsub.h
	$(HOSTCC) $(CFLAGS) -x c c/partsub_host ../../../Kernel/c/partsub -o $@

test: $(WORK)/ufsfs $(WORK)/partsub
	python3 -I ufsfstest $(WORK)

clean:
	rm -rf $(WORK)
