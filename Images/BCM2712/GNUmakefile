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

# The QEMU smoke ROM (milestone 1): the serial console and the * prompt,
# the hardware-independent part of the Pi's, as the Pinebook's M1 was.
S := ../../Sources
MODS_M1 := \
  FileSys/FileSwitch:FileSwitch FileSys/ResourceFS:ResourceFS Internat/MsgTrans:MessageTrans \
  Internat/Territory/TerritoryManager:TerritoryManager Internat/Territory/TerritoryModule:UK \
  FileSys/RAMFS:RAMFS FileSys/PipeFS:PipeFS FileSys/ProcFS:ProcFS Desktop/Free:Free \
  Programmer/Obey:Obey Programmer/BootCmds:BootCmds Programmer/Users:Users \
  Programmer/Squash:Squash Programmer/Translator:Translator \
  Utilities/Terminal:Terminal Utilities/Dash:Dash \
  Video/Render/VDU:VDU Video/Render/SprExtend:SprExtend Video/Render/Hourglass:Hourglass \
  Video/Render/ScrBlank:ScreenBlanker Video/UserI/ScrModes:ScreenModes \
  Video/Render/Colours:ColourTrans Video/Render/Draw:Draw Video/Render/Fonts/FontManager:FontManager \
  Programmer/Debugger:Debugger FileSys/FatFS:FatFS FileSys/ADFS:ADFS

# The Pi 5's ROM (Doc.Plans.RaspberryPi5 6, phase 2): the above, the desktop
# on the firmware's framestore (as the Virt image runs its desktop), RP1's
# USB, the SD card, the RTC (Portable), GPIO, the CPU clock and the fan
# (CPUPerf, HAL c.cpuperf), and networking: Ethernet (EtherGEM), and Wi-Fi
# then Bluetooth, the two halves of the CYW43455, in Linux's order as on the
# Pi 3 (Images.BCM2837), all before the stack; and the sound system as the
# Pi 3's (Images.BCM2837 SOUNDMODS) less BCMSound (the Pi 5 has no jack):
# HDMIAudio on a port the firmware runs (HAL c.hdmiaudio, dma40), RP1Sound
# on the header's I2S where an overlay or a boot word names a codec (HAL
# c.audio; without one it refuses to start, a line in the log), SoundDMA
# to SoundStream, which PulseAudio and SDL programs play through.  SoundDMA
# tries the device enumerated last first, so RP1Sound before HDMIAudio.
# PCI and NVMe: an NVMe SSD on an M.2 HAT, on pcie1 through the HAL's own
# driver (Doc.Plans.Pi5PCIe).
# First LinuxSubsystem, static Linux programs as on the Pi 3 (Images.BCM2837;
# the kernel's subsystem self-test runs one through it).  Then BCMVideo built
# for the Pi 5 (Video.HWSupport.BCM2712Video, Doc.Plans.Pi5Display 5.2): with
# the HAL's own display ("display=hvs" in cmdline5.txt) it changes modes;
# otherwise it drives the firmware's framestore at the firmware's one mode,
# as the Pi 3's does without GPU mode changes; and
# VideoCore for *HVS, *HVS Check, *HVSDump and *HVSVideo on it (each asks
# the HAL, and says so when the firmware has the display); and
# HDMI1Display, HDMI 1 as a further display when the HAL has taken it
# (config-pi5.txt's max_framebuffers=2 and hdmi_force_hotplug:1=1, commented
# out by default, with display=hvs), which otherwise refuses to start with one line saying why.
MODS_DESKTOP := \
  Linux/LinuxSubsystem:LinuxSubsystem \
  Video/HWSupport/BCM2712Video:BCMVideo Video/HWSupport/VideoCore:VideoCore \
  Video/HWSupport/HDMI1Display:HDMI1Display \
  Desktop/Wimp:Wimp Desktop/DragASprite:DragASprite Desktop/DragAnObject:DragAnObject \
  Desktop/TaskWindow:TaskWindow Desktop/Filer:Filer Desktop/FilerSWIs:FilerSWIs \
  FileSys/FileIndex:FileIndex Desktop/FilerAct:FilerAct FileSys/ResFiler:ResFiler \
  Desktop/Switcher:Switcher Desktop/Pinboard:Pinboard Desktop/WindowScroll:WindowScroll \
  Desktop/ShellCLI:ShellCLI Video/UserI/Display:Display Video/UserI/Picker:ColourPicker \
  Desktop/Notify:Notify Video/Render/DrawFile:DrawFile Networking/MimeMap:MimeMap \
  HWSupport/PCI:PCI Video/HWSupport/V3D:V3D HWSupport/USB:USB HWSupport/SDCard:SDCard HWSupport/NVMe:NVMe \
  HWSupport/Portable:Portable \
  HWSupport/GPIO:GPIO HWSupport/CPUPerf:CPUPerf \
  Networking/EtherGEM:EtherGEM Networking/WiFi:WiFi HWSupport/Bluetooth:Bluetooth \
  HWSupport/Sound/HDMIAudio:HDMIAudio HWSupport/Sound/RP1Sound:RP1Sound \
  HWSupport/Sound/SoundDMA:SoundDMA \
  HWSupport/Sound/SoundControl:SoundControl HWSupport/Sound/SoundChannels:SoundChannels \
  HWSupport/Sound/SoundScheduler:SoundScheduler HWSupport/Sound/WaveSynth:WaveSynth \
  HWSupport/Sound/StringLib:StringLib HWSupport/Sound/Percussion:Percussion \
  HWSupport/Sound/SharedSound:SharedSound HWSupport/Sound/SoundStream:SoundStream \
  Networking/Internet:Internet Networking/DHCP:DHCP Networking/Resolver:Resolver \
  Programmer/RemoteDebug:RemoteDebug Programmer/TryBoot:TryBoot5 Desktop/Desktop:Desktop
MODS_TEST := Kernel/test:TestLegacy Kernel/test:TestSMP
MODS := $(MODS_M1) $(MODS_DESKTOP) $(MODS_TEST)
MODS_SMOKE := $(MODS_M1) $(MODS_TEST)

MODDIRS  := $(sort $(foreach m,$(MODS),$(S)/$(word 1,$(subst :, ,$(m)))))
modpaths = $(foreach m,$(1),$(S)/$(word 1,$(subst :, ,$(m)))/$(WORK)/$(word 2,$(subst :, ,$(m))))
MODULES  := $(call modpaths,$(MODS))
# VideoDecode for the BCM2712's HEVC block (BOARD=bcm2712, its own work
# directory: Doc.Plans.Pi5GPU 3.7), after PCI, whose PCI_RAMAlloc it uses;
# V3D (above) is the V3D 7.1's driver when HAL_GPU says so (3.1).
VDEC     := $(S)/Video/HWSupport/VideoDecode
MODULES  += $(VDEC)/work-bcm2712/VideoDecode
MODULES_SMOKE := $(call modpaths,$(MODS_SMOKE))
COMPONENTS := $(TOOLS) $(KERNEL) $(MODDIRS)

.PHONY: all components card smoke smoke-image clean

all: $(IMAGE)

components:
	@for c in $(COMPONENTS) $(HAL); do $(MAKE) -s -C $$c || exit 1; done
	@$(MAKE) -s -C $(VDEC) BOARD=bcm2712

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@
	@# At &80000 the image must end well below where the firmware puts the
	@# device tree (&2EFEC300 on 12/12/2026's boots) and its framestores
	@# (&3EC00000 up); the kernel's page bitmap and tables follow the image.
	@# 128 MB is the limit kept to, with room to spare.
	python3 -I $(TOOLS)/pi5/sizecheck $@ 134217728

card: $(IMAGE)
	python3 -I $(TOOLS)/pi5/sizecheck $(IMAGE) 134217728
	python3 -I $(TOOLS)/pi5/mkcard --out $(WORK)/pi5boot --kernel $(IMAGE)

smoke-image: components
	@$(MAKE) -s -C $(HAL) SMOKE=1
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(SMOKEBASE) -o $(SMOKEIMG) $(HAL)/work-smoke/hal.elf@0 \
	           $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) -m $(MODULES_SMOKE)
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
