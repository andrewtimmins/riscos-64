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
# The NTFS reader on the host (c.host), against images made by mkntfs and
# ntfs-3g's tools and checked by theirs (ntfstest).  The host's own C
# compiler, with the address and undefined behaviour sanitisers.
#
#   gmake          build work/ntfsread
#   gmake test     make the images and compare (needs mkntfs, ntfscp,
#                  ntfsls, ntfscat, ntfsinfo; no root)
#   gmake clean

HOSTCC   ?= cc
WORK     := work
INC      := $(WORK)/inc
SOURCES  := ../c/volume ../c/stream ../c/lznt1 ../c/index ../c/name ../c/riscos c/host \
            ../../../Lib/KernelLib/c/fsnames
CFLAGS   := -std=c11 -D_DEFAULT_SOURCE -DFSNAMES_HOST -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
            -fno-sanitize-recover=all -I$(INC)

.PHONY: all test clean

all: $(WORK)/ntfsread

$(INC)/.made: ../h/ntfs ../h/riscos h/kernel ../../../Lib/KernelLib/h/vfs ../../../Lib/KernelLib/h/fsnames
	@mkdir -p $(INC)
	ln -sf ../../../h/ntfs $(INC)/ntfs.h
	ln -sf ../../../h/riscos $(INC)/riscos.h
	ln -sf ../../h/kernel $(INC)/kernel.h
	ln -sf ../../../../../Lib/KernelLib/h/vfs $(INC)/vfs.h
	ln -sf ../../../../../Lib/KernelLib/h/fsnames $(INC)/fsnames.h
	@touch $@

$(WORK)/ntfsread: $(SOURCES) ../h/ntfs ../h/riscos $(INC)/.made
	$(HOSTCC) $(CFLAGS) -x c $(SOURCES) -o $@

test: $(WORK)/ntfsread
	python3 -I ntfstest $(WORK)

clean:
	rm -rf $(WORK)
