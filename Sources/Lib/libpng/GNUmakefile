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
#
# libpng 1.6.59 (upstream/, as released) for native programs, on the SDK
# (Sources.Lib.CLib, port.mk) and zlib (Sources.Lib.zlib, installed in the
# SDK first).  riscos64/pnglibconf.h is upstream's
# scripts/pnglibconf.h.prebuilt, the configuration configure makes by
# default.  On AArch64 libpng uses NEON for its filters and palettes, as
# upstream builds it there (arm/).
#
#   gmake          work/libpng16.a and upstream's tests, in work/test:
#                  pngtest, pngvalid, pnggetset and pngunknown
#   gmake install  libpng16.a as libpng.a, png.h, pngconf.h and
#                  pnglibconf.h into the SDK

PORT         := png16
PORT_SOURCES := $(addprefix upstream/,png.c pngerror.c pngget.c pngmem.c pngpread.c \
                pngread.c pngrio.c pngrtran.c pngrutil.c pngset.c pngtrans.c pngwio.c \
                pngwrite.c pngwtran.c pngwutil.c arm/arm_init.c arm/filter_neon_intrinsics.c \
                arm/palette_neon_intrinsics.c)
PORT_HEADERS := upstream/png.h=png.h upstream/pngconf.h=pngconf.h \
                riscos64/pnglibconf.h=pnglibconf.h
PORT_CFLAGS  := -Iriscos64 -Iupstream -Wall
PORT_TESTS   := png_pngtest png_pngvalid png_pnggetset png_pngunknown
TEST_png_pngtest    := upstream/pngtest.c
TEST_png_pngvalid   := upstream/contrib/libtests/pngvalid.c
TEST_png_pnggetset  := upstream/contrib/libtests/pnggetset.c
TEST_png_pngunknown := upstream/contrib/libtests/pngunknown.c
TESTLIBS_png_pngtest    := -lz
TESTLIBS_png_pngvalid   := -lz
TESTLIBS_png_pnggetset  := -lz
TESTLIBS_png_pngunknown := -lz

include ../CLib/port.mk

install: png-alias
png-alias: lib
	@mkdir -p $(SDKDIR)/lib
	cp $(WORK)/libpng16.a $(SDKDIR)/lib/libpng.a
