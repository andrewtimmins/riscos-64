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
# drmtri: the DRM device through libdrm, from a program (c.drm,
# drmtri.c).  Built with the SDK (Sources.Lib.CLib: gmake) against the
# libdrm package's files (Sources.Ports: ./mkpkg libdrm), whose usr/ is
# LIBDRM:
#
#   gmake LIBDRM=<dir with include/xf86drm.h, include/libdrm, lib/libdrm.a>
#
# work/drmtri,e1f is run on the board with its output to a file.

SDK    := ../../../../Lib/CLib/work/sdk
CC     := aarch64-elf-gcc -B$(SDK)/ -specs=riscos64.specs -std=gnu17
STRIP  := aarch64-elf-strip
LIBDRM ?= /usr
CFLAGS := -O2 -Wall -Wextra -Werror -Iwork/inc -I$(LIBDRM)/include -I$(LIBDRM)/include/libdrm

all: work/drmtri,e1f

work/drmtri: drmtri.c ../c/qpu ../h/qpu ../h/vc4_qpu_defines
	@mkdir -p work/inc
	ln -sf ../../../h/qpu work/inc/qpu.h
	ln -sf ../../../h/vc4_qpu_defines work/inc/vc4_qpu_defines.h
	$(CC) $(CFLAGS) -o $@ drmtri.c -x c ../c/qpu -x none $(LIBDRM)/lib/libdrm.a

work/drmtri,e1f: work/drmtri
	$(STRIP) -o $@ $<

clean:
	rm -rf work

.PHONY: all clean
