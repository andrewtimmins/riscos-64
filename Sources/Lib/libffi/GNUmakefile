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
# libffi 3.4.6 (upstream/, as released 15/02/2024, MIT) for native
# programs, on the SDK (Sources.Lib.CLib, port.mk): what libwayland calls
# a request's handler through (Doc.Plans.Wayland 5.3).  Its AArch64 port
# (src/aarch64, the AAPCS64 calling convention, which is ours: Doc.
# Interface.ABI).  riscos64/ffi.h is upstream's include/ffi.h.in as
# configure fills it for aarch64; riscos64/fficonfig.h what configure
# writes for aarch64-linux-musl.  Nothing of upstream's is changed.
#
#   gmake          work/libffi.a
#   gmake install  libffi.a, ffi.h and ffitarget.h into the SDK

PORT         := ffi
PORT_SOURCES := $(addprefix upstream/src/,prep_cif.c types.c raw_api.c java_raw_api.c \
                closures.c tramp.c aarch64/ffi.c)
PORT_HEADERS := riscos64/ffi.h=ffi.h upstream/src/aarch64/ffitarget.h=ffitarget.h
PORT_CFLAGS  := -Iriscos64 -Iupstream/include -Iupstream/src/aarch64 -DFFI_STATIC_BUILD \
                -Wall -Wno-deprecated-declarations
PORT_TESTS   :=

include ../CLib/port.mk

# The assembler half: upstream's sysv.S, preprocessed as configure's build
# would (sysv.S defines LIBFFI_ASM itself; the same include path).
$(OBJ)/upstream/src/aarch64/sysv.o: upstream/src/aarch64/sysv.S $(SDKDIR)/lib/libc.a GNUmakefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/lib$(PORT).a: $(OBJ)/upstream/src/aarch64/sysv.o
