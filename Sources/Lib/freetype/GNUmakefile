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
# FreeType 2.15.0 (upstream/, as released 12/10/2026) for native programs,
# on the SDK (Sources.Lib.CLib, port.mk), with zlib and libpng from the SDK
# (Sources.Lib.zlib and Sources.Lib.libpng, installed first).  Every module
# upstream's modules.cfg builds by default, each as its one-file source;
# riscos64/freetype/config/ftoption.h is upstream's, as its configure
# makes it here: FT_CONFIG_OPTION_SYSTEM_ZLIB and FT_CONFIG_OPTION_USE_PNG
# set (bzip2, Brotli and HarfBuzz are not ported).  ftsystem.c is the
# ANSI one, through the C library's stdio.
#
#   gmake          work/libfreetype.a, and in work/test upstream's
#                  regression tests (tests/meson.build: varc,
#                  outline-reverse, issue-1063, issue-1469; issue-1441 needs
#                  HarfBuzz) and ft_render (Sources.Lib.CLib test.c.ftrender)
#   gmake install  libfreetype.a and include/ (as include/freetype2/, with
#                  this ftoption.h) into the SDK

PORT         := freetype
PORT_SOURCES := $(addprefix upstream/src/,base/ftbase.c base/ftinit.c base/ftsystem.c \
                base/ftdebug.c base/ftbbox.c base/ftbdf.c base/ftbitmap.c base/ftcid.c \
                base/ftfstype.c base/ftgasp.c base/ftglyph.c base/ftgxval.c base/ftmm.c \
                base/ftotval.c base/ftpatent.c base/ftpfr.c base/ftstroke.c base/ftsynth.c \
                base/fttype1.c base/ftwinfnt.c truetype/truetype.c type1/type1.c cff/cff.c \
                cid/type1cid.c hvf/hvf.c pfr/pfr.c type42/type42.c winfonts/winfnt.c \
                pcf/pcf.c bdf/bdf.c sfnt/sfnt.c autofit/autofit.c pshinter/pshinter.c \
                smooth/smooth.c raster/raster.c svg/svg.c sdf/sdf.c cache/ftcache.c \
                gzip/ftgzip.c lzw/ftlzw.c bzip2/ftbzip2.c psaux/psaux.c psnames/psnames.c)
PORT_CFLAGS  := -DFT2_BUILD_LIBRARY -Iriscos64 -Iupstream/include -Wall
PORT_TESTS   := ft_varc ft_outline_reverse ft_issue_1063 ft_issue_1469 ft_render
TEST_ft_varc            := upstream/tests/varc/main.c
TEST_ft_outline_reverse := upstream/tests/outline-reverse/main.c
TEST_ft_issue_1063      := upstream/tests/issue-1063/main.c
TEST_ft_issue_1469      := upstream/tests/issue-1469/main.c
TEST_ft_render          := ../CLib/test/c/ftrender
$(foreach t,$(PORT_TESTS),$(eval TESTLIBS_$(t) := -lpng -lz))

include ../CLib/port.mk

install: install-headers
install-headers: lib
	rm -rf $(SDKDIR)/include/freetype2
	mkdir -p $(SDKDIR)/include/freetype2
	cp -a upstream/include/ft2build.h upstream/include/freetype $(SDKDIR)/include/freetype2/
	cp riscos64/freetype/config/ftoption.h $(SDKDIR)/include/freetype2/freetype/config/
