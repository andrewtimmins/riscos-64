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

# The V3D 7.1 backend's pure parts on the build machine (Doc.Plans.Pi5GPU 7.1).
hosttest: work/host/v7host
	work/host/v7host

work/host/v7host: v7host.c v7uapi.c ../c/v7enc ../h/v3d7 ../h/v3d7regs ../h/v3d_drm
	@mkdir -p work/host/inc
	for h in v3d7 v3d7regs v3d_drm; do ln -sf ../../../../h/$$h work/host/inc/$$h.h; done
	cc -O2 -Wall -Wextra -Werror -std=gnu11 -Iwork/host/inc -x c ../c/v7enc v7host.c -x c v7uapi.c -o $@

clean:
	rm -rf work

.PHONY: all clean hosttest

# The V3D 7.1 2D engine's shaders and streams (c.v7eng, h.v7shaders) from a
# program through the DRM device: work/v7e/v7etest,e1f is run on the Pi 5
# with its output file as its argument (Doc.Plans.Pi5GPU 12).
v7etest: work/v7e/v7etest,e1f

work/v7e/v7etest: v7etest.c ../c/v7eng ../c/qpu ../h/v7eng ../h/v7shaders ../h/engine
	@mkdir -p work/v7e/inc
	for h in engine v7eng v7shaders qpu vc4_qpu_defines; do ln -sf ../../../../h/$$h work/v7e/inc/$$h.h; done
	$(CC) -O2 -Wall -Wextra -Werror -Iwork/v7e/inc -o $@ v7etest.c -x c ../c/v7eng -x c ../c/qpu

work/v7e/v7etest,e1f: work/v7e/v7etest
	$(STRIP) -o $@ $<

.PHONY: v7etest

# The render path (c.v7rnd, h.v7rshaders), compute for SCALE: run on the
# Pi 5 as v7etest is (Doc.Plans.Pi5GPU 12).
v7rtest: work/v7e/v7rtest,e1f

work/v7e/v7rtest: v7rtest.c ../c/v7rnd ../c/v7eng ../c/qpu ../h/v7rnd ../h/v7rshaders ../h/v7eng ../h/v7shaders ../h/engine
	@mkdir -p work/v7e/inc
	for h in engine v7eng v7shaders v7rnd v7rshaders qpu vc4_qpu_defines; do ln -sf ../../../../h/$$h work/v7e/inc/$$h.h; done
	$(CC) -O2 -Wall -Wextra -Werror -Iwork/v7e/inc -o $@ v7rtest.c -x c ../c/v7rnd -x c ../c/v7eng -x c ../c/qpu

work/v7e/v7rtest,e1f: work/v7e/v7rtest
	$(STRIP) -o $@ $<

.PHONY: v7rtest
