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
KOFFSET  := 0x80000   # Kernel h.halapi OS_IMAGE_OFFSET
# QEMU -M virt: RAM from &40000000, the image at text_offset &80000 in it.
SMOKEBASE := 0x40080000

QEMU     ?= qemu-system-aarch64
SMOKEARGS := -M virt,gic-version=2,virtualization=on -cpu cortex-a76 -smp 4 -m 2048 \
             -display none -monitor none -serial stdio -no-reboot
# The Pi 5's own drivers, in Images/Common.mk's slots (the generic modules
# and their order are Common.mk's, the same on every board).
BOARD    := BCM2712
# BCMVideo built for the Pi 5 (Video.HWSupport.BCM2712Video, Doc.Plans.
# Pi5Display 5.2): with the HAL's own display (the default; "display=fw" in
# cmdline5.txt keeps the firmware's) it changes modes; with display=fw it drives the
# firmware's framestore at the firmware's one mode.  VideoCore for *HVS and its
# reports (each asks the HAL, and says so when the firmware has the
# display).  HDMI1Display, HDMI 1 as a further display when the HAL has
# taken it, which otherwise starts driving nothing, with one line saying why.
BOARD_DISPLAY := Video/HWSupport/BCM2712Video:BCMVideo Video/HWSupport/VideoCore:VideoCore \
                 Video/HWSupport/HDMI1Display:HDMI1Display
# V3D, the V3D 7.1's driver when HAL_GPU says so (Doc.Plans.Pi5GPU 3.1).
# VDecRPIVID, the HEVC block's engine (HAL_VideoCodec, Doc.Plans.
# VideoEngines); H.264 decode and all encoding are Common.mk's software
# engines (VDecSoft, VEncSoft), as the Pi 5 has no block for them.
# RP1Camera, the CAM/DISP connectors' camera engine (HAL_Camera, Camera
# h.camengine), which starts with no camera plugged in (one line in the
# log) and finds one when a program asks for cameras.
BOARD_GPU := Video/HWSupport/V3D:V3D Video/HWSupport/VDecRPIVID:VDecRPIVID \
             HWSupport/RP1Camera:RP1Camera
# HDMIAudio on a port the firmware runs (HAL c.hdmiaudio, dma40), and
# RP1Sound on the header's I2S where an overlay or a boot word names a codec
# (HAL c.audio; without one it starts with no device, a line in the log).  No
# BCMSound: the Pi 5 has no jack.
BOARD_SOUND := HWSupport/Sound/HDMIAudio:HDMIAudio HWSupport/Sound/RP1Sound:RP1Sound
# Ethernet (EtherGEM, RP1's GEM), before Wi-Fi and the stack.
BOARD_NET := Networking/EtherGEM:EtherGEM
# *TryBoot by the firmware's tryboot flag.
# The start-up order (OS_BootOrder, Doc.Interface.BootDevices 3).
BOARD_LATE := Programmer/TryBoot:TryBoot5 HWSupport/StartOrder:BCM2712Start
BOARD_BUILD :=

include ../Common.mk

# The QEMU smoke ROM (milestone 1): the serial console and the * prompt,
# the hardware-independent part of the Pi's, as the Pinebook's M1 was: these
# of the ROM's modules, in its order.
SMOKE_TITLES := FileSwitch ResourceFS MessageTrans TerritoryManager UK RAMFS PipeFS ProcFS Free \
  Obey BootCmds Users Squash Translator Terminal Dash VDU SprExtend Hourglass ScreenBlanker \
  ScreenModes ColourTrans Draw FontManager Debugger FatFS ADFS TestLegacy TestSMP LineEditor
MODULES_SMOKE := $(call modpaths,$(foreach m,$(ROM_LIST),$(if $(filter $(call common_field,$(m),2),$(SMOKE_TITLES)),$(m))))

.PHONY: all card smoke smoke-image clean

all: $(IMAGE)

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL_ELF)@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@
	@# At &80000 the image must end well below where the firmware puts the
	@# device tree (&2EFEC300 on 12/12/2026's boots) and its framestores
	@# (&3EC00000 up); the kernel's page bitmap and tables follow the image.
	@# 128 MB is the limit kept to, with room to spare.
	python3 -I $(TOOLS)/pi5/sizecheck $@ 134217728
	@python3 -I $(ROOT)/Tools/parity --root $(ROOT) --board $(BOARD) --modules-only

# The card's first partition's own files (Images.ReadMe "allboards").
cardfiles: card

card: $(IMAGE)
	python3 -I $(TOOLS)/pi5/sizecheck $(IMAGE) 134217728
	python3 -I $(TOOLS)/pi5/mkcard --out $(WORK)/pi5boot --kernel $(IMAGE)

# The Pi image (CardImage 2.1, decision 3): the Pi 3's and the Pi 5's
# partition 1 and the one HardDisc, made by Images.BCM2837 with this board's
# kernel beside its own; the same arguments (CARD_VERSION, CARD_SIZE, DEV,
# FAT, RELEASE).
image: card
	$(MAKE) -C ../BCM2837 image

smoke-image: components
	@$(MAKE) -s -C $(HAL) SMOKE=1
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(SMOKEBASE) -o $(SMOKEIMG) $(HAL)/work-smoke/hal.elf@0 \
	           $(KERNEL_ELF)@$(KOFFSET) -m $(MODULES_SMOKE)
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
