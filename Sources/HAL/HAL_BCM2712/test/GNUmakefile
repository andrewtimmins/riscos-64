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
# trees (Tools.pi5.firmware), and c.rp1irq against a model of RP1's
# interrupt controller, on the build machine.
#
#   gmake          build and run
#   gmake clean

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -Iwork/inc
HALINC  := $(abspath ../h)
FW      := $(abspath ../../../../Tools/pi5/firmware)

TESTS   := fdttest rp1irqtest

all: $(addprefix work/,$(TESTS))
	@./work/fdttest $(FW)/bcm2712-rpi-5-b.dtb 121 && ./work/fdttest $(FW)/bcm2712d0-rpi-5-b.dtb 120
	@./work/rp1irqtest

work/inc:
	@mkdir -p work/inc
	@ln -sf $(HALINC)/bcm2712 work/inc/bcm2712.h
	@ln -sf $(HALINC)/rp1irq work/inc/rp1irq.h

work/fdttest: fdttest.c ../c/fdt ../h/bcm2712 | work/inc
	$(CC) $(CFLAGS) -o $@ fdttest.c -x c ../c/fdt -x none

work/rp1irqtest: rp1irqtest.c ../c/rp1irq ../h/rp1irq | work/inc
	@ln -sf $(HALINC)/rp1irq work/inc/rp1irq.h
	$(CC) $(CFLAGS) -o $@ rp1irqtest.c -x c ../c/rp1irq -x none

clean:
	rm -rf work
