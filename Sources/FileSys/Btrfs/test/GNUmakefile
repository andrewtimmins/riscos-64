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
# The Btrfs driver on the host (c.host), against images made by mkfs.btrfs
# and filled by Linux through a loop mount (btrfstest).  The host's own C
# compiler, with the address and undefined behaviour sanitisers; the same
# upstream zlib and zstd decoders the module has (../upstream.mk).
#
#   gmake          build work/btrfs
#   gmake test     make the images and compare (needs mkfs.btrfs, and sudo
#                  for the loop mounts that fill them)
#   gmake clean

HOSTCC   ?= cc
WORK     := work
INC      := $(WORK)/inc
include ../upstream.mk
OURS     := $(addprefix ../c/,csum volume file decomp riscos tree write compress mkfs check) c/host
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
            -fno-sanitize-recover=all -I$(INC) $(addprefix -isystem ,$(UINC))
UCFLAGS  := -std=gnu11 -O1 -g -w -DZSTD_DISABLE_ASM $(addprefix -isystem ,$(UINC))
UOBJECTS := $(addprefix $(WORK)/u/,$(subst /,_,$(UPSTREAM:.c=.o)))

.PHONY: all test clean

all: $(WORK)/btrfs

$(INC)/.made: ../h/btrfs ../h/riscos ../h/bwrite ../h/bwfs h/kernel ../../../Lib/KernelLib/h/vfs
	@mkdir -p $(INC)
	ln -sf ../../../h/btrfs $(INC)/btrfs.h
	ln -sf ../../../h/bwrite $(INC)/bwrite.h
	ln -sf ../../../h/bwfs $(INC)/bwfs.h
	ln -sf ../../../h/riscos $(INC)/riscos.h
	ln -sf ../../h/kernel $(INC)/kernel.h
	ln -sf ../../../../../Lib/KernelLib/h/vfs $(INC)/vfs.h
	@touch $@

define upstream_rule
$(WORK)/u/$(subst /,_,$(1:.c=.o)): $(U)/$(1)
	@mkdir -p $(WORK)/u
	$(HOSTCC) $(UCFLAGS) -c -o $$@ $$<
endef
$(foreach f,$(UPSTREAM),$(eval $(call upstream_rule,$(f))))

$(WORK)/btrfs: $(OURS) ../h/btrfs ../h/riscos ../h/bwrite ../h/bwfs $(INC)/.made $(UOBJECTS)
	$(HOSTCC) $(CFLAGS) -x c $(OURS) -x none $(UOBJECTS) -o $@

test: $(WORK)/btrfs
	python3 -I btrfstest $(WORK)

clean:
	rm -rf $(WORK)
