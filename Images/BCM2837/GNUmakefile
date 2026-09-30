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
# The OS image for the Raspberry Pi 3 (BCM2837): kernel8.img.  See ReadMe.
#
#   gmake          build everything it needs, then work/kernel8.img
#   gmake run      boot it in QEMU's raspi3b, the serial port on this
#                  terminal (Ctrl-A X to quit)
#   gmake test     boot it in QEMU and check the boot log; then boot the
#                  test builds that provoke faults, and check each report
#   gmake clean

include ../../Tools/mk/aarch64.mk

ROOT     := ../..
TOOLS    := $(ROOT)/Tools
HAL      := $(ROOT)/Sources/HAL/HAL_BCM2837
KERNEL   := $(ROOT)/Sources/Kernel
WORK     := work
IMAGE    := $(WORK)/kernel8.img
ROMLINK  := $(TOOLS)/$(WORK)/bin/romlink

# Where the firmware loads kernel8.img; the kernel goes 64 KB after the HAL
# (Kernel Docs.HAL.Entries, and h.halapi).
BASE     := 0x80000
KOFFSET  := 0x10000

QEMU     ?= qemu-system-aarch64
# A keyboard and a mouse, because the board has them: the SoC's one USB
# port has a hub soldered to it with everything else behind that, and
# QEMU builds the same shape as soon as a second device is asked for.
# Without them the USB driver would find an empty port and the boot log
# would never show enumeration working.
QEMUARGS := -M raspi3b -display none -device usb-kbd -device usb-mouse

# The tests: the normal boot (test/boot.expected), and a test build for each
# fault (test/<name>.pattern), which pairs a HAL or kernel built with
# TEST_FAULT with the normal build of the other.
KERNEL_FAULTS := brk undefined alignment null readonly noexec nonx baderror svcimm overflow modwrite rmaexec
HAL_FAULTS    := alignment
FAULT_TESTS   := $(addprefix kernel-,$(KERNEL_FAULTS)) $(addprefix hal-,$(HAL_FAULTS))

.PHONY: all components run test clean

all: $(IMAGE)

# The ROM modules, in the order they start, as 32-bit RISC OS's
# (BuildSys Components.ROOL.BCM2835:37-71): FileSwitch, ResourceFS,
# MessageTrans, then the other filing systems, each with its own files for
# ResourceFS, then the kernel's test modules, which its self-test calls (Sources.Kernel
# c.testmodules).
FILESW   := ../../Sources/FileSys/FileSwitch
RESFS    := ../../Sources/FileSys/ResourceFS
MSGTRANS := ../../Sources/Internat/MsgTrans
RAMFS    := ../../Sources/FileSys/RAMFS
DEBUGGER := ../../Sources/Utilities/Debugger
TERMINAL := ../../Sources/Utilities/Terminal
VDU      := ../../Sources/Utilities/VDU
USB      := ../../Sources/HWSupport/USB
MODULES  := $(FILESW)/$(WORK)/FileSwitch $(RESFS)/$(WORK)/ResourceFS \
            $(MSGTRANS)/$(WORK)/MessageTrans $(RAMFS)/$(WORK)/RAMFS \
            $(TERMINAL)/$(WORK)/Terminal $(VDU)/$(WORK)/VDU \
            $(DEBUGGER)/$(WORK)/Debugger $(USB)/$(WORK)/USB \
            $(KERNEL)/test/$(WORK)/TestLegacy $(KERNEL)/test/$(WORK)/TestSMP \
            $(KERNEL)/test/$(WORK)/TestApp

components:
	@$(MAKE) -s -C $(TOOLS)
	@$(MAKE) -s -C $(KERNEL)
	@$(MAKE) -s -C $(KERNEL)/test
	@$(MAKE) -s -C $(FILESW)
	@$(MAKE) -s -C $(RESFS)
	@$(MAKE) -s -C $(MSGTRANS)
	@$(MAKE) -s -C $(RAMFS)
	@$(MAKE) -s -C $(TERMINAL)
	@$(MAKE) -s -C $(VDU)
	@$(MAKE) -s -C $(USB)
	@$(MAKE) -s -C $(DEBUGGER)
	@$(MAKE) -s -C $(HAL)

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)

# $(WORK)/test-<name>/kernel8.img for each fault test.
$(WORK)/test-kernel-%/kernel8.img: components
	@$(MAKE) -s -C $(KERNEL) TEST_FAULT=$*
	@mkdir -p $(dir $@)
	@$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 \
	            $(KERNEL)/$(WORK)/test-$*/kernel.elf@$(KOFFSET) -m $(MODULES) > /dev/null

$(WORK)/test-hal-%/kernel8.img: components
	@$(MAKE) -s -C $(HAL) TEST_FAULT=$*
	@mkdir -p $(dir $@)
	@$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/test-$*/hal.elf@0 \
	            $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) -m $(MODULES) > /dev/null

run: $(IMAGE)
	$(QEMU) $(QEMUARGS) -kernel $(IMAGE) -serial mon:stdio

test: $(IMAGE) $(foreach t,$(FAULT_TESTS),$(WORK)/test-$(t)/kernel8.img)
	@$(MAKE) -s -C $(KERNEL) reference-check
	@TIMEOUT=600 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(IMAGE) test/boot.expected \
	  test/boot.input
	@QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(IMAGE) test/escape.pattern \
	  test/escape.input
	# The USB keyboard and mouse, which cannot be worked down the serial
	# line: the input switches to QEMU's monitor (Ctrl-A c) and presses
	# keys and moves the mouse on the emulated ones, then switches back and
	# asks the OS what it saw (*Echo, *USBInfo).
	@MONITOR=1 TIMEOUT=300 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(IMAGE) \
	  test/devices.pattern test/devices.input
	@set -e; for t in $(FAULT_TESTS); do \
	  QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(WORK)/test-$$t/kernel8.img \
	    test/$$t.pattern; \
	done

clean:
	rm -rf $(WORK)
