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
# HAL_BCM2837, the RiscOS-64 HAL for the Raspberry Pi 3.  See ReadMe.
#
#   gmake          build work/hal.elf
#   gmake TEST_FAULT=alignment
#                  a test build, in work/test-alignment, that provokes an
#                  alignment fault before the UART starts, so the exception
#                  report can be checked (Images.BCM2837, gmake test)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

KERNEL   := ../../Kernel
AARCH64  := ../../Arch/AArch64
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
INC      := $(WORK)/inc

C_SOURCES := boot init board mailbox uart log crumb entries exception irq serial timer smp video cmos iic watchdog storage gpio hvs hdmi videocore ddc edid fwclk crtc vc4mode random bootdev audio
S_SOURCES := start entries

# A test build: its own objects and ELF, and c.testfault.
ifneq ($(TEST_FAULT),)
  BUILD    := $(WORK)/test-$(TEST_FAULT)
  C_SOURCES += testfault
  TESTFLAGS := -DHAL_TEST_FAULT -DHAL_TEST_FAULT_$(TEST_FAULT)
else
  BUILD    := $(WORK)
endif
# The HAL takes the display from the firmware and drives it itself (h.hvs,
# h.hdmi, h.crtc), as Linux's vc4 driver does; passed on Andy's monitor
# 06/11/2026.  HVS_FIRMWARE=1 (in the environment, so it reaches this from
# Images.BCM2837) leaves the display to the firmware instead.  Clean-build
# when switching it.
ifneq ($(HVS_FIRMWARE),)
  TESTFLAGS += -DHVS_FIRMWARE
endif
# THDMI_STRESS=N (environment, diagnostic only): probe the HDMI connector N
# more times while taking the display (c.hvs).  Clean-build when switching it.
ifneq ($(THDMI_STRESS),)
  TESTFLAGS += -DTHDMI_STRESS=$(THDMI_STRESS)
endif
# HVS_DEFER_TEST=S (environment, diagnostic only): the take-over at boot is
# left out and the late one (Doc.Plans.HDMIHotplug) is not offered until S
# seconds after the start, as when a monitor answers late.  Clean-build.
ifneq ($(HVS_DEFER_TEST),)
  TESTFLAGS += -DHVS_DEFER_TEST=$(HVS_DEFER_TEST)
endif
# NO_BOOT_WATCHDOG=1 (environment, diagnostic builds only): the watchdog is
# not armed at the HAL's entry, so with *Configure Watchdog Off nothing ever
# arms it and a machine that stops stays stopped, for someone to look at
# (tvendor, 22/11/2026: a vendor's card).  Clean-build when switching it.
ifneq ($(NO_BOOT_WATCHDOG),)
  TESTFLAGS += -DHAL_NO_BOOT_WATCHDOG
endif
OBJ      := $(BUILD)/o
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .s.o,$(S_SOURCES)) $(addsuffix .o,$(C_SOURCES)))

# The HAL sees the kernel only through the interface it exports (h.halapi).
CFLAGS   := $(PRIVILEGED_CFLAGS) $(TESTFLAGS) -I$(INC) -I$(KERNEL)/$(WORK)/export \
            -I$(AARCH64)/$(INC) -I$(KERNELLIB)/$(INC)
LDFLAGS  := -pie --no-dynamic-linker -T ../../../Tools/mk/image.ld

.PHONY: all headers libraries clean FORCE
.SECONDARY:

all: $(BUILD)/hal.elf

headers:
	$(call link_headers,$(INC))
	@$(MAKE) -s -C $(KERNEL) headers

# Each library is made by its own makefile, every time; the HAL is
# relinked when one of them has changed.
LIBRARIES := $(AARCH64)/$(WORK)/libaarch64.a $(KERNELLIB)/$(WORK)/libkernellib.a

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

FORCE:

$(OBJ)/%.o: c/% | headers libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# c.entries and s.entries share a name, so assembler objects are .s.o.
$(OBJ)/%.s.o: s/% | headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x assembler-with-cpp -c -o $@ $<

# s.start first, so the entry point is at the start of the image.
$(BUILD)/hal.elf: $(OBJECTS) ../../../Tools/mk/image.ld $(LIBRARIES)
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBRARIES) $(LIBGCC)

-include $(DEPENDENCIES)

clean:
	rm -rf $(WORK)
