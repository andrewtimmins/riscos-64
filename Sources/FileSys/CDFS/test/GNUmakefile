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
# The CDFS reader on the host (c.host), against images made by xorriso,
# genisoimage and mkudffs (cdfstest).  The host's own C compiler, with the
# address and undefined behaviour sanitisers.
#
#   gmake          build work/cdfsread
#   gmake test     make the images and compare (needs xorriso and
#                  genisoimage; mkudffs's images are in fixtures, as
#                  filling one needs the host's own UDF driver)
#   gmake clean

HOSTCC   ?= cc
WORK     := work
INC      := $(WORK)/inc
SOURCES  := ../c/volume ../c/iso ../c/udf ../c/riscos c/host ../../../Lib/KernelLib/c/fsnames
CFLAGS   := -std=c11 -D_DEFAULT_SOURCE -DFSNAMES_HOST -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
            -fno-sanitize-recover=all -I$(INC)

.PHONY: all test clean

all: $(WORK)/cdfsread

$(INC)/.made: ../h/cdfs h/kernel ../../../Lib/KernelLib/h/vfs ../../../Lib/KernelLib/h/fsnames
	@mkdir -p $(INC)
	ln -sf ../../../h/cdfs $(INC)/cdfs.h
	ln -sf ../../h/kernel $(INC)/kernel.h
	ln -sf ../../../../../Lib/KernelLib/h/vfs $(INC)/vfs.h
	ln -sf ../../../../../Lib/KernelLib/h/fsnames $(INC)/fsnames.h
	@touch $@

$(WORK)/cdfsread: $(SOURCES) ../h/cdfs $(INC)/.made
	$(HOSTCC) $(CFLAGS) -x c $(SOURCES) -o $@

test: $(WORK)/cdfsread
	python3 -I cdfstest $(WORK)

clean:
	rm -rf $(WORK)
