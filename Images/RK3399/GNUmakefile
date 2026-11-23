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

# Where booti leaves the image: kernel_addr_r rounded down to 2 MB, &2000000
# in U-Boot since 2024 and in older ones (&2080000 rounds to it); the
# kernel goes OS_IMAGE_OFFSET after the HAL (Kernel h.halapi).
BASE     := 0x2000000
KOFFSET  := 0x40000

# The ROM modules, in Images.BCM2837's order, without the Pi's drivers
# (BCMVideo, VideoCore, PCI, VCHIQ, V3D, the sound modules, USB,
# DisplayLink, Wi-Fi, Bluetooth, SDCard, GPIO, TryBoot), without the
# network servers and DHCP, which have no interface to use yet, and
# without Desktop, WimpDemo and WaylandServer, so that the machine stops
# at the * prompt, on the serial port: milestone 1 has no display
# (Doc.Plans.PinebookPro 6).
FILESW   := ../../Sources/FileSys/FileSwitch
RESFS    := ../../Sources/FileSys/ResourceFS
RESFILER := ../../Sources/FileSys/ResFiler
MSGTRANS := ../../Sources/Internat/MsgTrans
TERRMGR  := ../../Sources/Internat/Territory/TerritoryManager
TERRUK   := ../../Sources/Internat/Territory/TerritoryModule
RAMFS    := ../../Sources/FileSys/RAMFS
PIPEFS   := ../../Sources/FileSys/PipeFS
PROCFS   := ../../Sources/FileSys/ProcFS
FREE     := ../../Sources/Desktop/Free
DEBUGGER := ../../Sources/Programmer/Debugger
REMOTEDBG := ../../Sources/Programmer/RemoteDebug
OBEY     := ../../Sources/Programmer/Obey
BOOTCMDS := ../../Sources/Programmer/BootCmds
USERS    := ../../Sources/Programmer/Users
SQUASH   := ../../Sources/Programmer/Squash
TRANSLATOR := ../../Sources/Programmer/Translator
TERMINAL := ../../Sources/Utilities/Terminal
DASH     := ../../Sources/Utilities/Dash
LINUXSS  := ../../Sources/Linux/LinuxSubsystem
VDU      := ../../Sources/Video/Render/VDU
SPREXTEND := ../../Sources/Video/Render/SprExtend
HOURGLASS := ../../Sources/Video/Render/Hourglass
SCRBLANK := ../../Sources/Video/Render/ScrBlank
SCRMODES := ../../Sources/Video/UserI/ScrModes
COLOURS  := ../../Sources/Video/Render/Colours
DRAW     := ../../Sources/Video/Render/Draw
FONTS    := ../../Sources/Video/Render/Fonts/FontManager
WIMP     := ../../Sources/Desktop/Wimp
DRAGASPR := ../../Sources/Desktop/DragASprite
DRAGANOBJ := ../../Sources/Desktop/DragAnObject
TASKWIN  := ../../Sources/Desktop/TaskWindow
FILER    := ../../Sources/Desktop/Filer
FILERSWIS := ../../Sources/Desktop/FilerSWIs
FILERACT := ../../Sources/Desktop/FilerAct
SHELLCLI := ../../Sources/Desktop/ShellCLI
SWITCHER := ../../Sources/Desktop/Switcher
PINBOARD := ../../Sources/Desktop/Pinboard
WINDOWSCROLL := ../../Sources/Desktop/WindowScroll
DISPLAY  := ../../Sources/Video/UserI/Display
DRAWFILE := ../../Sources/Video/Render/DrawFile
INTERNET := ../../Sources/Networking/Internet
RESOLVER := ../../Sources/Networking/Resolver
MIMEMAP  := ../../Sources/Networking/MimeMap
FatFS    := ../../Sources/FileSys/FatFS
NTFS     := ../../Sources/FileSys/NTFS
ADFS     := ../../Sources/FileSys/ADFS
# 23/11/2026 (tpbp3): PCI's memory SWIs (PCI_RAMAlloc, contiguous and
# uncached, no PCI bus), then USB with its EHCI and OHCI drivers for the
# keyboard, touchpad and USB ports (Doc.Plans.PinebookPro M5).
PCI      := ../../Sources/HWSupport/PCI
USB      := ../../Sources/HWSupport/USB
# The wireless chip on SDIO0 (DesignWare host, c.sdiodw).
WIFI     := ../../Sources/Networking/WiFi
# The battery, charger and power key (HAL_BMU), PortableHAL's SWIs.
PORTABLE := ../../Sources/HWSupport/Portable
# The sound system as on the Pi (Images.BCM2837), with RKSound (I2S1, the
# ES8316 and the PL330, HAL_Audio) as its one controller in place of
# HDMIAudio and BCMSound; SharedSound and SoundStream above it.
SOUND    := ../../Sources/HWSupport/Sound
SOUNDLIST := RKSound SoundDMA SoundControl SoundChannels SoundScheduler WaveSynth StringLib \
             Percussion SharedSound SoundStream
SOUNDMODS := $(foreach m,$(SOUNDLIST),$(SOUND)/$(m)/$(WORK)/$(m))

MODULES  := $(FILESW)/$(WORK)/FileSwitch $(RESFS)/$(WORK)/ResourceFS \
            $(MSGTRANS)/$(WORK)/MessageTrans $(TERRMGR)/$(WORK)/TerritoryManager $(TERRUK)/$(WORK)/UK \
            $(RAMFS)/$(WORK)/RAMFS $(PIPEFS)/$(WORK)/PipeFS $(PROCFS)/$(WORK)/ProcFS $(FREE)/$(WORK)/Free \
            $(OBEY)/$(WORK)/Obey $(BOOTCMDS)/$(WORK)/BootCmds $(USERS)/$(WORK)/Users $(SQUASH)/$(WORK)/Squash \
            $(TRANSLATOR)/$(WORK)/Translator $(LINUXSS)/$(WORK)/LinuxSubsystem \
            $(TERMINAL)/$(WORK)/Terminal $(DASH)/$(WORK)/Dash $(VDU)/$(WORK)/VDU $(SPREXTEND)/$(WORK)/SprExtend \
            $(HOURGLASS)/$(WORK)/Hourglass $(SCRBLANK)/$(WORK)/ScreenBlanker $(SCRMODES)/$(WORK)/ScreenModes \
            $(COLOURS)/$(WORK)/ColourTrans $(DRAW)/$(WORK)/Draw $(FONTS)/$(WORK)/FontManager \
            $(WIMP)/$(WORK)/Wimp $(DRAGASPR)/$(WORK)/DragASprite \
            $(DRAGANOBJ)/$(WORK)/DragAnObject $(TASKWIN)/$(WORK)/TaskWindow \
            $(FILER)/$(WORK)/Filer $(FILERSWIS)/$(WORK)/FilerSWIs $(FILERACT)/$(WORK)/FilerAct $(RESFILER)/$(WORK)/ResFiler \
            $(SWITCHER)/$(WORK)/Switcher \
            $(PINBOARD)/$(WORK)/Pinboard $(WINDOWSCROLL)/$(WORK)/WindowScroll $(SHELLCLI)/$(WORK)/ShellCLI $(DISPLAY)/$(WORK)/Display \
            $(DEBUGGER)/$(WORK)/Debugger $(REMOTEDBG)/$(WORK)/RemoteDebug \
            $(DRAWFILE)/$(WORK)/DrawFile \
            $(INTERNET)/$(WORK)/Internet $(RESOLVER)/$(WORK)/Resolver $(MIMEMAP)/$(WORK)/MimeMap \
            $(FatFS)/$(WORK)/FatFS $(NTFS)/$(WORK)/NTFS $(ADFS)/$(WORK)/ADFS \
            $(PCI)/$(WORK)/PCI $(USB)/$(WORK)/USB $(WIFI)/$(WORK)/WiFi $(PORTABLE)/$(WORK)/Portable \
            $(SOUNDMODS) \
            $(KERNEL)/test/$(WORK)/TestLegacy $(KERNEL)/test/$(WORK)/TestSMP

COMPONENTS := $(TOOLS) $(KERNEL) $(KERNEL)/test $(FILESW) $(RESFS) $(MSGTRANS) $(TERRMGR) \
              $(TERRUK) $(RAMFS) $(PIPEFS) $(PROCFS) $(FREE) $(OBEY) $(BOOTCMDS) $(USERS) \
              $(SQUASH) $(TRANSLATOR) $(TERMINAL) $(DASH) $(LINUXSS) $(VDU) $(SPREXTEND) \
              $(HOURGLASS) $(SCRBLANK) $(SCRMODES) $(COLOURS) $(DRAW) $(FONTS) $(WIMP) \
              $(DRAGASPR) $(DRAGANOBJ) $(TASKWIN) $(FILER) $(FILERSWIS) $(FILERACT) $(RESFILER) \
              $(SWITCHER) $(PINBOARD) $(WINDOWSCROLL) $(SHELLCLI) $(DISPLAY) $(DRAWFILE) \
              $(INTERNET) $(RESOLVER) $(MIMEMAP) $(FatFS) $(NTFS) $(ADFS) $(DEBUGGER) \
              $(REMOTEDBG) $(PCI) $(USB) $(WIFI) $(PORTABLE) \
              $(foreach m,$(SOUNDLIST),$(SOUND)/$(m)) $(HAL)

.PHONY: all components card clean

all: $(IMAGE)

components:
	@for c in $(COMPONENTS); do $(MAKE) -s -C $$c || exit 1; done

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@

# The SD card (Tools.rk3399 mkcard): gmake card [CARD_VERSION=<v>] [CARD_SIZE=<MiB>]
CARD_VERSION ?= m1
CARD_SIZE    ?= 256
CARD     := $(WORK)/RiscOS-64-pbp-$(CARD_VERSION)-$(shell date +%d%m%Y).img
card: $(IMAGE)
	python3 -I $(TOOLS)/rk3399/mkcard --image $(IMAGE) --script boot.cmd --txt riscos.txt \
	  --uboot uboot --size $(CARD_SIZE) --out $(CARD)

clean:
	rm -rf $(WORK)
