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
# HAL_BCM2712: the RiscOS-64 HAL for the Raspberry Pi 5
# (Doc.Plans.RaspberryPi5).  See ReadMe.
#
#   gmake          build work/hal.elf
#   gmake SMOKE=1  build work-smoke/hal.elf, the same HAL with QEMU -M virt's
#                  PL011 as its first console, for Images.BCM2712's smoke test
#   gmake clean

include ../../../Tools/mk/aarch64.mk

KERNEL   := ../../Kernel
AARCH64  := ../../Arch/AArch64
KERNELLIB     := ../../Lib/KernelLib
# Shared with the Pi 3's HAL as they are: the log and the configuration
# bytes, which name no hardware.
BCM      := ../HAL_BCM2837

ifeq ($(SMOKE),1)
WORK     := work-smoke
SMOKEFLAGS := -DHAL_SMOKE -DHAL_EARLY_UART=0x09000000ull
else
WORK     := work
SMOKEFLAGS :=
endif
INC      := work/inc

C_SOURCES := boot init fdt uart serial entries exception gic timer smp random mailbox video rp1 rp1irq storage watchdog gpio bmu cpuperf wifi hdmiaudio brcmpcie pcieenum mip pcie audio dwiic iic camera bootdev \
             dispcalc disp6 display gpu vcodec
SHARED    := log cmos
S_SOURCES := start entries

BUILD    := $(WORK)
# NO_BOOT_WATCHDOG=1 (diagnostic builds only): the watchdog is not armed at
# the HAL's entry, as for HAL_BCM2837.  Clean-build when switching it.
ifneq ($(NO_BOOT_WATCHDOG),)
  SMOKEFLAGS += -DHAL_NO_BOOT_WATCHDOG
endif
OBJ      := $(BUILD)/o
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .s.o,$(S_SOURCES)) $(addsuffix .o,$(C_SOURCES)) \
            $(addsuffix .shared.o,$(SHARED)))

CFLAGS   := $(PRIVILEGED_CFLAGS) $(SMOKEFLAGS) -I$(INC) -I$(KERNEL)/work/export \
            -I$(AARCH64)/work/inc -I$(KERNELLIB)/work/inc
LDFLAGS  := -pie --no-dynamic-linker -T ../../../Tools/mk/image.ld

.PHONY: all headers libraries clean test FORCE
.SECONDARY:

all: $(BUILD)/hal.elf

headers:
	$(call link_headers,$(INC))
	@ln -sf $(abspath $(BCM)/h/ceamodes) $(INC)/ceamodes.h
	@$(MAKE) -s -C $(KERNEL) headers

LIBRARIES := $(AARCH64)/work/libaarch64.a $(KERNELLIB)/work/libkernellib.a

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/work/,%,$(dir $@))

FORCE:

$(OBJ)/%.o: c/% | headers libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.shared.o: $(BCM)/c/% | headers libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.s.o: s/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(BUILD)/hal.elf: $(OBJECTS) ../../../Tools/mk/image.ld $(LIBRARIES)
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBRARIES) $(LIBGCC)

-include $(DEPENDENCIES)

# The host tests (test.GNUmakefile): the device tree reader against the
# firmware's own Pi 5 trees.
test:
	@$(MAKE) -s -C test

clean:
	rm -rf work work-smoke
	@$(MAKE) -s -C test clean
