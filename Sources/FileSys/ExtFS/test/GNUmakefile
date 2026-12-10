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
# The ExtFS driver on the host (c.host), against images made by mke2fs and
# changed by debugfs and checked by e2fsck (extfstest).  The host's own C
# compiler, with the address and undefined behaviour sanitisers.
#
#   gmake          build work/extfs
#   gmake test     make the images and compare (needs mke2fs, debugfs,
#                  e2fsck; no root)
#   gmake clean

HOSTCC   ?= cc
WORK     := work
INC      := $(WORK)/inc
SOURCES  := $(addprefix ../c/,crc volume journal alloc inode map file dir xattr riscos mkfs) c/host
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
            -fno-sanitize-recover=all -I$(INC)

.PHONY: all test clean

all: $(WORK)/extfs

$(INC)/.made: ../h/ext ../h/riscos h/kernel ../../../Lib/KernelLib/h/vfs
	@mkdir -p $(INC)
	ln -sf ../../../h/ext $(INC)/ext.h
	ln -sf ../../../h/riscos $(INC)/riscos.h
	ln -sf ../../h/kernel $(INC)/kernel.h
	ln -sf ../../../../../Lib/KernelLib/h/vfs $(INC)/vfs.h
	@touch $@

$(WORK)/extfs: $(SOURCES) ../h/ext ../h/riscos $(INC)/.made
	$(HOSTCC) $(CFLAGS) -x c $(SOURCES) -o $@

test: $(WORK)/extfs
	python3 -I extfstest $(WORK)

clean:
	rm -rf $(WORK)
