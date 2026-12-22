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
# Common.mk: what every board's ROM and card share (Doc.Plans.Portability).
#
# One list of the generic modules, in the order they start, for every
# board.  A board's GNUmakefile sets BOARD (its directory's name), ROOT,
# WORK, HAL and KERNEL, and only its own drivers, in the slots below:
#
#   BOARD_DISPLAY  display drivers, after ScreenModes (which must hear
#                  them arrive: Service_DisplayChanged)
#   BOARD_GPU      GPU, 2D engine, video decode and encode drivers, after
#                  PCI, whose PCI_RAMAlloc they take memory from
#   BOARD_SOUND    sound controllers, before SoundDMA, which finds them
#                  (OS_Hardware 4) as it starts
#   BOARD_NET      network controllers, before WiFi, Bluetooth and the
#                  stack, which asks for them (Service_EnumerateNetworkDrivers)
#   BOARD_LATE     the board's own tools (its TryBoot, KBFlash), last
#   BOARD_BUILD    built for the card but not in the ROM
#
# Each entry is Dir:Module[:WorkDir[:MakeArgs]], Dir under Sources: the
# module is Sources/Dir/WorkDir/Module (WorkDir defaults to $(WORK)) and is
# made with "gmake -C Sources/Dir MakeArgs".
#
# A generic module is never dropped from one board's list here or in the
# board's makefile.  Where the hardware truly cannot use it, the board names
# it, with the hardware reason, in Images/Parity.exceptions, and only there:
# it is filtered out below and Tools/parity checks every board against this
# list on each build (Andy, 12/12/2026: "all boards need parity").  Every
# module here starts on any board: where its hardware is absent it starts
# all the same with nothing to drive, says so in one line in the boot log,
# and finds the hardware later where it can come (never a boot error).

# A board's bare "gmake" is its "all", whatever Common.mk defines first.
.DEFAULT_GOAL := all

S := $(ROOT)/Sources

# RISCOS64_HOME and REFERENCE_DIR (RISC OS Open's HardDisc4 5.30, which
# Tools/build/fetchref fetches): what the build takes from outside the tree.
include $(ROOT)/Tools/mk/home.mk

# The boot self-tests (Sources.Kernel GNUmakefile, BOOT_SELFTESTS): 0, the
# default, a kernel that makes only its minimum checks at boot, in every
# board's image; gmake BOOT_SELFTESTS=1 makes the image with the kernel that
# runs every suite again (built in Kernel work/full).  The QEMU test image
# (Images.BCM2837 gmake test) always uses that one (KERNEL_FULL_ELF).
BOOT_SELFTESTS ?= 0
KERNEL_FULL_ELF := $(KERNEL)/work/full/kernel.elf
KERNEL_ELF := $(if $(filter 1,$(BOOT_SELFTESTS)),$(KERNEL_FULL_ELF),$(KERNEL)/work/kernel.elf)

# --- the generic modules, in start order -----------------------------------

# 32-bit RISC OS's ROM order (BuildSys Components.ROOL.BCM2835:37-71):
# FileSwitch, ResourceFS, MessageTrans and the territory, then the filing
# systems (Free before the ones that register with it), the programmer's
# modules, the subsystems, the VDU and its renderers.
COMMON_CORE := \
  FileSys/FileSwitch:FileSwitch FileSys/ResourceFS:ResourceFS Internat/MsgTrans:MessageTrans \
  Internat/Territory/TerritoryManager:TerritoryManager Internat/Territory/TerritoryModule:UK \
  Internat/IntKey:InternationalKeyboard \
  FileSys/RAMFS:RAMFS FileSys/PipeFS:PipeFS FileSys/ProcFS:ProcFS Desktop/Free:Free \
  Programmer/Obey:Obey Programmer/BootCmds:BootCmds Programmer/Users:Users \
  Programmer/Scheduler:Scheduler Programmer/Squash:Squash Programmer/Translator:Translator \
  LinuxSubsystem:LinuxSubsystem WindowsSubsystem:WindowsSubsystem \
  Programmer/Keyring:Keyring FileSys/FSExtend:FSExtend FileSys/FSXDemo:FSXDemo \
  Programmer/DDEUtils:DDEUtils Desktop/SpellCheck:SpellCheck \
  Utilities/Terminal:Terminal Utilities/Dash:Dash \
  Video/Render/VDU:VDU Video/Render/SprExtend:SprExtend Video/Render/Hourglass:Hourglass \
  Video/Render/ScrBlank:ScreenBlanker Video/UserI/ScrModes:ScreenModes

# PCI's memory SWIs (contiguous, uncached memory) on every board, a bus or not.
COMMON_PCI := HWSupport/PCI:PCI

# The software video engines (Doc.Plans.VideoEngines 4): H.264 decode and
# encode on the CPU (OpenH264), which VideoDecode and VideoEncode choose
# only where no hardware engine can.  VIDEO_SOFT_CODECS=0 leaves them out
# of every board alike: for a release image until Andy has decided the
# H.264 patent pool question (Doc.Plans.VideoEngines 4).
VIDEO_SOFT_CODECS ?= 1
COMMON_VIDEO_SOFT := $(if $(filter 1,$(VIDEO_SOFT_CODECS)),Video/HWSupport/VDecSoft:VDecSoft \
                       Video/HWSupport/VEncSoft:VEncSoft)

# The sound system above the controllers, in 5.30's order (SoundDMA_HAL,
# SoundControl, SoundChannels, SoundScheduler, the voices), then SharedSound
# and SoundStream (Doc.Plans.Audio).
COMMON_SOUND := \
  HWSupport/Sound/SoundDMA:SoundDMA HWSupport/Sound/SoundControl:SoundControl \
  HWSupport/Sound/SoundChannels:SoundChannels HWSupport/Sound/SoundScheduler:SoundScheduler \
  HWSupport/Sound/WaveSynth:WaveSynth HWSupport/Sound/StringLib:StringLib \
  HWSupport/Sound/Percussion:Percussion HWSupport/Sound/SharedSound:SharedSound \
  HWSupport/Sound/SoundStream:SoundStream

# The CPU's 2D engine (registered before the Wimp first looks), the
# renderers and the desktop, then USB and what sits on it.
COMMON_DESKTOP := \
  Video/Render/CPUEngine:CPUEngine Video/Render/Colours:ColourTrans Video/Render/Draw:Draw Video/Render/Fonts/FontManager:FontManager \
  Desktop/Wimp:Wimp Desktop/DragASprite:DragASprite Desktop/DragAnObject:DragAnObject \
  Desktop/TaskWindow:TaskWindow Desktop/Filer:Filer Desktop/FilerSWIs:FilerSWIs \
  FileSys/FileIndex:FileIndex Desktop/FilerAct:FilerAct Desktop/Bin:Bin FileSys/ResFiler:ResFiler \
  Desktop/Switcher:Switcher Desktop/Pinboard:Pinboard Desktop/WindowScroll:WindowScroll \
  Desktop/ShellCLI:ShellCLI Video/UserI/Display:Display Video/UserI/Picker:ColourPicker \
  Desktop/Notify:Notify Desktop/AI:AI Desktop/Desktop:Desktop Desktop/Demo:WimpDemo \
  Desktop/WaylandServer:WaylandServer Programmer/Debugger:Debugger \
  Programmer/RemoteDebug:RemoteDebug HWSupport/USB:USB Video/HWSupport/DisplayLink:DisplayLink \
  HWSupport/Camera:Camera

# Wi-Fi, then Bluetooth (the two halves of the same chips, in Linux's order),
# before the stack; printing; the stack, its clients and servers (idle until
# started; AcornURI and OnlineAccounts before CloudFS, which signs in through
# them); the discs and their formats; the kernel's test modules; and
# GPIO, CPUPerf and Portable (which answers CPUPerf's Service_Portable Freeze),
# then the crash reporter (Desktop.CrashRep, OS_CrashLog), and LineEditor
# (OS_ReadLine's editing and history, on ReadLineV), last so that no other
# module's number moves for them.
COMMON_LATE := \
  Networking/WiFi:WiFi HWSupport/Bluetooth:Bluetooth Audio/MIDI:MIDI \
  Video/Render/DrawFile:DrawFile Printing/PDriver:PDriver Printing/PDumperSpt:PDumperSpt \
  Printing/PrintSpool:PrintSpool \
  Networking/Internet:Internet Networking/DHCP:DHCP Networking/Resolver:Resolver \
  Networking/DNSSD:DNSSD \
  Networking/MimeMap:MimeMap Networking/VNCServer:VNCServer Networking/VNCServer:VNCDisplay \
  Networking/SSHServer:SSHServer Networking/RDPServer:RDPServer Networking/ShareFS:ShareFS Networking/NFS:NFS Networking/SMB:SMB \
  Networking/NetPrinters:NetPrinters Networking/Cast:Cast Networking/AcornSSL:AcornSSL \
  Networking/WebDAV:WebDAV Networking/SFTPFS:SFTPFS FileSys/MTPFS:MTPFS \
  Networking/PhoneLink:PhoneLink HWSupport/ADB:ADB HWSupport/Joystick:Joystick \
  Networking/URI:URI Networking/OnlineAccounts:OnlineAccounts \
  Networking/CloudFS:CloudFS Networking/WireGuard:WireGuard \
  HWSupport/SDCard:SDCard HWSupport/NVMe:NVMe HWSupport/AHCI:AHCI FileSys/FatFS:FatFS FileSys/NTFS:NTFS FileSys/CDFS:CDFS \
  FileSys/ExtFS:ExtFS FileSys/UFS:UFS FileSys/Btrfs:Btrfs FileSys/ADFS:ADFS FileSys/ArchiveFS:ArchiveFS \
  HWSupport/RAID:RAID HWSupport/BlockDevices:BlockDevices HWSupport/Crypt:Crypt Kernel/test:TestLegacy Kernel/test:TestSMP \
  HWSupport/GPIO:GPIO HWSupport/CPUPerf:CPUPerf HWSupport/Portable:Portable \
  Desktop/CrashRep:CrashReports Utilities/LineEditor:LineEditor

# Built for the card, not in the ROM: NetTime (loaded by !Boot's TimeSetup,
# as on 5.30), PerfTest (*RMLoaded for a measurement).
COMMON_BUILD := Networking/NetTime:NetTime Utilities/PerfTest:PerfTest

# The video front ends (Doc.Plans.VideoEngines): one build for every board,
# after BOARD_GPU's engine modules (VDec*, VEnc*) and the software ones,
# which they find as HAL devices; a board with no engine has /dev/video10
# say ENODEV.
COMMON_VIDEO := Video/HWSupport/VideoDecode:VideoDecode Video/HWSupport/VideoEncode:VideoEncode

COMMON_ROM := $(COMMON_CORE) $(COMMON_PCI) $(COMMON_VIDEO_SOFT) $(COMMON_VIDEO) $(COMMON_SOUND) \
              $(COMMON_DESKTOP) $(COMMON_LATE)

# --- the exceptions: Images/Parity.exceptions -------------------------------

# "BOARD Module reason": the generic modules this board leaves out.
PARITY_EXCEPTIONS := $(ROOT)/Images/Parity.exceptions
COMMON_EXCEPT := $(shell awk '$$1 == "$(BOARD)" && $$2 !~ /^card:/ { print $$2 }' $(PARITY_EXCEPTIONS) 2>/dev/null)
common_keep = $(foreach m,$(1),$(if $(filter $(word 2,$(subst :, ,$(m))),$(COMMON_EXCEPT)),,$(m)))

# --- the ROM ---------------------------------------------------------------

ROM_LIST := $(call common_keep,$(COMMON_CORE)) $(BOARD_DISPLAY) \
            $(call common_keep,$(COMMON_PCI)) $(BOARD_GPU) $(call common_keep,$(COMMON_VIDEO_SOFT)) \
            $(call common_keep,$(COMMON_VIDEO)) \
            $(BOARD_SOUND) $(call common_keep,$(COMMON_SOUND)) \
            $(call common_keep,$(COMMON_DESKTOP)) $(BOARD_NET) \
            $(call common_keep,$(COMMON_LATE)) $(BOARD_LATE)

# Field n (from 1) of a Dir:Module:WorkDir:MakeArgs entry.
common_field = $(word $(2),$(subst :, ,$(1)))
modpath = $(S)/$(call common_field,$(1),1)/$(or $(call common_field,$(1),3),$(WORK))/$(call common_field,$(1),2)
modpaths = $(foreach m,$(1),$(call modpath,$(m)))

MODULES := $(call modpaths,$(ROM_LIST))

# Every component: the tools, the kernel and its tests, each module's
# directory (once for each set of make arguments), what is built for the
# card, and the HAL last.
COMMON_COMPONENTS := $(ROM_LIST) $(COMMON_BUILD) $(BOARD_BUILD)

.PHONY: modfiles moddirs cardfiles components modlist commonlist parity

components:
	@$(MAKE) -s -C $(ROOT)/Tools
	@$(MAKE) -s -C $(KERNEL) BOOT_SELFTESTS=$(BOOT_SELFTESTS)
	@$(MAKE) -s -C $(KERNEL)/test
	@seen=""; for m in $(COMMON_COMPONENTS); do \
	  d=$$(echo $$m | cut -d: -f1); a=$$(echo $$m | cut -d: -f4); \
	  case " $$seen " in *" $$d|$$a "*) continue;; esac; seen="$$seen $$d|$$a"; \
	  $(MAKE) -s -C $(S)/$$d $$a || exit 1; done
	@$(MAKE) -s -C $(HAL)

# The ROM's modules by title, one a line (Tools/parity).
modlist:
	@for m in $(ROM_LIST); do echo $$m | cut -d: -f2; done

# The ROM's module files (Tools/parity reads their titles).
modfiles:
	@for m in $(MODULES); do echo $$m; done

# The ROM's module folders, from Sources (Tools/parity: which applications
# a ROM module carries in its ResourceFS).
moddirs:
	@for m in $(ROM_LIST); do echo $$m | cut -d: -f1; done

# The generic list, before the exceptions (Tools/parity).
commonlist:
	@for m in $(COMMON_ROM); do echo $$m | cut -d: -f2; done

# Every board against Common.mk, the exceptions and the other boards.
parity:
	@python3 -I $(ROOT)/Tools/parity --root $(ROOT)

# --- the card's !Boot and Apps: the same recipe on every board --------------

# The card's !Boot (Doc.Plans.Boot): RISC OS 5.30's universal one, checked
# byte for byte against the list of what 5.30 ships (and the zip, where
# Reference has it), with RO800Hook, !System.800 (NetTime) and !Unix added,
# and every *RMEnsure it runs at 8.00 checked against this ROM's modules,
# the translator's and the 32-bit files it loads (Tools.mkboot).
# work/disc/!Boot and work/disc/Apps, for Tools/card/common.list; the
# check's table in work/disc/rmensure.  UtilityModule's version is the
# kernel's OS_VERSION.  UNIXROOT=<dir>: !Unix from packages, a root that
# Ports.mkrepo installed @base into (Ports/work/root); its
# usr is !Unix, with the package database, and its etc and var the Choices
# template; CLib's libc.so and ld-musl come from the clib package there.
# Without the ports' root the card's !Unix is thin (Tools.cardcheck says
# so).  USR=<dir>: a /usr laid out by hand instead.
DESKBOOT  := $(S)/SystemRes/DesktopBoot
USR       ?=
PORTSROOT := $(abspath $(ROOT)/Ports/work/root)
UNIXROOT  ?= $(if $(wildcard $(PORTSROOT)/usr/bin),$(PORTSROOT))
OSVER     := $(shell sed -n 's/^\#define OS_VERSION  *"\(.*\)"/\1/p' $(KERNEL)/h/version)

.PHONY: boot
boot: components
	@# The SDK in its final state (with the C++ runtime's crtbegin and crtend,
	@# which "cxx" puts in) before anything on the card links with it, so
	@# that every board's card has the same programs (Tools/parity found
	@# !Camera and !Network differing by crtbegin, 12/12/2026).
	@$(MAKE) -s -C $(S)/Lib/CLib sdk cxx
	@$(MAKE) -s -C $(DESKBOOT)/Natives
	@$(MAKE) -s -C $(DESKBOOT)/Configure
	@# AI's programs for !Boot.Resources.!AI (Doc.Plans.AI 3; Tools.mkboot)
	@$(MAKE) -s -C $(S)/Desktop/AI engine
	@rm -rf '$(WORK)/disc'
	@python3 -I $(ROOT)/Tools/mkboot/mkboot --desktopboot $(DESKBOOT) --out '$(WORK)/disc/!Boot' \
	   --zip $(REFERENCE_DIR)/dl/HardDisc4.5.30.zip \
	   --nettime $(S)/Networking/NetTime/$(WORK)/NetTime \
	   --utility $(OSVER) --translator $(S)/Programmer/Translator --report $(WORK)/disc/rmensure \
	   --modules $(MODULES) $(if $(USR),--usr $(USR)) $(if $(UNIXROOT),--unixroot $(UNIXROOT))
	@# passwd, su and sudo, over the Users SWIs (Doc.Plans.Users2, 3.5;
	@# Doc.Plans.RunAs), keyring and locate, in !Unix's bin.
	@mkdir -p '$(WORK)/disc/!Boot/Resources/!Unix/bin'
	@cp --remove-destination $(S)/Programmer/Users/$(WORK)/bin/passwd,e1f $(S)/Programmer/Users/$(WORK)/bin/su,e1f \
	    $(S)/Programmer/Users/$(WORK)/bin/sudo,e1f $(S)/Programmer/Keyring/$(WORK)/bin/keyring,e1f \
	    $(S)/FileSys/FileIndex/$(WORK)/locate,e1f '$(WORK)/disc/!Boot/Resources/!Unix/bin/'
	@# The tree's own applications in $.Apps: !Camera, !Remote, !Scan
	@# (Tools.mkdiscapps), where a person finds them.
	@CROSS=$(CROSS) bash $(ROOT)/Tools/mkdiscapps '$(WORK)/disc/Apps'
	@# /lib/ld-musl-aarch64.so.1, musl's libc.so, which is its own dynamic
	@# loader, and libc.so, a second copy, for dynamically linked ports (FAT
	@# has no links; Doc.Plans.UnixEnv 1.3).  Our own programs are static.
	@$(MAKE) -s -C $(S)/Lib/CLib sdk
	@mkdir -p '$(WORK)/disc/!Boot/Resources/!Unix/lib'
	$(if $(UNIXROOT),,@cp --remove-destination $(S)/Lib/CLib/$(WORK)/sdk/riscos64/lib/libc.so '$(WORK)/disc/!Boot/Resources/!Unix/lib/ld-musl-aarch64.so.1,ffd')
	$(if $(UNIXROOT),,@cp --remove-destination $(S)/Lib/CLib/$(WORK)/sdk/riscos64/lib/libc.so '$(WORK)/disc/!Boot/Resources/!Unix/lib/libc.so,ffd')
	@python3 -I $(ROOT)/Tools/parity --root $(ROOT) --board $(BOARD) --allow-pending
