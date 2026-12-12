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
# HAL_BCM2712's host tests: c.fdt against the firmware's own Pi 5 device
# trees (Tools.pi5.firmware), c.rp1irq against a model of RP1's interrupt
# controller, c.brcmpcie, c.pcieenum and c.mip against a model of a
# root complex (pcietest), and the display driver (c.dispcalc, c.disp6)
# against a register model (Doc.Plans.Pi5Display 10.1), on the build
# machine.
#
#   gmake          build and run
#   gmake clean

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -Iwork/inc
HALINC  := $(abspath ../h)
FW      := $(abspath ../../../../Tools/pi5/firmware)

TESTS   := fdttest rp1irqtest pcietest dwiictest disptest hdmiaudiotest

all: $(addprefix work/,$(TESTS))
	@./work/fdttest $(FW)/bcm2712-rpi-5-b.dtb 121 && ./work/fdttest $(FW)/bcm2712d0-rpi-5-b.dtb 120
	@./work/rp1irqtest
	@./work/pcietest
	@./work/dwiictest
	@./work/disptest
	@./work/hdmiaudiotest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(HALINC)/bcm2712 work/inc/bcm2712.h
	@ln -sf $(HALINC)/rp1irq work/inc/rp1irq.h
	@ln -sf $(HALINC)/pcie work/inc/pcie.h
	@ln -sf $(HALINC)/dwiic work/inc/dwiic.h
	@ln -sf $(HALINC)/disp6 work/inc/disp6.h
	@ln -sf $(abspath ../../HAL_BCM2837/h/ceamodes) work/inc/ceamodes.h

work/fdttest: fdttest.c ../c/fdt ../h/bcm2712 | work/inc
	$(CC) $(CFLAGS) -o $@ fdttest.c -x c ../c/fdt -x none

work/rp1irqtest: rp1irqtest.c ../c/rp1irq ../h/rp1irq | work/inc
	@ln -sf $(HALINC)/rp1irq work/inc/rp1irq.h
	$(CC) $(CFLAGS) -o $@ rp1irqtest.c -x c ../c/rp1irq -x none
work/pcietest: pcietest.c ../c/brcmpcie ../c/pcieenum ../c/mip ../h/pcie | work/inc
	$(CC) $(CFLAGS) -o $@ pcietest.c -x c ../c/brcmpcie ../c/pcieenum ../c/mip -x none

work/dwiictest: dwiictest.c ../c/dwiic ../h/dwiic | work/inc
	@ln -sf $(HALINC)/dwiic work/inc/dwiic.h
	@ln -sf $(abspath ../../../Kernel/h/halapi) work/inc/halapi.h
	$(CC) $(CFLAGS) -o $@ dwiictest.c -x c ../c/dwiic -x none
work/disptest: disptest.c ../c/dispcalc ../c/disp6 ../h/disp6 | work/inc
	$(CC) $(CFLAGS) -o $@ disptest.c -x c ../c/dispcalc ../c/disp6 -x none

work/hdmiaudiotest: hdmiaudiotest.c ../c/hdmiaudio ../h/hdmiaudio | work/inc
	@for h in hdmiaudio display video log bcm2712; do ln -sf $(HALINC)/$$h work/inc/$$h.h; done
	@ln -sf $(abspath ../../../Kernel/h/halapi) work/inc/halapi.h
	$(CC) $(CFLAGS) -o $@ hdmiaudiotest.c

clean:
	rm -rf work
