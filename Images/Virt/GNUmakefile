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
# The OS image for virtual machines (QEMU -M virt, KVM): work/Image, run with
# QEMU's -kernel (Doc.Plans.Hypervisor 7; Tools/qemu/rq --machine virt).
#
#   gmake          build what it needs, then work/Image
#   gmake clean
#
# The kernel and the portable modules are the other images'; what differs is
# the HAL (HAL_Virt) and the drivers, which are virtio's.  The modules grow
# with Phase 1 of the plan: this list is what each step has proved.

include ../../Tools/mk/aarch64.mk

ROOT     := ../..
TOOLS    := $(ROOT)/Tools
HAL      := $(ROOT)/Sources/HAL/HAL_Virt
KERNEL   := $(ROOT)/Sources/Kernel
WORK     := work
IMAGE    := $(WORK)/Image
ROMLINK  := $(TOOLS)/$(WORK)/bin/romlink

# Where the image runs: QEMU virt's RAM starts at &40000000, and -kernel
# puts an arm64 Image at the RAM base + its header's text_offset (&80000).
BASE     := 0x40080000
KOFFSET  := 0x80000   # Kernel h.halapi OS_IMAGE_OFFSET

S := ../../Sources
# Directory and module file name of each ROM module, in ROM order.
MODS := \
  FileSys/FileSwitch:FileSwitch FileSys/ResourceFS:ResourceFS Internat/MsgTrans:MessageTrans \
  Internat/Territory/TerritoryManager:TerritoryManager Internat/Territory/TerritoryModule:UK \
  FileSys/RAMFS:RAMFS FileSys/PipeFS:PipeFS FileSys/ProcFS:ProcFS Programmer/Obey:Obey \
  Programmer/BootCmds:BootCmds FileSys/FSExtend:FSExtend FileSys/FSXDemo:FSXDemo Utilities/Terminal:Terminal Programmer/Debugger:Debugger \
  HWSupport/PCI:PCI HWSupport/VirtioBlk:VirtioBlk HWSupport/StartOrder:VirtStart FileSys/FatFS:FatFS FileSys/ADFS:ADFS \
  HWSupport/VirtioNet:VirtioNet HWSupport/VirtioInput:VirtioInput Networking/Internet:Internet Networking/DHCP:DHCP Networking/Resolver:Resolver Programmer/RemoteDebug:RemoteDebug \
  Video/Render/VDU:VDU Video/Render/SprExtend:SprExtend Video/Render/Hourglass:Hourglass \
  Video/Render/ScrBlank:ScreenBlanker Video/UserI/ScrModes:ScreenModes Video/HWSupport/RKVideo:RKVideo \
  Video/Render/CPUEngine:CPUEngine Video/Render/Colours:ColourTrans Video/Render/Draw:Draw Video/Render/Fonts/FontManager:FontManager \
  Desktop/Wimp:Wimp Desktop/DragASprite:DragASprite Desktop/DragAnObject:DragAnObject \
  Desktop/TaskWindow:TaskWindow Desktop/Filer:Filer Desktop/FilerSWIs:FilerSWIs Desktop/FilerAct:FilerAct Desktop/Bin:Bin \
  FileSys/ResFiler:ResFiler Desktop/Switcher:Switcher Desktop/Pinboard:Pinboard Desktop/WindowScroll:WindowScroll \
  Desktop/ShellCLI:ShellCLI Video/UserI/Display:Display Video/UserI/Picker:ColourPicker Desktop/Notify:Notify Desktop/AI:AI \
  Desktop/Desktop:Desktop Kernel/test:TestLegacy Kernel/test:TestSMP Desktop/CrashRep:CrashReports \
  Utilities/LineEditor:LineEditor

MODDIRS  := $(foreach m,$(MODS),$(S)/$(word 1,$(subst :, ,$(m))))
MODULES  := $(foreach m,$(MODS),$(S)/$(word 1,$(subst :, ,$(m)))/$(WORK)/$(word 2,$(subst :, ,$(m))))
COMPONENTS := $(TOOLS) $(KERNEL) $(MODDIRS) $(HAL)

.PHONY: all components clean

all: $(IMAGE)

components:
	@for c in $(COMPONENTS); do $(MAKE) -s -C $$c || exit 1; done

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@

clean:
	rm -rf $(WORK)
