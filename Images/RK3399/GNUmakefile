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
# The OS image for RK3399 machines, the Pinebook Pro first
# (Doc.Plans.PinebookPro): work/Image, booted by U-Boot's booti, and the
# SD card image for it.  See ReadMe.
#
#   gmake          build what it needs, then work/Image
#   gmake card     and work/RiscOS-64-pbp-<version>-<DDMMYYYY>.img and .img.xz
#   gmake clean
#
# One image for every RK3399 board, the board found at run time from the
# device tree (Doc.Plans.PinebookPro 4).  The kernel and the portable
# modules are the same as Images.BCM2837's; what differs is the HAL and
# the absence of the Pi's own drivers.

include ../../Tools/mk/aarch64.mk

ROOT     := ../..
TOOLS    := $(ROOT)/Tools
HAL      := $(ROOT)/Sources/HAL/HAL_RK3399
KERNEL   := $(ROOT)/Sources/Kernel
WORK     := work
IMAGE    := $(WORK)/Image
ROMLINK  := $(TOOLS)/$(WORK)/bin/romlink

# Where the image runs: kernel_addr_r, &2080000 in the rk3399 U-Boots
# (Debian's u-boot-rockchip 2025.01 binary in uboot/ has it in its default
# environment), where boot.scr loads it.  booti runs an image at
# ALIGN(load - text_offset, 2 MB) + text_offset, rounding up, so the
# header's text_offset (HAL_RK3399 s.start) is &80000 and the image is not
# moved.  The kernel goes OS_IMAGE_OFFSET after the HAL (Kernel h.halapi).
BASE     := 0x2080000
KOFFSET  := 0x80000   # Kernel h.halapi OS_IMAGE_OFFSET

# The RK3399's own drivers, in Images/Common.mk's slots (the generic
# modules and their order are Common.mk's, the same on every board).
BOARD    := RK3399
# RKVideo, the panel U-Boot lit (the HAL's c.video, the VOP), and
# RKDisplayPort, the USB-C DisplayPort link (Doc.Plans.Displays 6.4).
BOARD_DISPLAY := Video/HWSupport/RKVideo:RKVideo Video/HWSupport/RKDisplayPort:RKDisplayPort
# The RGA 2D engine (HAL_Graphics2D), the Mali-T860 as Mesa's DRM render
# node (HAL_GPU; Doc.Plans.GPU), and the decode engines VideoDecode (in
# Common.mk) finds: the VPU's VDPU2 (H.264, MPEG-2, VP8) and rkvdec (HEVC,
# VP9), each through HAL_VideoCodec (Doc.Plans.VideoEngines).  No encode
# engine until the VPU's VEPU2 is driven.
BOARD_GPU := Video/HWSupport/RGA:RGA Video/HWSupport/Panfrost:Panfrost \
             Video/HWSupport/VDecHantro:VDecHantro Video/HWSupport/VDecRKVDEC:VDecRKVDEC
# RKSound: I2S1, the ES8316 and the PL330 (HAL_Audio).
BOARD_SOUND := HWSupport/Sound/RKSound:RKSound
BOARD_NET :=
# *TryBoot through boot.scr (TryBoot's c.rk3399), and the Pinebook Pro
# keyboard and touchpad firmware updater (Doc.Interface.KBFlash), in the ROM
# so that *KBFlash is there for recovery even with !Boot damaged.
# The start-up order (OS_BootOrder, Doc.Interface.BootDevices 3).
BOARD_LATE := Programmer/TryBoot:TryBootRK Programmer/KBFlash:KBFlash HWSupport/StartOrder:RK3399Start
BOARD_BUILD :=

include ../Common.mk

.PHONY: all card clean

all: $(IMAGE) $(WORK)/boot.scr

# boot.scr for an installed card's partition 1 ($.!Boot.Loader on the
# HardDisc, beside Image and CMOS), made and checked by Tools.rk3399.mkcard.
$(WORK)/boot.scr: boot.cmd $(TOOLS)/rk3399/mkcard
	@mkdir -p $(WORK)
	python3 -I $(TOOLS)/rk3399/mkcard --script-only boot.cmd $@

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@
	@python3 -I $(ROOT)/Tools/parity --root $(ROOT) --board $(BOARD) --modules-only

# The card's !Boot and Apps: Common.mk's boot, the same as every board's.

# The SD card (Tools.rk3399 mkcard): gmake card [CARD_VERSION=<v>] [CARD_SIZE=<MiB>]
# Partition 2 is the same HardDisc as the Pi's: Tools/rk3399/card.list
# includes Tools/card/common.list, staged by Tools.pi.mkimage --stage-only.
# CARD_SIZE 7200 is an 8 GB card, the smallest supported (Andy, 09/12/2026).
# The parts built outside the image (Tools.card.mkparts) come first; the
# finished image is checked by Tools.cardcheck against the list, and a part
# the ports' long build has not made is PENDING and fails the card unless
# CARD_ALLOW_PENDING=1.
CARD_VERSION ?= m3
CARD_SIZE    ?= 7200
CARD     := $(WORK)/RiscOS-64-pbp-$(CARD_VERSION)-$(shell date +%d%m%Y).img
# The card's first partition's own files (Images.ReadMe "allboards").
cardfiles: $(IMAGE) $(WORK)/boot.scr

card: $(IMAGE) boot
	bash $(TOOLS)/card/mkparts
	python3 -I $(TOOLS)/pi/mkimage --list $(TOOLS)/rk3399/card.list --var work=Images/RK3399/work \
	  --stage-only $(WORK)/harddisc
	python3 -I $(TOOLS)/rk3399/mkcard --image $(IMAGE) --script boot.cmd --txt riscos.txt \
	  --uboot uboot --size $(CARD_SIZE) --harddisc '$(WORK)/harddisc/2' --out $(CARD)
	python3 -I $(TOOLS)/cardcheck $(CARD) --list $(TOOLS)/rk3399/card.list --var work=Images/RK3399/work \
	  || [ $$? = 2 -a -n "$(CARD_ALLOW_PENDING)" ]

clean:
	rm -rf $(WORK)
