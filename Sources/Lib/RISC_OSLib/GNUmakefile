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
# RISC_OSLib for RiscOS-64 (ReadMe): Acorn's desktop library, ported to
# AArch64 from RISC OS Open's Sources.Lib.RISC_OSLib (Apache 2.0).
#
#   gmake          work/libriscoslib.a and the headers in work/inc
#   gmake test     also build Examples.RLibDemo against it, work/test/rlibdemo
#   gmake clean
#
# It is built with the SDK CLib builds (../CLib: gmake sdk first), as a
# program of yours is.  The library's own allocations are appspace.h's, so
# what the Wimp reads through a 32-bit word is below 4 GB: malloc, calloc,
# realloc and free are redefined for it (ReadMe, "64-bit").

include ../../../Tools/mk/base.mk

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
AR       := $(CROSS)ar

CLIB_SDK := $(abspath ../CLib/work/sdk)
WORK     := work
INC      := $(WORK)/inc
OBJ      := $(WORK)/o

# gnu89: the library is K&R-era C.  The warnings left off are the original's
# style, not faults.
CFLAGS   := -B$(CLIB_SDK)/ -specs=riscos64.specs -std=gnu89 -O2 -g -fPIC -ffixed-x18 -fno-strict-aliasing \
            -include appspace.h -Dmalloc=appspace_malloc -Dcalloc=appspace_calloc \
            -Drealloc=appspace_realloc -Dfree=appspace_free \
            -Wall -Wno-unused -Wno-comment -Wno-parentheses -Wno-pointer-sign -Wno-switch \
            -Wno-unknown-pragmas -Wno-misleading-indentation -Wno-format-overflow \
            -I$(INC) -I$(INC)/VerIntern -I$(INC)/DrawIntern -I$(INC)/EditIntern

# The text editor's files (txt*) take the flags RISC OS Open's makefile gives them (DFLAGS).
TXTFLAGS := -funsigned-char -DFIELDNUM -DBIG_WINDOWS -DSETOPTIONS -DALLOW_OLD_PATTERNS -DSET_MISC_OPTIONS

NAMES    := $(notdir $(wildcard c/*))
OBJS     := $(addprefix $(OBJ)/,$(addsuffix .o,$(NAMES)))
HEADERS  := $(filter-out README,$(notdir $(wildcard h/*)))

.PHONY: all test clean
all: $(WORK)/libriscoslib.a

$(INC)/.stamp: $(wildcard h/*) $(wildcard VerIntern/h/*) $(wildcard DrawIntern/h/*) $(wildcard EditIntern/h/*)
	$(call link_headers,$(INC))
	$(call link_headers,$(INC)/VerIntern,VerIntern)
	$(call link_headers,$(INC)/DrawIntern,DrawIntern)
	$(call link_headers,$(INC)/EditIntern,EditIntern)
	rm -f $(INC)/README.h
	touch $@

$(OBJ)/%.o: c/% $(INC)/.stamp
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) $(if $(filter txt% bastxt,$(notdir $<)),$(TXTFLAGS)) -x c -c -o $@ $<

$(WORK)/libriscoslib.a: $(OBJS)
	rm -f $@
	$(AR) rcs $@ $^

# The test application: Examples.RLibDemo, a classic RISC_OSLib program,
# built on the library as a program of yours is (it is run on the machine).
$(WORK)/test/rlibdemo: ../../../Examples/RLibDemo/c/rlibdemo $(WORK)/libriscoslib.a
	@mkdir -p $(WORK)/test
	$(CC) $(CFLAGS) -x c -c -o $(WORK)/test/rlibdemo.o $<
	$(CC) -B$(CLIB_SDK)/ -specs=riscos64.specs -o $@ $(WORK)/test/rlibdemo.o $(WORK)/libriscoslib.a

test: $(WORK)/test/rlibdemo

clean:
	rm -rf $(WORK)
