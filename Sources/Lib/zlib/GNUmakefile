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
# zlib 1.3.2 (upstream/, as released 17/02/2026) for native programs, on
# the SDK (Sources.Lib.CLib, port.mk).  Nothing of upstream's is changed:
# zconf.h as released works with musl once HAVE_UNISTD_H and
# HAVE_STDARG_H say what configure would have found.
#
#   gmake          work/libz.a, and upstream's tests: example (the API,
#                  deflate and inflate, gz files) and infcover (inflate's
#                  coverage test), in work/test
#   gmake install  libz.a, zlib.h and zconf.h into the SDK

PORT         := z
PORT_SOURCES := $(addprefix upstream/,adler32.c compress.c crc32.c deflate.c gzclose.c \
                gzlib.c gzread.c gzwrite.c infback.c inffast.c inflate.c inftrees.c \
                trees.c uncompr.c zutil.c)
PORT_HEADERS := upstream/zlib.h=zlib.h upstream/zconf.h=zconf.h
PORT_CFLAGS  := -DHAVE_UNISTD_H -DHAVE_STDARG_H -D_LARGEFILE64_SOURCE=1 -Wall
PORT_TESTS   := zlib_example zlib_infcover
TEST_zlib_example  := upstream/test/example.c
TEST_zlib_infcover := upstream/test/infcover.c
TESTFLAGS_zlib_example  := -Iupstream
TESTFLAGS_zlib_infcover := -Iupstream

include ../CLib/port.mk
