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
KOFFSET  := 0x40000

# The ROM modules, in Images.BCM2837's order, without the Pi's drivers
# (BCMVideo, VideoCore, PCI, VCHIQ, V3D, the sound modules, USB,
# DisplayLink, Wi-Fi, Bluetooth, GPIO, the Pi's TryBoot), without the
# network servers and DHCP, which have no interface to use yet, and
# without WimpDemo.  With RKVideo, SDCard (on c.dwmmc), TryBootRK, the
# Desktop and WaylandServer (Doc.Plans.PinebookPro 9.2): the machine
# boots from the card's HardDisc partition into the desktop on the panel.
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
RGA       := ../../Sources/Video/HWSupport/RGA
# The Mali-T860 as Mesa's DRM render node (HAL_GPU; Doc.Plans.GPU).
PANFROST  := ../../Sources/Video/HWSupport/Panfrost
# Video decoding by the VPU, /dev/video10 for Linux programs (V4L2 M2M;
# Doc.Plans.VideoDecode); after PCI, whose memory it uses.  It touches the
# VPU only when a decode asks.
VDEC      := ../../Sources/Video/HWSupport/VideoDecode
# VideoEncode (Doc.Plans.VideoEncode): the SWIs say there is no encoder
# until the VPU's VEPU2 is driven, and /dev/video11 is not made.
VENC      := ../../Sources/Video/HWSupport/VideoEncode
DHCP      := ../../Sources/Networking/DHCP
BLUETOOTH := ../../Sources/HWSupport/Bluetooth
VNCSERVER := ../../Sources/Networking/VNCServer
# The SSH server (Doc.Plans.SSH), idle until *SSHServer Start or Boot, as on the Pi.
SSHSERVER := ../../Sources/Networking/SSHServer
RDPSERVER := ../../Sources/Networking/RDPServer
# The Pinebook Pro keyboard/touchpad firmware updater (Doc.Interface.KBFlash),
# in the ROM so that *KBFlash is there for recovery even with !Boot damaged
# (tkbui, 29/11/2026); Configure's Board page drives it.
KBFLASH   := ../../Sources/Programmer/KBFlash
# ShareFS (Doc.Plans.FileSharing): the server half off until an
# administrator turns it on; *ShareFS Boot from !Boot.
SHAREFS   := ../../Sources/Networking/ShareFS
# NFS (Doc.Plans.FileSharing): an NFS 3 server half off until an
# administrator turns it on (*NFS Boot from !Boot), and NFS:: discs.
NFS       := ../../Sources/Networking/NFS
# SMB (Doc.Plans.FileSharing): an SMB 2/3 server half off until an
# administrator turns it on (*SMB Boot from !Boot), and SMB:: discs.
SMB       := ../../Sources/Networking/SMB
# NetPrinters (Doc.Plans.Printing P3, P4, P7): printers on the network
# (mDNS), PrintSpool's IPP, Socket and LPR back ends, shared printers.
NETPRINTERS := ../../Sources/Networking/NetPrinters
# Cast, the Miracast source (Doc.Plans.Casting): after Internet, SharedSound
# and VideoEncode, which it uses once a cast starts.
CAST     := ../../Sources/Networking/Cast
# AcornSSL (5.30's, ported; Doc.Plans.FileSharing 11): TLS for https, on
# mbedTLS; WebDAV: WebDAV:: discs, https through it.
ACORNSSL  := ../../Sources/Networking/AcornSSL
WEBDAV    := ../../Sources/Networking/WebDAV
# SFTPFS (Doc.Plans.FileSharing 13): SFTP:: discs, folders on SSH servers.
SFTPFS    := ../../Sources/Networking/SFTPFS
# MTPFS (Doc.Plans.Phones): an Android phone's storage as MTP:: discs.
MTPFS     := ../../Sources/FileSys/MTPFS
# PhoneLink and ADB (Doc.Plans.PhoneLink): an Android phone linked over the
# network (KDE Connect's protocol: !PhoneLink, the Phone page), and an ADB
# host for !Mirror, the phone's screen in a window.
PHONELINK := ../../Sources/Networking/PhoneLink
ADB       := ../../Sources/HWSupport/ADB
# Joystick (Doc.Plans.GameControllers): game controllers, 5.30's SWIs and /dev/input.
JOYSTICK  := ../../Sources/HWSupport/Joystick

# WireGuard (Doc.Plans.VPN): VPN tunnels, wg0 to wg3.
WIREGUARD := ../../Sources/Networking/WireGuard
# CloudFS (Doc.Plans.CloudDrives): Cloud:: discs, OneDrive, Google Drive,
# Dropbox, pCloud and Box, on WebDAV's c.davfs.
CLOUDFS   := ../../Sources/Networking/CloudFS
OBEY     := ../../Sources/Programmer/Obey
BOOTCMDS := ../../Sources/Programmer/BootCmds
USERS    := ../../Sources/Programmer/Users
# Scheduler (Doc.Plans.ScheduledJobs): scheduled jobs, each account's and
# the machine's.
SCHEDULER := ../../Sources/Programmer/Scheduler
SQUASH   := ../../Sources/Programmer/Squash
TRANSLATOR := ../../Sources/Programmer/Translator
TERMINAL := ../../Sources/Utilities/Terminal
DASH     := ../../Sources/Utilities/Dash
LINUXSS  := ../../Sources/Linux/LinuxSubsystem
# WindowsSubsystem: Windows ARM64 programs under !Win's Wine (Doc.Plans.
# WindowsSubsystem), in the ROM as LinuxSubsystem is (Andy, 27/11/2026);
# !Win carries only Wine's files.
WINSS    := ../../Sources/Windows/WindowsSubsystem
# Keyring: each account's saved passwords (Doc.Plans.Keyring).
KEYRING  := ../../Sources/Programmer/Keyring
# FSExtend: the filing system extension interface (Doc.Plans.FSExtensions).
FSEXTEND := ../../Sources/FileSys/FSExtend
# FSXDemo: the example extension (Doc.Plans.FSExtensions 7.3).
FSXDEMO  := ../../Sources/FileSys/FSXDemo
# DDEUtils: throwback and the long command line (Sources.Programmer.DDEUtils ReadMe).
DDEUTILS := ../../Sources/Programmer/DDEUtils
# SpellCheck: the desktop's spell checking (Doc.Plans.SpellCheck).
SPELL    := ../../Sources/Desktop/SpellCheck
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
# FileIndex (Doc.Plans.FileSearch): the file index, *Find and the Search task.
FILEINDEX := ../../Sources/FileSys/FileIndex
FILERACT := ../../Sources/Desktop/FilerAct
SHELLCLI := ../../Sources/Desktop/ShellCLI
SWITCHER := ../../Sources/Desktop/Switcher
PINBOARD := ../../Sources/Desktop/Pinboard
WINDOWSCROLL := ../../Sources/Desktop/WindowScroll
DISPLAY  := ../../Sources/Video/UserI/Display
# ColourPicker: the colour picker dialogue on 5.30's interface (the Theme
# page's custom accent, the Toolbox's ColourDbox).
PICKER   := ../../Sources/Video/UserI/Picker
DRAWFILE := ../../Sources/Video/Render/DrawFile
# Printing (Doc.Plans.Printing): the PDF printer driver and the print queue.
PDRIVER  := ../../Sources/Printing/PDriver
PDUMPSPT := ../../Sources/Printing/PDumperSpt
PRINTSPOOL := ../../Sources/Printing/PrintSpool
INTERNET := ../../Sources/Networking/Internet
RESOLVER := ../../Sources/Networking/Resolver
# DNSSD (Doc.Plans.DNSSD): the one Multicast DNS responder and querier.
DNSSD    := ../../Sources/Networking/DNSSD
MIMEMAP  := ../../Sources/Networking/MimeMap
FatFS    := ../../Sources/FileSys/FatFS
NTFS     := ../../Sources/FileSys/NTFS
# ExtFS, ext2, ext3 and ext4 (Doc.Plans.ExtFS), beside FatFS and NTFS.
EXTFS    := ../../Sources/FileSys/ExtFS
# UFS, UFS1 and UFS2 (Doc.Plans.UFS), beside ExtFS.
UFS    := ../../Sources/FileSys/UFS
# Btrfs, read only (Doc.Plans.Btrfs), beside UFS.
BTRFS    := ../../Sources/FileSys/Btrfs
# ArchiveFS: archives opened as folders (Doc.Plans.Archives), after FileSwitch
# and MimeMap, which it uses.
ARCHIVEFS := ../../Sources/FileSys/ArchiveFS
ADFS     := ../../Sources/FileSys/ADFS
# Software RAID (Doc.Plans.RAID): arrays of block devices, as block devices, after the format drivers.
RAID     := ../../Sources/HWSupport/RAID
# Milestones 3 and 4 (Doc.Plans.PinebookPro 9.2): the SD slot (SDCard's
# c.dwmmc), the panel U-Boot lit (RKVideo on the HAL's c.video), *TryBoot
# through boot.scr (TryBoot's c.rk3399), and the Desktop with the Wayland
# server for !UnixGUI's programs.  Input comes with USB (milestone 5).
SDCARD   := ../../Sources/HWSupport/SDCard
RKVIDEO  := ../../Sources/Video/HWSupport/RKVideo
# 04/12/2026 (tnvme, D8): the USB-C DisplayPort link (Doc.Plans.Displays 6.4).
RKDP     := ../../Sources/Video/HWSupport/RKDisplayPort
TRYBOOT  := ../../Sources/Programmer/TryBoot
# Notify (Doc.Plans.Notifications): the desktop's notifications, quick
# settings and the volume display.
NOTIFY   := ../../Sources/Desktop/Notify
DESKTOP  := ../../Sources/Desktop/Desktop
WAYLAND  := ../../Sources/Desktop/WaylandServer
# 23/11/2026 (tpbp3): PCI's memory SWIs (PCI_RAMAlloc, contiguous and
# uncached, no PCI bus), then USB with its EHCI and OHCI drivers for the
# keyboard, touchpad and USB ports (Doc.Plans.PinebookPro M5).
PCI      := ../../Sources/HWSupport/PCI
# 04/12/2026 (tnvme): NVMe drives in the PCIe slot once *PCIe On has
# brought the bus up (Doc.Plans.NVMe).
NVME     := ../../Sources/HWSupport/NVMe
USB      := ../../Sources/HWSupport/USB
# Cameras (Doc.Plans.Webcam): after USB, whose client interface it uses for
# the built-in UVC camera; /dev/video0.
CAMERA   := ../../Sources/HWSupport/Camera
# The wireless chip on SDIO0 (DesignWare host, c.sdiodw).
WIFI     := ../../Sources/Networking/WiFi
# The battery, charger and power key (HAL_BMU), PortableHAL's SWIs.
PORTABLE := ../../Sources/HWSupport/Portable
CPUPERF  := ../../Sources/HWSupport/CPUPerf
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
            $(OBEY)/$(WORK)/Obey $(BOOTCMDS)/$(WORK)/BootCmds $(USERS)/$(WORK)/Users $(SCHEDULER)/$(WORK)/Scheduler $(SQUASH)/$(WORK)/Squash \
            $(TRANSLATOR)/$(WORK)/Translator $(LINUXSS)/$(WORK)/LinuxSubsystem $(WINSS)/$(WORK)/WindowsSubsystem $(KEYRING)/$(WORK)/Keyring $(FSEXTEND)/$(WORK)/FSExtend $(FSXDEMO)/$(WORK)/FSXDemo $(DDEUTILS)/$(WORK)/DDEUtils $(SPELL)/$(WORK)/SpellCheck \
            $(TERMINAL)/$(WORK)/Terminal $(DASH)/$(WORK)/Dash $(VDU)/$(WORK)/VDU $(SPREXTEND)/$(WORK)/SprExtend \
            $(HOURGLASS)/$(WORK)/Hourglass $(SCRBLANK)/$(WORK)/ScreenBlanker $(SCRMODES)/$(WORK)/ScreenModes $(RKVIDEO)/$(WORK)/RKVideo $(RKDP)/$(WORK)/RKDisplayPort \
            $(COLOURS)/$(WORK)/ColourTrans $(DRAW)/$(WORK)/Draw $(FONTS)/$(WORK)/FontManager \
            $(WIMP)/$(WORK)/Wimp $(DRAGASPR)/$(WORK)/DragASprite \
            $(DRAGANOBJ)/$(WORK)/DragAnObject $(TASKWIN)/$(WORK)/TaskWindow \
            $(FILER)/$(WORK)/Filer $(FILERSWIS)/$(WORK)/FilerSWIs $(FILEINDEX)/$(WORK)/FileIndex $(FILERACT)/$(WORK)/FilerAct $(RESFILER)/$(WORK)/ResFiler \
            $(SWITCHER)/$(WORK)/Switcher \
            $(PINBOARD)/$(WORK)/Pinboard $(WINDOWSCROLL)/$(WORK)/WindowScroll $(SHELLCLI)/$(WORK)/ShellCLI $(DISPLAY)/$(WORK)/Display $(PICKER)/$(WORK)/ColourPicker \
            $(NOTIFY)/$(WORK)/Notify $(DESKTOP)/$(WORK)/Desktop $(WAYLAND)/$(WORK)/WaylandServer \
            $(DEBUGGER)/$(WORK)/Debugger $(REMOTEDBG)/$(WORK)/RemoteDebug \
            $(DRAWFILE)/$(WORK)/DrawFile $(PDRIVER)/$(WORK)/PDriver $(PDUMPSPT)/$(WORK)/PDumperSpt $(PRINTSPOOL)/$(WORK)/PrintSpool \
            $(INTERNET)/$(WORK)/Internet $(DHCP)/$(WORK)/DHCP $(RESOLVER)/$(WORK)/Resolver $(DNSSD)/$(WORK)/DNSSD $(MIMEMAP)/$(WORK)/MimeMap $(VNCSERVER)/$(WORK)/VNCServer $(SSHSERVER)/$(WORK)/SSHServer $(RDPSERVER)/$(WORK)/RDPServer $(KBFLASH)/$(WORK)/KBFlash $(SHAREFS)/$(WORK)/ShareFS $(NFS)/$(WORK)/NFS $(SMB)/$(WORK)/SMB $(NETPRINTERS)/$(WORK)/NetPrinters $(CAST)/$(WORK)/Cast \
            $(ACORNSSL)/$(WORK)/AcornSSL $(WEBDAV)/$(WORK)/WebDAV $(SFTPFS)/$(WORK)/SFTPFS $(MTPFS)/$(WORK)/MTPFS $(PHONELINK)/$(WORK)/PhoneLink $(ADB)/$(WORK)/ADB $(JOYSTICK)/$(WORK)/Joystick $(CLOUDFS)/$(WORK)/CloudFS $(WIREGUARD)/$(WORK)/WireGuard \
            $(PCI)/$(WORK)/PCI $(RGA)/$(WORK)/RGA $(PANFROST)/$(WORK)/Panfrost $(VDEC)/$(WORK)/VideoDecode $(VENC)/$(WORK)/VideoEncode \
            $(SDCARD)/$(WORK)/SDCard $(NVME)/$(WORK)/NVMe $(FatFS)/$(WORK)/FatFS $(NTFS)/$(WORK)/NTFS $(EXTFS)/$(WORK)/ExtFS $(UFS)/$(WORK)/UFS $(BTRFS)/$(WORK)/Btrfs $(ADFS)/$(WORK)/ADFS $(ARCHIVEFS)/$(WORK)/ArchiveFS $(RAID)/$(WORK)/RAID \
            $(TRYBOOT)/$(WORK)/TryBootRK \
            $(USB)/$(WORK)/USB $(CAMERA)/$(WORK)/Camera $(WIFI)/$(WORK)/WiFi $(BLUETOOTH)/$(WORK)/Bluetooth $(PORTABLE)/$(WORK)/Portable $(CPUPERF)/$(WORK)/CPUPerf \
            $(SOUNDMODS) \
            $(KERNEL)/test/$(WORK)/TestLegacy $(KERNEL)/test/$(WORK)/TestSMP

COMPONENTS := $(TOOLS) $(KERNEL) $(KERNEL)/test $(FILESW) $(RESFS) $(MSGTRANS) $(TERRMGR) \
              $(TERRUK) $(RAMFS) $(PIPEFS) $(PROCFS) $(FREE) $(OBEY) $(BOOTCMDS) $(USERS) $(SCHEDULER) \
              $(SQUASH) $(TRANSLATOR) $(TERMINAL) $(DASH) $(LINUXSS) $(WINSS) $(KEYRING) $(FSEXTEND) $(FSXDEMO) $(DDEUTILS) $(SPELL) $(VDU) $(SPREXTEND) \
              $(HOURGLASS) $(SCRBLANK) $(SCRMODES) $(COLOURS) $(DRAW) $(FONTS) $(WIMP) \
              $(DRAGASPR) $(DRAGANOBJ) $(TASKWIN) $(FILER) $(FILERSWIS) $(FILEINDEX) $(FILERACT) $(RESFILER) \
              $(SWITCHER) $(PINBOARD) $(WINDOWSCROLL) $(SHELLCLI) $(DISPLAY) $(PICKER) $(DRAWFILE) $(PDRIVER) $(PDUMPSPT) $(PRINTSPOOL) \
              $(INTERNET) $(DHCP) $(RESOLVER) $(DNSSD) $(MIMEMAP) $(VNCSERVER) $(SSHSERVER) $(RDPSERVER) $(KBFLASH) $(SHAREFS) $(NFS) $(SMB) $(NETPRINTERS) $(CAST) $(ACORNSSL) $(WEBDAV) $(SFTPFS) $(MTPFS) $(PHONELINK) $(ADB) $(JOYSTICK) $(CLOUDFS) $(WIREGUARD) $(FatFS) $(NTFS) $(EXTFS) $(UFS) $(BTRFS) $(ADFS) $(ARCHIVEFS) $(RAID) $(DEBUGGER) \
              $(REMOTEDBG) $(SDCARD) $(RKVIDEO) $(RKDP) $(RGA) $(PANFROST) $(VDEC) $(VENC) $(TRYBOOT) $(NOTIFY) $(DESKTOP) $(WAYLAND) \
              $(PCI) $(NVME) $(USB) $(CAMERA) $(WIFI) $(BLUETOOTH) $(PORTABLE) $(CPUPERF) $(foreach m,$(SOUNDLIST),$(SOUND)/$(m)) $(HAL)

.PHONY: all components boot card clean

all: $(IMAGE) $(WORK)/boot.scr

# boot.scr for an installed card's partition 1 ($.!Boot.Loader on the
# HardDisc, beside Image and CMOS), made and checked by Tools.rk3399.mkcard.
$(WORK)/boot.scr: boot.cmd $(TOOLS)/rk3399/mkcard
	@mkdir -p $(WORK)
	python3 -I $(TOOLS)/rk3399/mkcard --script-only boot.cmd $@

components:
	@for c in $(COMPONENTS); do $(MAKE) -s -C $$c || exit 1; done

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)
	python3 -I $(TOOLS)/rk3399/imagesize $@

# The card's !Boot: the same universal one as Images.BCM2837's (RISC OS
# 5.30's, checked by Tools.mkboot, with RO800Hook and !Unix), its
# *RMEnsures checked against this ROM's modules; nothing in it names the
# Pi's hardware that a missing module does not skip.  work/disc/!Boot.
CLIB     := ../../Sources/Lib/CLib
DESKBOOT := ../../Sources/SystemRes/DesktopBoot
PORTSROOT := $(abspath $(ROOT)/Sources/Ports/work/root)
UNIXROOT ?= $(if $(wildcard $(PORTSROOT)/usr/bin),$(PORTSROOT))
OSVER    := $(shell sed -n 's/^\#define OS_VERSION  *"\(.*\)"/\1/p' $(KERNEL)/h/version)
boot: components
	@$(MAKE) -s -C $(DESKBOOT)/Natives
	@$(MAKE) -s -C $(DESKBOOT)/Configure
	@rm -rf '$(WORK)/disc'
	@python3 -I $(TOOLS)/mkboot/mkboot --desktopboot $(DESKBOOT) --out '$(WORK)/disc/!Boot' \
	   --zip $(ROOT)/../Reference/dl/HardDisc4.5.30.zip \
	   --utility $(OSVER) --translator $(TRANSLATOR) --report $(WORK)/rmensure \
	   --modules $(MODULES) $(if $(UNIXROOT),--unixroot $(UNIXROOT))
	@mkdir -p '$(WORK)/disc/!Boot/Resources/!Unix/bin'
	@cp $(USERS)/$(WORK)/bin/passwd,e1f $(USERS)/$(WORK)/bin/su,e1f $(USERS)/$(WORK)/bin/sudo,e1f $(KEYRING)/$(WORK)/bin/keyring,e1f '$(WORK)/disc/!Boot/Resources/!Unix/bin/'
	@# locate, over the file index (Doc.Plans.FileSearch 6).
	@cp $(FILEINDEX)/$(WORK)/locate,e1f '$(WORK)/disc/!Boot/Resources/!Unix/bin/'
	@# The tree's own applications in $.Apps: !Camera, !Remote, !Scan
	@# (Tools.mkdiscapps), where a person finds them.
	@CROSS=$(CROSS) bash ../../Tools/mkdiscapps '$(WORK)/disc/Apps'
	@$(MAKE) -s -C $(CLIB) sdk
	@mkdir -p '$(WORK)/disc/!Boot/Resources/!Unix/lib'
	$(if $(UNIXROOT),,@cp $(CLIB)/$(WORK)/sdk/riscos64/lib/libc.so '$(WORK)/disc/!Boot/Resources/!Unix/lib/ld-musl-aarch64.so.1,ffd')
	$(if $(UNIXROOT),,@cp $(CLIB)/$(WORK)/sdk/riscos64/lib/libc.so '$(WORK)/disc/!Boot/Resources/!Unix/lib/libc.so,ffd')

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
