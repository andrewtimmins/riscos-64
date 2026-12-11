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
# BCM2712: the OS image for the Raspberry Pi 5 (Doc.Plans.RaspberryPi5).
# See ReadMe.
#
#   gmake          build the tools, the kernel, the HAL, the modules and
#                  work/kernel_2712.img (for &80000)
#   gmake card     and work/pi5boot/, the files for the card's boot
#                  partition (Tools.pi5.mkcard; nothing is written to a card)
#   gmake smoke    the same ROM with HAL_BCM2712 built for QEMU's -M virt
#                  (GICv2, Cortex-A76, four CPUs, entered at EL2), run to the
#                  * prompt: a check of the generic parts only, never of the
#                  Pi 5's hardware
#   gmake clean

include ../../Tools/mk/aarch64.mk

ROOT     := ../..
TOOLS    := $(ROOT)/Tools
HAL      := $(ROOT)/Sources/HAL/HAL_BCM2712
KERNEL   := $(ROOT)/Sources/Kernel
WORK     := work
IMAGE    := $(WORK)/kernel_2712.img
SMOKEIMG := $(WORK)/smoke.img
ROMLINK  := $(TOOLS)/$(WORK)/bin/romlink

# The firmware loads kernel_2712.img at config.txt's kernel_address, &80000
# (config.txt, [pi5]); TF-A's BL31 is below it (reserved-memory atf@0).
BASE     := 0x80000
KOFFSET  := 0x40000
# QEMU -M virt: RAM from &40000000, the image at text_offset &80000 in it.
SMOKEBASE := 0x40080000

QEMU     ?= qemu-system-aarch64
SMOKEARGS := -M virt,gic-version=2,virtualization=on -cpu cortex-a76 -smp 4 -m 2048 \
             -display none -monitor none -serial stdio -no-reboot

# Milestone 1: the serial console and the * prompt.  The ROM is the
# hardware-independent part of the Pi's, as the Pinebook's M1 was: the VDU
# and render modules (the kernel's self-tests use them) but no display, USB,
# disc, network or sound driver, and no desktop (Doc.Plans.RaspberryPi5 6).
S := ../../Sources
MODS := \
  FileSys/FileSwitch:FileSwitch FileSys/ResourceFS:ResourceFS Internat/MsgTrans:MessageTrans \
  Internat/Territory/TerritoryManager:TerritoryManager Internat/Territory/TerritoryModule:UK \
  FileSys/RAMFS:RAMFS FileSys/PipeFS:PipeFS FileSys/ProcFS:ProcFS Desktop/Free:Free \
  Programmer/Obey:Obey Programmer/BootCmds:BootCmds Programmer/Users:Users \
  Programmer/Squash:Squash Programmer/Translator:Translator \
  Utilities/Terminal:Terminal Utilities/Dash:Dash \
  Video/Render/VDU:VDU Video/Render/SprExtend:SprExtend Video/Render/Hourglass:Hourglass \
  Video/Render/ScrBlank:ScreenBlanker Video/UserI/ScrModes:ScreenModes \
  Video/Render/Colours:ColourTrans Video/Render/Draw:Draw Video/Render/Fonts/FontManager:FontManager \
  Programmer/Debugger:Debugger FileSys/FatFS:FatFS FileSys/ADFS:ADFS \
  Kernel/test:TestLegacy Kernel/test:TestSMP

MODDIRS  := $(sort $(foreach m,$(MODS),$(S)/$(word 1,$(subst :, ,$(m)))))
MODULES  := $(foreach m,$(MODS),$(S)/$(word 1,$(subst :, ,$(m)))/$(WORK)/$(word 2,$(subst :, ,$(m))))
COMPONENTS := $(TOOLS) $(KERNEL) $(MODDIRS)

.PHONY: all components card smoke smoke-image clean

all: $(IMAGE)

components:
	@for c in $(COMPONENTS) $(HAL); do $(MAKE) -s -C $$c || exit 1; done

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@

card: $(IMAGE)
	python3 -I $(TOOLS)/pi5/mkcard --out $(WORK)/pi5boot --kernel $(IMAGE)

smoke-image: components
	@$(MAKE) -s -C $(HAL) SMOKE=1
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(SMOKEBASE) -o $(SMOKEIMG) $(HAL)/work-smoke/hal.elf@0 \
	           $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $(SMOKEIMG)

# The boot, to the * prompt, kept in work/smoke.log; QEMU is stopped after
# SMOKETIME seconds (timeout's exit 124 is the expected end).
SMOKETIME ?= 300
smoke: smoke-image
	@echo "smoke: QEMU $(SMOKEARGS), $(SMOKETIME) s; the log is $(WORK)/smoke.log"
	@timeout $(SMOKETIME) $(QEMU) $(SMOKEARGS) -kernel $(SMOKEIMG) < /dev/null > $(WORK)/smoke.log 2>&1; \
	  s=$$?; [ $$s = 0 -o $$s = 124 ] || { echo "smoke: QEMU ended with $$s"; exit 1; }
	@python3 -I smokecheck $(WORK)/smoke.log

clean:
	rm -rf $(WORK)
