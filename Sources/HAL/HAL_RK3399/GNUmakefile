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
# HAL_RK3399: the RiscOS-64 HAL for the RK3399 (Pinebook Pro first;
# Doc.Plans.PinebookPro).  See ReadMe.
#
#   gmake          build work/hal.elf
#   gmake clean

include ../../../Tools/mk/aarch64.mk

KERNEL   := ../../Kernel
AARCH64  := ../../Arch/AArch64
KERNELLIB     := ../../Lib/KernelLib
# Shared with the Pi's HAL as they are: the log and the configuration
# bytes, which name no hardware.
BCM      := ../HAL_BCM2837

WORK     := work
INC      := $(WORK)/inc

C_SOURCES := watchdog boot init fdt uart serial entries exception gic timer smp vop video edp suspend storage rkgpio rkiic pbp typec usbpd tcphy pllcalc cpuperf rga gpu random sduhs bootdev vcodec
SHARED    := log cmos
S_SOURCES := start entries

BUILD    := $(WORK)
OBJ      := $(BUILD)/o
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .s.o,$(S_SOURCES)) $(addsuffix .o,$(C_SOURCES)) \
            $(addsuffix .shared.o,$(SHARED)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(INC) -I$(KERNEL)/$(WORK)/export \
            -I$(AARCH64)/$(INC) -I$(KERNELLIB)/$(INC)
# NO_BOOT_WATCHDOG=1 (environment, diagnostic builds only): not armed at the end
# of HAL_Init; only *Configure Watchdog arms it.  Clean-build when switching.
ifneq ($(NO_BOOT_WATCHDOG),)
  CFLAGS += -DHAL_NO_BOOT_WATCHDOG
endif
LDFLAGS  := -pie --no-dynamic-linker -T ../../../Tools/mk/image.ld

.PHONY: all headers libraries clean test FORCE
.SECONDARY:

all: $(BUILD)/hal.elf

headers:
	$(call link_headers,$(INC))
	@$(MAKE) -s -C $(KERNEL) headers

LIBRARIES := $(AARCH64)/$(WORK)/libaarch64.a $(KERNELLIB)/$(WORK)/libkernellib.a

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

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

# The host tests of the logic over registers (test.GNUmakefile).
test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
