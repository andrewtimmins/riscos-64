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
# libjpeg-turbo 3.2.1 (upstream/, as released 27/10/2026) for native
# programs, on the SDK (Sources.Lib.CLib, port.mk) and zlib (Sources.Lib.zlib,
# installed in the SDK first),
# with its Arm Neon extensions (simd/arm, C intrinsics, as upstream's
# simd/CMakeLists.txt builds them for arm64: 15/12/2026, for !Camera's
# 1920x1080 MJPEG preview).  riscos64/ holds jconfig.h, jconfigint.h and
# jversion.h as upstream's CMake makes them for this machine with
# WITH_SIMD=1 (testlist.py, at its head, says how), neon-compat.h as it
# makes it from simd/arm/neon-compat.h.in (GCC 16 has all three
# intrinsics it tests for), and the test suite.  On arm64 upstream's
# expected results do not depend on WITH_SIMD (FLOATTEST8 is fp-contract
# either way), so the suite's table is unchanged.
#
#   gmake          work/libjpeg.a (the libjpeg API, 8, 12 and 16-bit),
#                  work/libturbojpeg.a (the TurboJPEG API, beside it), and
#                  work/test/jpeg_suite: upstream's 331 tests in one program
#   gmake install  both, jpeglib.h, jconfig.h, jmorecfg.h, jerror.h and
#                  turbojpeg.h into the SDK

PORT         := jpeg
PORT_SOURCES := $(addprefix upstream/,src/jaricom.c src/jcapimin.c src/jcarith.c src/jchuff.c src/jcicc.c src/jcinit.c src/jclhuff.c src/jcmarker.c src/jcmaster.c src/jcomapi.c src/jcparam.c src/jcphuff.c src/jctrans.c src/jdapimin.c src/jdarith.c src/jdatadst.c src/jdatasrc.c src/jdhuff.c src/jdicc.c src/jdinput.c src/jdlhuff.c src/jdmarker.c src/jdmaster.c src/jdphuff.c src/jdtrans.c src/jerror.c src/jfdctflt.c src/jmemmgr.c src/jmemnobs.c src/jpeg_nbits.c src/wrapper/jcapistd-12.c src/wrapper/jcapistd-16.c src/wrapper/jcapistd-8.c src/wrapper/jccoefct-12.c src/wrapper/jccoefct-8.c src/wrapper/jccolor-12.c src/wrapper/jccolor-16.c src/wrapper/jccolor-8.c src/wrapper/jcdctmgr-12.c src/wrapper/jcdctmgr-8.c src/wrapper/jcdiffct-12.c src/wrapper/jcdiffct-16.c src/wrapper/jcdiffct-8.c src/wrapper/jclossls-12.c src/wrapper/jclossls-16.c src/wrapper/jclossls-8.c src/wrapper/jcmainct-12.c src/wrapper/jcmainct-16.c src/wrapper/jcmainct-8.c src/wrapper/jcprepct-12.c src/wrapper/jcprepct-16.c src/wrapper/jcprepct-8.c src/wrapper/jcsample-12.c src/wrapper/jcsample-16.c src/wrapper/jcsample-8.c src/wrapper/jdapistd-12.c src/wrapper/jdapistd-16.c src/wrapper/jdapistd-8.c src/wrapper/jdcoefct-12.c src/wrapper/jdcoefct-8.c src/wrapper/jdcolor-12.c src/wrapper/jdcolor-16.c src/wrapper/jdcolor-8.c src/wrapper/jddctmgr-12.c src/wrapper/jddctmgr-8.c src/wrapper/jddiffct-12.c src/wrapper/jddiffct-16.c src/wrapper/jddiffct-8.c src/wrapper/jdlossls-12.c src/wrapper/jdlossls-16.c src/wrapper/jdlossls-8.c src/wrapper/jdmainct-12.c src/wrapper/jdmainct-16.c src/wrapper/jdmainct-8.c src/wrapper/jdmerge-12.c src/wrapper/jdmerge-8.c src/wrapper/jdpostct-12.c src/wrapper/jdpostct-16.c src/wrapper/jdpostct-8.c src/wrapper/jdsample-12.c src/wrapper/jdsample-16.c src/wrapper/jdsample-8.c src/wrapper/jfdctfst-12.c src/wrapper/jfdctfst-8.c src/wrapper/jfdctint-12.c src/wrapper/jfdctint-8.c src/wrapper/jidctflt-12.c src/wrapper/jidctflt-8.c src/wrapper/jidctfst-12.c src/wrapper/jidctfst-8.c src/wrapper/jidctint-12.c src/wrapper/jidctint-8.c src/wrapper/jidctred-12.c src/wrapper/jidctred-8.c src/wrapper/jquant1-12.c src/wrapper/jquant1-8.c src/wrapper/jquant2-12.c src/wrapper/jquant2-8.c src/wrapper/jutils-12.c src/wrapper/jutils-16.c src/wrapper/jutils-8.c \
                simd/arm/jccolor-neon.c simd/arm/jcgray-neon.c simd/arm/aarch64/jchuff-neon.c \
                simd/arm/jcphuff-neon.c simd/arm/jcsample-neon.c simd/arm/jdcolor-neon.c \
                simd/arm/jdmerge-neon.c simd/arm/jdsample-neon.c simd/arm/jfdctfst-neon.c \
                simd/arm/jfdctint-neon.c simd/arm/jidctfst-neon.c simd/arm/jidctint-neon.c \
                simd/arm/jidctred-neon.c simd/arm/jquanti-neon.c simd/arm/aarch64/jsimdcpu.c \
                simd/jsimd.c )
PORT_HEADERS := upstream/src/jpeglib.h=jpeglib.h riscos64/jconfig.h=jconfig.h \
                upstream/src/jmorecfg.h=jmorecfg.h upstream/src/jerror.h=jerror.h \
                upstream/src/turbojpeg.h=turbojpeg.h
PORT_CFLAGS  := -O3 -DNDEBUG -Iriscos64 -Wall
PORT_TESTS   :=

include ../CLib/port.mk

# The TurboJPEG API: its own sources beside libjpeg's, and the image
# readers and writers it uses, with PNG through upstream's own spng on
# zlib (as upstream's WITH_SYSTEM_ZLIB).
TJ_SOURCES := $(addprefix upstream/src/,turbojpeg.c transupp.c jdatadst-tj.c jdatasrc-tj.c \
              rdbmp.c wrbmp.c wrapper/rdpng-8.c wrapper/rdpng-12.c wrapper/rdpng-16.c \
              wrapper/rdppm-8.c wrapper/rdppm-12.c wrapper/rdppm-16.c wrapper/wrpng-8.c \
              wrapper/wrpng-12.c wrapper/wrpng-16.c wrapper/wrppm-8.c wrapper/wrppm-12.c \
              wrapper/wrppm-16.c spng/spng.c)
TJ_OBJS    := $(patsubst %.c,$(OBJ)/tj/%.o,$(TJ_SOURCES))
TJ_CFLAGS  := $(CFLAGS) -DBMP_SUPPORTED -DPNG_SUPPORTED -DSPNG_STATIC -DPPM_SUPPORTED \
              -Iupstream/src/spng

lib: $(WORK)/libturbojpeg.a

$(OBJ)/tj/%.o: %.c $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(TJ_CFLAGS) -c -o $@ $<

$(WORK)/libturbojpeg.a: $(TJ_OBJS)
	rm -f $@
	$(AR) rcs $@ $^

install: install-tj
install-tj: lib
	cp $(WORK)/libturbojpeg.a $(SDKDIR)/lib/

# The suite: the tools' mains renamed, upstream's md5 code, the driver.
TOOL_CFLAGS := $(CFLAGS) -DBMP_SUPPORTED -DGIF_SUPPORTED -DPNG_SUPPORTED -DSPNG_STATIC \
               -DPPM_SUPPORTED -DTARGA_SUPPORTED -Iupstream/src/spng
SUITE_OBJS := $(OBJ)/suite/cjpeg.o $(OBJ)/suite/djpeg.o $(OBJ)/suite/jpegtran.o \
              $(OBJ)/suite/tjunittest.o $(OBJ)/suite/tjbench.o $(OBJ)/suite/example.o \
              $(OBJ)/suite/md5cmp.o $(OBJ)/suite/suite.o \
              $(patsubst %.c,$(OBJ)/suite/%.o,$(addprefix upstream/src/,cdjpeg.c rdswitch.c \
              rdgif.c rdtarga.c wrtarga.c wrapper/rdcolmap-8.c \
              wrapper/rdcolmap-12.c wrapper/wrgif-8.c wrapper/wrgif-12.c tjutil.c md5/md5.c \
              md5/md5hl.c))

tests: $(TESTOUT)/jpeg_suite$(comma)e1f

$(OBJ)/suite/%.o: upstream/src/%.c $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(TOOL_CFLAGS) -Dmain=$*_main -c -o $@ $<

$(OBJ)/suite/md5cmp.o: upstream/src/md5/md5cmp.c $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(TOOL_CFLAGS) -Dmain=md5cmp_main -c -o $@ $<

$(OBJ)/suite/suite.o: riscos64/suite.c riscos64/testlist.h $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(USE_SDK) -O2 -Wall -Wextra -Werror -Iriscos64 -Dmain=port_main -c -o $@ $<

$(OBJ)/suite/upstream/%.o: upstream/%.c $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(TOOL_CFLAGS) -c -o $@ $<

$(TESTOUT)/jpeg_suite.elf: $(OBJ)/portrun_jpeg_suite.o $(SUITE_OBJS) $(WORK)/libturbojpeg.a \
                            $(WORK)/libjpeg.a
	@mkdir -p $(TESTOUT)
	$(CC) $(USE_SDK) -o $@ $^ -lz -lm
