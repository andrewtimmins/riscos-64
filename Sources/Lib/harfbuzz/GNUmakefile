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
# HarfBuzz 15.1.0 (upstream/, as released) for native programs, on the SDK
# (Sources.Lib.CLib, port.mk) with its C++ runtime (gmake cxx there), and
# FreeType from the SDK for hb-ft.  The library is upstream's amalgamated
# source, src/harfbuzz.cc, as its meson build makes the single-file
# library, without exceptions or RTTI as upstream builds it; threads are
# musl's pthreads (HAVE_PTHREAD).
#
#   gmake          work/libharfbuzz.a, and work/test/hbshape (riscos64/
#                  hbshape.c): Latin, Arabic (a variable font at two
#                  weights) and Urdu Nastaliq shaped, glyphs and positions
#                  to compare with the host's (riscos64/hbshape.expected)
#   gmake install  libharfbuzz.a and include/harfbuzz into the SDK
#
# On the board: *WimpTask hbshape <output> <directory> NotoSans-Bold.ttf
# Mada-VF.ttf NotoNastaliqUrdu-Regular.ttf (upstream's test/api/fonts).

PORT         := harfbuzz
PORT_SOURCES :=
PORT_TESTS   := hbshape
TEST_hbshape := riscos64/hbshape.c
TESTFLAGS_hbshape := -Iupstream/src
TESTLIBS_hbshape  := -lfreetype -lpng -lz -lstdc++

include ../CLib/port.mk

CXX      := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(dir $(realpath $(shell command -v $(CROSS)gcc 2>/dev/null)))$(CROSS)g++)
CXXFLAGS := $(USE_SDK) -O2 -g -std=c++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
            -DHAVE_PTHREAD=1 -DHAVE_FREETYPE=1 -I$(SDKDIR)/include/freetype2 -Wall

$(OBJ)/harfbuzz.o: upstream/src/harfbuzz.cc $(SDKDIR)/lib/libstdc++.a GNUmakefile
	@mkdir -p $(OBJ)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(WORK)/libharfbuzz.a: $(OBJ)/harfbuzz.o

install: install-headers
install-headers: lib
	rm -rf $(SDKDIR)/include/harfbuzz
	mkdir -p $(SDKDIR)/include/harfbuzz
	cp upstream/src/hb.h upstream/src/hb-*.h $(SDKDIR)/include/harfbuzz/
