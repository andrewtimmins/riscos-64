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
# MTPFS's host test (Doc.Plans.Phones 6): c.ptp, c.names and c.mtpfs built
# on this computer and driven, as the kernel and FileSwitch drive the VFS
# driver, against a fake phone (fakephone.c).  The USB glue and the module
# need RISC OS, and a phone.

HOSTCC  ?= cc
WORK    := work
KL      := ../../../Lib/KernelLib
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -DMTP_HOST_TEST -O1 -g -Wall -Wextra \
           -Wno-unused-parameter -I$(WORK)/inc -I. $(EXTRA)
CSRC    := ../c/ptp ../c/names ../c/mtpfs
TSRC    := fakephone.c hosttest.c

.PHONY: all test clean

all test: $(WORK)/mtp-host
	$(WORK)/mtp-host

$(WORK)/inc:
	@mkdir -p $@
	@ln -sf "$$(cd $(KL)/h && pwd)/kernel" $@/kernel.h
	@ln -sf "$$(cd $(KL)/h && pwd)/vfs" $@/vfs.h
	@ln -sf "$$(cd ../h && pwd)/ptp" $@/ptp.h
	@ln -sf "$$(cd ../h && pwd)/mtpfs" $@/mtpfs.h

$(WORK)/mtp-host: $(CSRC) $(TSRC) ../h/ptp ../h/mtpfs fakephone.h | $(WORK)/inc
	$(HOSTCC) $(CFLAGS) -o $@ -x c $(CSRC) -x none $(TSRC) -lpthread

clean:
	rm -rf work
