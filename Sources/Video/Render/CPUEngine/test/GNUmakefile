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
# The CPU engine's host test (cpuetest.c): every variant's rows and the
# band executor, built for AArch64 Linux and run under QEMU's user mode,
# checked byte for byte against a pixel-at-a-time model of the operations
# and the Wimp's own CPU paths, at several SVE vector lengths; then each
# variant timed (under emulation: the ratios mean little, see the report).
#
#   gmake          build and run (QEMU -cpu max at 128, 256, 512, 2048 bits,
#                  and cortex-a53, which has no SVE)
#   gmake clean

CC      := aarch64-linux-gnu-gcc
QEMU    := qemu-aarch64-static
CFLAGS  := -std=c11 -O2 -g -Wall -Wextra -Werror -DCPUE_HOST -Iwork/inc -static
SVEFLAGS := -march=armv8-a+sve2
SRC     := ../c/rows ../c/exec ../c/rowsneon
KLIB    := ../../../../Lib/KernelLib/h

.PHONY: all run clean
all: run

work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/cpueng" work/inc/cpueng.h
	@ln -sf "$$(cd $(KLIB) && pwd)/gfxengine" work/inc/gfxengine.h

work/o/%.o: ../c/% ../h/cpueng | work/inc
	@mkdir -p work/o
	$(CC) $(CFLAGS) $(if $(filter rowssve,$*),$(SVEFLAGS))$(if $(filter rows exec,$*), -mgeneral-regs-only) -x c -c -o $@ $<

work/cpuetest: cpuetest.c work/o/rows.o work/o/exec.o work/o/rowsneon.o work/o/rowssve.o
	$(CC) $(CFLAGS) -o $@ cpuetest.c work/o/rows.o work/o/exec.o work/o/rowsneon.o work/o/rowssve.o

run: work/cpuetest
	$(QEMU) -cpu cortex-a53 work/cpuetest
	$(QEMU) -cpu max,sve-default-vector-length=16 work/cpuetest
	$(QEMU) -cpu max,sve-default-vector-length=32 work/cpuetest
	$(QEMU) -cpu max,sve-default-vector-length=64 work/cpuetest
	$(QEMU) -cpu max,sve-default-vector-length=256 work/cpuetest time

clean:
	rm -rf work
