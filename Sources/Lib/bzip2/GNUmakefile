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
# bzip2 1.0.8 (upstream/, as released 13/07/2019) for native programs, on
# the SDK (Sources.Lib.CLib, port.mk).  Nothing of upstream's is changed and
# it needs no configuration header.
#
#   gmake          work/libbz2.a, and work/test/bzip2_test: upstream's
#                  "make test" (Makefile, test:), its six bzip2 runs on the
#                  three samples and six comparisons, done by
#                  riscos64/test.c with upstream's bzip2.c as the program
#   gmake install  libbz2.a and bzlib.h into the SDK
#
# On the board: *WimpTask bzip2_test <output> <directory holding the six
# sample files>.

PORT         := bz2
PORT_SOURCES := $(addprefix upstream/,blocksort.c huffman.c crctable.c randtable.c \
                compress.c decompress.c bzlib.c)
PORT_HEADERS := upstream/bzlib.h=bzlib.h
PORT_CFLAGS  := -D_FILE_OFFSET_BITS=64 -Wall -fno-strict-aliasing
PORT_TESTS   := bzip2_test
TEST_bzip2_test := riscos64/test.c
TESTFLAGS_bzip2_test := -Iupstream -Wno-unused-result

include ../CLib/port.mk
