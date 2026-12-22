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

C_SOURCES := watchdog rkbtrace boot init fdt uart serial entries exception gic timer smp vop video edp panel suspend storage rkgpio rkiic pbp typec usbpd tcphy pllcalc cpuperf rga gpu random sduhs bootdev vcodec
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

# --- RKBoot: the loader that replaces U-Boot proper (Doc.Plans.PinebookBoot) --
#
#   gmake rkboot   build work/rkboot/rkboot.bin (and .elf), a raw image
#                  linked at &1000000 with an arm64 Image header, for the
#                  FIT Tools.rk3399.mkboot makes, or for booti as Image.try
#
# The HAL's own drivers for what both need (the UART, GPIO, I2C, the PLL
# arithmetic, the eDP, the VOP and the panel from reset), the Pi HAL's
# log with RKBoot's name on its lines, the SDCard module's DesignWare
# register names, and the boot splash's cogwheel as mksplash makes it
# (the same scale and size as the splash, so the logo does not jump).
RKB       := $(WORK)/rkboot
RKB_INC   := $(RKB)/inc
RKB_OBJ   := $(RKB)/o
VDU       := ../../Video/Render/VDU
SDCARD    := ../../HWSupport/SDCard
RKB_C     := main sdmmc fat fdtw choose power clocks
RKB_HAL   := uart rkgpio rkiic pllcalc edp vop panel watchdog rkbtrace
RKB_OBJS  := $(RKB_OBJ)/entry.s.o $(addprefix $(RKB_OBJ)/,$(addsuffix .o,$(RKB_C))) \
             $(addprefix $(RKB_OBJ)/hal_,$(addsuffix .o,$(RKB_HAL))) \
             $(RKB_OBJ)/log.o $(RKB_OBJ)/splashlogo.o
RKB_CFLAGS = $(CFLAGS) -I$(RKB_INC) -DHLOG_PREFIX='"RKBoot: "'

.PHONY: rkboot rkboot-headers
rkboot: $(RKB)/rkboot.bin

rkboot-headers: headers
	@mkdir -p $(RKB_INC)
	@ln -sf $(CURDIR)/rkboot/h/rkboot $(RKB_INC)/rkboot.h
	@ln -sf $(abspath $(SDCARD))/h/dwmmc $(RKB_INC)/dwmmc.h
	@ln -sf $(abspath $(SDCARD))/h/sdcard $(RKB_INC)/sdcard.h
	@ln -sf $(abspath $(VDU))/h/splashlook $(RKB_INC)/splashlook.h

$(RKB)/splashlogo.c: $(VDU)/mksplash/mklogo $(VDU)/mksplash/Resources/RISCOSCog.png GNUmakefile
	@mkdir -p $(RKB)
	python3 $(VDU)/mksplash/mklogo $(VDU)/mksplash/Resources/RISCOSCog.png $@ 384 112

$(RKB_OBJ)/%.o: rkboot/c/% | rkboot-headers libraries
	@mkdir -p $(RKB_OBJ)
	$(CC) $(RKB_CFLAGS) -x c -c -o $@ $<

$(RKB_OBJ)/hal_%.o: c/% | rkboot-headers libraries
	@mkdir -p $(RKB_OBJ)
	$(CC) $(RKB_CFLAGS) -x c -c -o $@ $<

$(RKB_OBJ)/log.o: $(BCM)/c/log | rkboot-headers libraries
	@mkdir -p $(RKB_OBJ)
	$(CC) $(RKB_CFLAGS) -x c -c -o $@ $<

$(RKB_OBJ)/splashlogo.o: $(RKB)/splashlogo.c | rkboot-headers
	@mkdir -p $(RKB_OBJ)
	$(CC) $(RKB_CFLAGS) -c -o $@ $<

$(RKB_OBJ)/entry.s.o: rkboot/s/entry | rkboot-headers
	@mkdir -p $(RKB_OBJ)
	$(CC) $(RKB_CFLAGS) -x assembler-with-cpp -c -o $@ $<

$(RKB)/rkboot.elf: $(RKB_OBJS) rkboot/rkboot.ld $(LIBRARIES)
	$(LD) -static -T rkboot/rkboot.ld -Map $(RKB)/rkboot.map -o $@ $(RKB_OBJS) $(LIBRARIES) $(LIBGCC)

$(RKB)/rkboot.bin: $(RKB)/rkboot.elf
	$(CROSS)objcopy -O binary $< $@
	@python3 -c "import os,sys; n=os.path.getsize(sys.argv[1]); open(sys.argv[1],'ab').write(b'\0'*((-n)%16))" $@
	@ls -l $@
