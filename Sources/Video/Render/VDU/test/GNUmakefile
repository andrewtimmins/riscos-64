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
# The scaled sprite rows' host test (scaletest.c): c.putscaled's column
# map and plain rows, and c.putscalev's NEON rows, against row_scaled's
# stepping, built for AArch64 Linux and run under QEMU's user mode.
#
# And faulttest (faulttest.c, faultvdu.c, faultstubs.c): c.putscaled
# refusing a sprite whose header says more than its size holds, with
# nothing read past its end, and c.vdu started again after a fault with
# its lock held letting the lock go (the Pi 5's hang of 18/12/2026).
# Needs the module built first (gmake in ..), for work/o and KernelLib's
# headers.
#
#   gmake          build and run
#   gmake clean

CC     := aarch64-linux-gnu-gcc
QEMU   := qemu-aarch64-static
CFLAGS := -std=c11 -O2 -g -Wall -Wextra -Werror -Iwork/inc -static

.PHONY: all clean
all: work/scaletest work/faulttest work/rowstest
	$(QEMU) -cpu cortex-a53 work/scaletest time
	$(QEMU) -cpu cortex-a53 work/faulttest
	$(QEMU) -cpu cortex-a53 work/rowstest 20000
	$(QEMU) -cpu cortex-a72 work/rowstest 20000 7

KLIB    := ../../../../Lib/KernelLib/work/inc
MODFLAGS := -std=c11 -O2 -g -Wall -Wextra -Werror -ffreestanding -fno-builtin \
            -I../work/o -I../work/inc -I$(KLIB)

work/fault-%.o: ../c/% ../h/vdu ../h/sprite
	@mkdir -p work
	$(CC) $(MODFLAGS) -x c -c -o $@ $<

work/faultvdu.o: faultvdu.c ../h/vdu ../h/sprite
	@mkdir -p work
	$(CC) $(MODFLAGS) -c -o $@ $<

work/faultstubs.o: faultstubs.c
	@mkdir -p work
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -c -o $@ $<

work/faulttest.o: faulttest.c
	@mkdir -p work
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -c -o $@ $<

work/faulttest: work/faulttest.o work/faultvdu.o work/faultstubs.o work/fault-vdu.o \
                work/fault-putscaled.o
	$(CC) -static -o $@ $^

work/scaletest: scaletest.c ../c/putscalev ../h/putscalev
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/putscalev" work/inc/putscalev.h
	$(CC) $(CFLAGS) -o $@ scaletest.c -x c ../c/putscalev -x none

# And rowstest (rowstest.c, rowsvdu.c, rowsstubs.c): the NEON rows
# (c.rowsv) against the C rows through the module's own block copy, fills
# and sprite plots, *VDUEngine Off and On on the same random targets of
# every depth and both pixel orders, every byte compared.
work/rows-%.o: ../c/% ../h/vdu ../h/sprite ../h/rowsv
	@mkdir -p work
	$(CC) $(MODFLAGS) -x c -c -o $@ $<

work/rows-rowsv.o: ../c/rowsv ../h/rowsv
	@mkdir -p work
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -ffreestanding -fno-builtin \
	      -I../work/inc -I$(KLIB) -x c -c -o $@ $<

work/rows-putscalev.o: ../c/putscalev ../h/putscalev
	@mkdir -p work
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -I../work/inc -x c -c -o $@ $<

work/rowsvdu.o: rowsvdu.c ../h/vdu ../h/sprite
	@mkdir -p work
	$(CC) $(MODFLAGS) -c -o $@ $<

work/rowsstubs.o: rowsstubs.c
	@mkdir -p work
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -c -o $@ $<

work/rowstest.o: rowstest.c
	@mkdir -p work
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -D_DEFAULT_SOURCE -c -o $@ $<

work/rowstest: work/rowstest.o work/rowsvdu.o work/rowsstubs.o work/rows-vdu.o \
               work/rows-putscaled.o work/rows-blockcopy.o work/rows-hline.o \
               work/rows-rowsv.o work/rows-putscalev.o
	$(CC) -static -o $@ $^

clean:
	rm -rf work
