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

# Where the firmware loads kernel8.img; the kernel goes after the HAL
# (Kernel Docs.HAL.Entries, and h.halapi).  192 KB of room: the HAL needs
# a page the VideoCore can read for the pointer's pixels, and 64 KB left
# it a few hundred bytes short (HAL c.mailbox, the spare page); 96 KB ran
# out when the HVS planes (c.hvs) and the pointer lock came together
# (06/11: the HAL ran to &18A70), and 128 KB when the HAL came to drive
# HDMI itself (06/11: &224A0); 256 KB when the window planes, HDMI audio
# and the Wi-Fi and Bluetooth bring-up came together (08/11: &304E0).
BASE     := 0x80000
KOFFSET  := 0x80000   # Kernel h.halapi OS_IMAGE_OFFSET

QEMU     ?= qemu-system-aarch64
# A keyboard and a mouse, because the board has them: the SoC's one USB
# port has a hub soldered to it with everything else behind that, and
# QEMU builds the same shape as soon as a second device is asked for.
# Without them the USB driver would find an empty port and the boot log
# would never show enumeration working.
# The console is the mini UART on GPIO 14 and 15 (HAL c.uart), which QEMU
# makes its second serial port; "-serial null" takes the first (the PL011,
# which the board gives to Bluetooth), so that the -serial the tests and
# "gmake run" add after this is the console.  Without it the boot is silent.
QEMUARGS := -M raspi3b -display none -serial null -device usb-kbd -device usb-mouse

# The tests: the normal boot (test/boot.expected), and a test build for each
# fault (test/<name>.pattern), which pairs a HAL or kernel built with
# TEST_FAULT with the normal build of the other.
KERNEL_FAULTS := brk undefined alignment null readonly noexec nonx baderror svcimm overflow modwrite rmaexec
HAL_FAULTS    := alignment
FAULT_TESTS   := $(addprefix kernel-,$(KERNEL_FAULTS)) $(addprefix hal-,$(HAL_FAULTS))

.PHONY: all run test clean image

all: $(IMAGE) boot

BOARD    := BCM2837


# The Pi 3's own drivers, in Images/Common.mk's slots (the generic modules
# and their order are Common.mk's, the same on every board):
# BCMVideo, the display, and VideoCore, *HVS and its reports on it.
BOARD_DISPLAY := Video/HWSupport/BCMVideo:BCMVideo Video/HWSupport/VideoCore:VideoCore
# VCHIQ, the VideoCore's message queues (5.30's BCM2835 ROM order: PCI,
# VCHIQ), then V3D, the 3D block for programs (Linux's vc4 kernel side), and
# the VideoCore's decode and encode engines through MMAL, which VideoDecode
# and VideoEncode (Common.mk) find (Doc.Plans.VideoEngines).
BOARD_GPU := HWSupport/VCHIQ:VCHIQ Video/HWSupport/V3D:V3D \
             Video/HWSupport/VDecMMAL:VDecMMAL Video/HWSupport/VEncMMAL:VEncMMAL
# HDMIAudio (the monitor, through the HAL's HDMI encoder) first, then
# PCMSound (a DAC on the header's I2S, where cmdline.txt names one: as
# RP1Sound on the Pi 5), then BCMSound (the jack, VCHIQ's "AUDS" service):
# SoundDMA tries the oldest first, so the monitor is used when it takes
# audio, a DAC when one is fitted, and the jack otherwise.
BOARD_SOUND := HWSupport/Sound/HDMIAudio:HDMIAudio HWSupport/Sound/PCMSound:PCMSound \
               HWSupport/Sound/BCMSound:BCMSound
BOARD_NET :=
# The start-up order (OS_BootOrder, Doc.Interface.BootDevices 3).
BOARD_LATE := HWSupport/StartOrder:BCM2837Start
# MMAL (*MMALDecode) is *RMLoaded for a decode; TryBoot is loaded from the
# card.
BOARD_BUILD := HWSupport/MMAL:MMAL Programmer/TryBoot:TryBoot

include ../Common.mk

# What the later rules name.
DESKTOP  := $(S)/Desktop/Desktop
CLIB     := $(S)/Lib/CLib

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL_ELF)@$(KOFFSET) \
	           -m $(MODULES)
	@python3 -I $(ROOT)/Tools/parity --root $(ROOT) --board $(BOARD) --modules-only


# The same ROM without the Desktop module, for the tests that drive the *
# prompt.  Those type a hundred commands at it and check every line that
# comes back; a desktop started on top of the prompt is not part of what
# they are testing, and it writes to the same console.  The shipped image
# boots into the desktop; this one has no *Desktop to run, so it stops at
# the prompt.
MODULES_NO_DESKTOP := $(filter-out $(DESKTOP)/$(WORK)/Desktop,$(MODULES))

# Its kernel runs every boot self-test (BOOT_SELFTESTS=1, Common.mk), which
# test/boot.expected checks line by line; the shipped image makes only the
# kernel's minimum checks.
$(WORK)/test-prompt/kernel8.img: components
	@$(MAKE) -s -C $(KERNEL) BOOT_SELFTESTS=1
	@mkdir -p $(dir $@)
	@$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 \
	            $(KERNEL_FULL_ELF)@$(KOFFSET) -m $(MODULES_NO_DESKTOP) > /dev/null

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
	            $(KERNEL_ELF)@$(KOFFSET) -m $(MODULES) > /dev/null

# The Pi image (CardImage 2.1): one card for the Pi 3B, 3B+ and Pi 5, from
# Tools.pi.mkimage.list: work/RiscOS-64-<version>-pi-<DDMMYYYY>.img and
# .img.xz (Doc.Testing.CardImage); Images.BCM2712's "gmake image" makes the
# same, after its own kernel, which partition 1 carries beside this one's.
# gmake image [CARD_VERSION=<v>] [CARD_SIZE=<MiB>] [DEV=1] [FAT=1] [RELEASE=1]
# DEV=1: a development card (Tools/card/dev laid over; "-dev-" in its name).
# FAT=1: a FAT32 HardDisc a PC can read (development only); the release
# HardDisc is ADFS G (decision 1), which keeps owners and modes.
# RELEASE=1: a pending part (the ports' build not run, the Pi 5's kernel not
# built) fails the image (Tools.cardcheck --release).
# CARD_SIZE 7200: laid out for an 8 GB card, the smallest supported (Andy,
# 09/12/2026).  The card's parts built outside the image (the App Store,
# !UnixGUI and Apps.Linux, the SDK: Tools.card.mkparts) come first, and
# mkimage ends by running Tools.cardcheck on the finished image: a part the
# ports' long build has not made is PENDING and fails the build unless
# CARD_ALLOW_PENDING=1.
CARD_VERSION ?= dev
CARD_SIZE    ?= 7200
# The card's first partition's own files: none built here (Tools.pi.mkimage
# takes the firmware, config.txt and the image) (Images.ReadMe "allboards").
cardfiles: $(IMAGE)

CARD_NAME    := RiscOS-64-$(CARD_VERSION)-$(if $(DEV),dev-)pi-$(shell date +%d%m%Y).img
image: all
	bash ../../Tools/card/mkparts
	python3 ../../Tools/pi/mkimage --version $(CARD_VERSION) --size $(CARD_SIZE) \
	  $(if $(FAT),,--g) $(if $(DEV),--dev ../../Tools/card/dev) $(if $(RELEASE),--release) \
	  --out $(WORK)/$(CARD_NAME)

run: $(IMAGE)
	$(QEMU) $(QEMUARGS) -kernel $(IMAGE) -serial mon:stdio

test: $(IMAGE) $(WORK)/test-prompt/kernel8.img \
      $(foreach t,$(FAULT_TESTS),$(WORK)/test-$(t)/kernel8.img)
	@$(MAKE) -s -C $(KERNEL) reference-check
	@TIMEOUT=600 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot \
	  $(WORK)/test-prompt/kernel8.img test/boot.expected test/boot.input
	@QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot \
	  $(WORK)/test-prompt/kernel8.img test/escape.pattern test/escape.input
	# vfork and exec of a dynamic program (TestPIE, through TestInterp at
	# 4 GB) by two tasks at once, each with threads writing memory: a
	# parent must wait for its own child's exec, not any task's (Kernel
	# c.process, process_vfork_wait; the Pi 5's stop of 22/12/2026).  The
	# boot's self-tests are the boot test's, so not run again here.
	@TIMEOUT=900 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) -append selftest=off" sh test/boot \
	  $(WORK)/test-prompt/kernel8.img test/vfork.pattern test/vfork.input
	# The USB keyboard and mouse, which cannot be worked down the serial
	# line: the input switches to QEMU's monitor (Ctrl-A c) and presses
	# keys and moves the mouse on the emulated ones, then switches back and
	# asks the OS what it saw (*Echo, *USBInfo).
	@MONITOR=1 TIMEOUT=300 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(WORK)/test-prompt/kernel8.img \
	  test/devices.pattern test/devices.input
	# The discs: an SD card with a FAT16 volume on it, made here rather
	# than by the host's tools so that the same image comes out on any
	# machine.  It is read through the SD driver, the block layer, the
	# partition table, the FatFS driver, the VFS core and FileSwitch, and a
	# real program is run off it.
	@python3 test/mkcard $(WORK)/card.img $(KERNEL)/test/$(WORK)/TestProg > /dev/null
	@TIMEOUT=400 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
	  -drive file=$(WORK)/card.img,if=sd,format=raw" sh test/boot $(WORK)/test-prompt/kernel8.img \
	  test/fatfs.pattern test/fatfs.input
	# The card the OS has just written to, read back by something that is
	# not the OS: our reader agreeing with our writer proves only that they
	# agree with each other.
	@python3 test/checkcard $(WORK)/card.img
	# The boot: the same card with a !Boot on it, booted by the shipped
	# image rather than the one without a desktop, so that what is tested
	# is the whole of it: the configuration read back from
	# !Boot.Loader.CMOS, !Boot run by the kernel's boot action because the
	# machine is configured to boot, Obey running its lines, and Desktop
	# at the end of it starting the desktop (Doc.Interface.Boot).  Then
	# *SelfTest at the kernel's prompt with the desktop up, which is the
	# only place the font self-test's check that Message_FontChanged
	# redraws the screen can run (Kernel c.testfont); the pattern asks for
	# that self-test's line only.  A whole *SelfTest with the desktop up
	# took 7 to 12 minutes in QEMU (23/12/2026) after 3 or 4 of the boot
	# and the lines before it: 25 minutes.
	@python3 test/mkcard $(WORK)/bootcard.img $(KERNEL)/test/$(WORK)/TestProg --boot > /dev/null
	@TIMEOUT=1500 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
	  -drive file=$(WORK)/bootcard.img,if=sd,format=raw" sh test/boot $(IMAGE) \
	  test/bootcard.pattern test/bootcard.input
	# The same again on exFAT, which is the other format the one module
	# reads and writes: a different table, a different way of saying what
	# is free, and entry sets instead of entries.
	@python3 test/mkexcard $(WORK)/excard.img $(KERNEL)/test/$(WORK)/TestProg > /dev/null
	@TIMEOUT=400 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
	  -drive file=$(WORK)/excard.img,if=sd,format=raw" sh test/boot $(WORK)/test-prompt/kernel8.img \
	  test/exfat.pattern test/exfat.input
	@python3 test/checkexcard $(WORK)/excard.img
	# ADFS, which is RISC OS's own, in the four shapes that cover it: an
	# old map with old directories (L), a new zoned map with new ones (E),
	# big directories (E+), and this system's own G (Doc.Interface.Discs).
	# Each disc is made here, written to by a program through the C
	# library, and then read back on the host by something that is not this
	# operating system.
	@set -e; for f in L:adfsl E:adfse EX:adfsx G:adfsg; do \
	  fmt=$${f%%:*}; img=$${f##*:}; \
	  python3 test/mkadfs $(WORK)/$$img.img $$fmt $(KERNEL)/test/$(WORK)/TestProg \
	    > /dev/null; \
	  TIMEOUT=400 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
	    -drive file=$(WORK)/$$img.img,if=sd,format=raw" sh test/boot $(WORK)/test-prompt/kernel8.img \
	    test/adfs-$$fmt.pattern test/adfs-$$fmt.input; \
	  python3 test/checkadfs $(WORK)/$$img.img $$fmt; \
	done
	# CDFS (Doc.Interface.Discs, "Optical discs"): an ISO image made here,
	# as the disc in a USB CD-ROM drive (QEMU's usb-bot with a scsi-cd: SCSI
	# MMC, 2048-byte sectors, READ TOC), mounted, read, listed by
	# *CDDevices, and ejected.  Needs genisoimage on the host.
	@rm -rf $(WORK)/cdtree && mkdir -p $(WORK)/cdtree/Dir && \
	  printf "This disc was made on the host for RiscOS-64's CDFS test.\n" \
	    > $(WORK)/cdtree/ReadMe.txt && printf 'prog' > $(WORK)/cdtree/Prog,ff8 && \
	  head -c 100000 /dev/zero > $(WORK)/cdtree/Dir/Zeros && \
	  genisoimage -quiet -R -J -V RISCOS64CD -o $(WORK)/cdfs.iso $(WORK)/cdtree
	@TIMEOUT=400 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
	  -drive if=none,id=cd,file=$(WORK)/cdfs.iso,format=raw,media=cdrom,readonly=on \
	  -device usb-bot,id=bot -device scsi-cd,bus=bot.0,drive=cd" sh test/boot \
	  $(WORK)/test-prompt/kernel8.img test/cdfs.pattern test/cdfs.input
	@set -e; for t in $(FAULT_TESTS); do \
	  QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(WORK)/test-$$t/kernel8.img \
	    test/$$t.pattern; \
	done

clean:
	rm -rf $(WORK)
