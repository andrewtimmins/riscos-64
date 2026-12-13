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
KOFFSET  := 0x40000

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

.PHONY: all components run test clean image boot

all: $(IMAGE) boot

# The ROM modules, in the order they start, as 32-bit RISC OS's
# (BuildSys Components.ROOL.BCM2835:37-71): FileSwitch, ResourceFS,
# MessageTrans, then the other filing systems, each with its own files for
# ResourceFS, then the kernel's test modules, which its self-test calls (Sources.Kernel
# c.testmodules).
FILESW   := ../../Sources/FileSys/FileSwitch
RESFS    := ../../Sources/FileSys/ResourceFS
RESFILER := ../../Sources/FileSys/ResFiler
MSGTRANS := ../../Sources/Internat/MsgTrans
# The Territory Manager and the UK territory, after MessageTrans as in
# 32-bit RISC OS's ROM (BuildSys Components.ROOL.BCM2835:44-47).
TERRMGR  := ../../Sources/Internat/Territory/TerritoryManager
TERRUK   := ../../Sources/Internat/Territory/TerritoryModule
RAMFS    := ../../Sources/FileSys/RAMFS
# The pipe filing system (BuildSys Components.ROOL.BCM2835:99), with the
# other filing systems here.
PIPEFS   := ../../Sources/FileSys/PipeFS
# /proc (Doc.Plans.UnixEnv 2), POSIX names only.
PROCFS   := ../../Sources/FileSys/ProcFS
# Free, the free space display, with the filing systems as in 32-bit RISC
# OS's ROM (BuildSys Components.ROOL.BCM2835Pico:75, after ADFS and RamFS
# and before SCSIFS and SDFS): FatFS registers with it when it starts, as
# SDFS does, so Free has to be there first.
FREE     := ../../Sources/Desktop/Free
DEBUGGER := ../../Sources/Programmer/Debugger
REMOTEDBG := ../../Sources/Programmer/RemoteDebug
OBEY     := ../../Sources/Programmer/Obey
BOOTCMDS := ../../Sources/Programmer/BootCmds
# Users: log-ins, accounts and homes (Doc.Plans.Users2), before the Desktop,
# which asks it whether someone must log in.
USERS    := ../../Sources/Programmer/Users
# Scheduler (Doc.Plans.ScheduledJobs): scheduled jobs, each account's and
# the machine's.
SCHEDULER := ../../Sources/Programmer/Scheduler
CLIB     := ../../Sources/Lib/CLib
SQUASH   := ../../Sources/Programmer/Squash
TRANSLATOR := ../../Sources/Programmer/Translator
TERMINAL := ../../Sources/Utilities/Terminal
# Dash: POSIX's sh, /bin/sh, and *Sh (Sources.Utilities.Dash ReadMe).
DASH     := ../../Sources/Utilities/Dash
# LinuxSubsystem: static Linux AArch64 programs, as members of !Unix
# (Doc.Plans.LinuxBinaries 7.6), after the C library its helper links.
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
# WindowScroll: the scroll wheels scroll the window under the pointer (or
# the caret's), as 5.30's Desktop.WindowScroll does; its task is started
# with the desktop, and 5.30's Mouse configure page looks for it.
WINDOWSCROLL := ../../Sources/Desktop/WindowScroll
DISPLAY  := ../../Sources/Video/UserI/Display
# ColourPicker: the colour picker dialogue on 5.30's interface (the Theme
# page's custom accent, the Toolbox's ColourDbox).
PICKER   := ../../Sources/Video/UserI/Picker
# Notify (Doc.Plans.Notifications): the desktop's notifications, quick
# settings and the volume display.
NOTIFY   := ../../Sources/Desktop/Notify
DESKTOP  := ../../Sources/Desktop/Desktop
DEMO     := ../../Sources/Desktop/Demo
# The Wayland server (Doc.Plans.Wayland), idle until *WaylandServer Start.
WAYLAND  := ../../Sources/Desktop/WaylandServer
# PerfTest is built here but not put in the ROM: it is *RMLoaded for a
# measurement (Sources.Utilities.PerfTest ReadMe).
PERFTEST := ../../Sources/Utilities/PerfTest
BCMVIDEO := ../../Sources/Video/HWSupport/BCMVideo
# The VideoCore's scaler and 3D block (Doc.Plans.GPU): after the display
# driver, so that *HVS reports on a display that is there.
VIDEOCORE := ../../Sources/Video/HWSupport/VideoCore
# PCI's memory SWIs (PCI_RAMAlloc: contiguous, uncached), then VCHIQ, the
# VideoCore's message queues, which takes its slots from them: as 5.30's
# BCM2835 ROM has them (BuildSys Components.ROOL.BCM2835: PCI, VCHIQ).
PCI      := ../../Sources/HWSupport/PCI
VCHIQ    := ../../Sources/HWSupport/VCHIQ
# V3D, the 3D block for programs (Linux's vc4 kernel side, Doc.Plans.
# Compositor 5.4): after PCI, whose PCI_RAMAlloc gives its buffer objects.
V3D      := ../../Sources/Video/HWSupport/V3D
# The sound system, after VCHIQ, whose "AUDS" service BCMSound talks to,
# in 5.30's ROM order (BuildSys Components.ROOL.BCM2835:69 BCMSound, then
# 111-114 SoundDMA_HAL, SoundControl, SoundChannels, SoundScheduler, and
# 124-126 the voices): each finds the one before it as it starts
# (Sources.HWSupport.Sound Common h.soundsys).  HDMIAudio, sound on the
# monitor through the HAL's HDMI encoder (RiscOS-64's; BCMSound keeps the
# jack), goes first: SoundDMA tries the controllers it finds oldest first,
# so the monitor is used when it takes audio and the jack otherwise.
# SharedSound (5.30's Audio.SharedSnd, after the sound system it sits on)
# and SoundStream, programs' streams on it (Doc.Plans.Audio).
SOUND    := ../../Sources/HWSupport/Sound
SOUNDMODS := $(SOUND)/HDMIAudio/$(WORK)/HDMIAudio \
             $(SOUND)/BCMSound/$(WORK)/BCMSound $(SOUND)/SoundDMA/$(WORK)/SoundDMA \
             $(SOUND)/SoundControl/$(WORK)/SoundControl $(SOUND)/SoundChannels/$(WORK)/SoundChannels \
             $(SOUND)/SoundScheduler/$(WORK)/SoundScheduler $(SOUND)/WaveSynth/$(WORK)/WaveSynth \
             $(SOUND)/StringLib/$(WORK)/StringLib $(SOUND)/Percussion/$(WORK)/Percussion \
             $(SOUND)/SharedSound/$(WORK)/SharedSound $(SOUND)/SoundStream/$(WORK)/SoundStream
# MMAL, VCHIQ's first client (*MMALDecode), is built here but not put in
# the ROM: it is *RMLoaded for a decode, as PerfTest is for a measurement.
MMAL     := ../../Sources/HWSupport/MMAL
# VideoDecode for the VideoCore (BOARD=bcm2837: MMAL behind /dev/video10;
# Doc.Plans.VideoDecode), in the ROM after PCI and VCHIQ, which it uses.  It
# registers /dev/video10 and opens VCHIQ only when a decode asks.  Its
# BCM2837 build lives in its own work directory.
VDEC     := ../../Sources/Video/HWSupport/VideoDecode
# VideoEncode for the VideoCore (BOARD=bcm2837: MMAL's ril.video_encode,
# the VideoEncode SWIs and /dev/video11; Doc.Plans.VideoEncode), after
# VCHIQ; it opens VCHIQ only when an encode asks.
VENC     := ../../Sources/Video/HWSupport/VideoEncode
# ScreenModes before the display driver, so that it hears the driver
# arrive (Service_DisplayChanged), as Video.UserI.ScrModes c.ScrModes
# (service_displaychanged) says it must be.
SCRMODES := ../../Sources/Video/UserI/ScrModes
USB      := ../../Sources/HWSupport/USB
# The DisplayLink USB 2 display driver, after USB, whose client interface
# it registers with (HWSupport.USB h.usbclient).  Not yet run on an adapter.
DISPLAYLINK := ../../Sources/Video/HWSupport/DisplayLink
# Cameras (Doc.Plans.Webcam): a USB webcam through USB's client interface.
CAMERA   := ../../Sources/HWSupport/Camera
# Bluetooth, after USB, whose key map it builds again (Doc.Interface.Bluetooth).
BLUETOOTH := ../../Sources/HWSupport/Bluetooth
SDCARD   := ../../Sources/HWSupport/SDCard
FatFS    := ../../Sources/FileSys/FatFS
# NTFS, read only, beside FatFS: it registers with Free as FatFS does.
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
# Networking: TCP/IP, then its DHCP client and DNS resolver.  The USB
# Ethernet drivers are in the USB module, which comes first, so that the
# Internet module finds them when it asks (Service_EnumerateNetworkDrivers).
# The Pi 3B+'s wireless chip (Doc.Interface.Networking, "Wi-Fi"), a DCI 4
# driver like the USB module's, so before the stack too.  It brings the
# chip up as it initialises, and comes before Bluetooth (the other half
# of the same chip) as Linux orders them on the Pi, brcmfmac then hci_bcm:
# WL_ON is cycled before BT_ON goes high, so no Bluetooth link is dropped
# (13/11/2026).  It carries !WiFi in Apps.
WIFI     := ../../Sources/Networking/WiFi
INTERNET := ../../Sources/Networking/Internet
DHCP     := ../../Sources/Networking/DHCP
RESOLVER := ../../Sources/Networking/Resolver
# DNSSD (Doc.Plans.DNSSD): the one Multicast DNS responder and querier,
# DNS-SD for the servers and the browsers, .local names for the Resolver.
DNSSD    := ../../Sources/Networking/DNSSD
# DrawFile, before the network as in 32-bit RISC OS's ROM (BuildSys
# Components.ROOL.BCM2835:139, after ColourPicker and before BootCommands
# and Internet): it needs the Draw module, the Font Manager and
# ColourTrans only when it is called.
DRAWFILE := ../../Sources/Video/Render/DrawFile
# Printing (Doc.Plans.Printing): the PDF printer driver and the print queue.
PDRIVER  := ../../Sources/Printing/PDriver
PDUMPSPT := ../../Sources/Printing/PDumperSpt
PRINTSPOOL := ../../Sources/Printing/PrintSpool
# MimeMap, after the resolver as in 32-bit RISC OS's ROM (BuildSys
# Components.ROOL.BCM2835:144-149).
MIMEMAP  := ../../Sources/Networking/MimeMap
# NetTime is built here but not put in the ROM: as on 5.30, it is loaded
# by the boot sequence's Choices:Boot.Tasks.TimeSetup (RMEnsure NetTime
# 0.39 ... RMLoad System:Modules.Network.NetTime), after the line that
# sets NetTime$Server, so that it starts with its server known.
NETTIME  := ../../Sources/Networking/NetTime
# The VNC server, after the stack whose sockets it uses (and which it
# needs only once it is started, by *VNCServer Start).
VNCSERVER := ../../Sources/Networking/VNCServer
# The SSH server (Doc.Plans.SSH), idle until *SSHServer Start or Boot.
SSHSERVER := ../../Sources/Networking/SSHServer
# The RDP server (Doc.Plans.RDPServer), idle until *RDPServer Start; its
# RDPSession is in it when the ports' FreeRDP has been built.
RDPSERVER := ../../Sources/Networking/RDPServer
# ShareFS (Doc.Plans.FileSharing): the server half off until an
# administrator turns it on; *ShareFS Boot from !Boot.
SHAREFS  := ../../Sources/Networking/ShareFS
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
MODULES  := $(FILESW)/$(WORK)/FileSwitch $(RESFS)/$(WORK)/ResourceFS \
            $(MSGTRANS)/$(WORK)/MessageTrans $(TERRMGR)/$(WORK)/TerritoryManager $(TERRUK)/$(WORK)/UK \
            $(RAMFS)/$(WORK)/RAMFS $(PIPEFS)/$(WORK)/PipeFS $(PROCFS)/$(WORK)/ProcFS $(FREE)/$(WORK)/Free \
            $(OBEY)/$(WORK)/Obey $(BOOTCMDS)/$(WORK)/BootCmds $(USERS)/$(WORK)/Users $(SCHEDULER)/$(WORK)/Scheduler $(SQUASH)/$(WORK)/Squash $(TRANSLATOR)/$(WORK)/Translator $(LINUXSS)/$(WORK)/LinuxSubsystem $(WINSS)/$(WORK)/WindowsSubsystem $(KEYRING)/$(WORK)/Keyring $(FSEXTEND)/$(WORK)/FSExtend $(FSXDEMO)/$(WORK)/FSXDemo $(DDEUTILS)/$(WORK)/DDEUtils $(SPELL)/$(WORK)/SpellCheck \
            $(TERMINAL)/$(WORK)/Terminal $(DASH)/$(WORK)/Dash $(VDU)/$(WORK)/VDU $(SPREXTEND)/$(WORK)/SprExtend $(HOURGLASS)/$(WORK)/Hourglass $(SCRBLANK)/$(WORK)/ScreenBlanker $(SCRMODES)/$(WORK)/ScreenModes $(BCMVIDEO)/$(WORK)/BCMVideo $(VIDEOCORE)/$(WORK)/VideoCore \
            $(PCI)/$(WORK)/PCI $(VCHIQ)/$(WORK)/VCHIQ $(V3D)/$(WORK)/V3D $(VDEC)/work-bcm2837/VideoDecode $(VENC)/work-bcm2837/VideoEncode $(SOUNDMODS) \
            $(COLOURS)/$(WORK)/ColourTrans $(DRAW)/$(WORK)/Draw $(FONTS)/$(WORK)/FontManager \
            $(WIMP)/$(WORK)/Wimp $(DRAGASPR)/$(WORK)/DragASprite \
            $(DRAGANOBJ)/$(WORK)/DragAnObject $(TASKWIN)/$(WORK)/TaskWindow \
            $(FILER)/$(WORK)/Filer $(FILERSWIS)/$(WORK)/FilerSWIs $(FILEINDEX)/$(WORK)/FileIndex $(FILERACT)/$(WORK)/FilerAct $(RESFILER)/$(WORK)/ResFiler \
            $(SWITCHER)/$(WORK)/Switcher \
            $(PINBOARD)/$(WORK)/Pinboard $(WINDOWSCROLL)/$(WORK)/WindowScroll $(SHELLCLI)/$(WORK)/ShellCLI $(DISPLAY)/$(WORK)/Display $(PICKER)/$(WORK)/ColourPicker \
            $(NOTIFY)/$(WORK)/Notify $(DESKTOP)/$(WORK)/Desktop \
            $(DEMO)/$(WORK)/WimpDemo $(WAYLAND)/$(WORK)/WaylandServer \
            $(DEBUGGER)/$(WORK)/Debugger $(REMOTEDBG)/$(WORK)/RemoteDebug $(USB)/$(WORK)/USB $(DISPLAYLINK)/$(WORK)/DisplayLink $(CAMERA)/$(WORK)/Camera \
            $(WIFI)/$(WORK)/WiFi $(BLUETOOTH)/$(WORK)/Bluetooth \
            $(DRAWFILE)/$(WORK)/DrawFile $(PDRIVER)/$(WORK)/PDriver $(PDUMPSPT)/$(WORK)/PDumperSpt $(PRINTSPOOL)/$(WORK)/PrintSpool \
            $(INTERNET)/$(WORK)/Internet $(DHCP)/$(WORK)/DHCP $(RESOLVER)/$(WORK)/Resolver $(DNSSD)/$(WORK)/DNSSD $(MIMEMAP)/$(WORK)/MimeMap \
            $(VNCSERVER)/$(WORK)/VNCServer $(VNCSERVER)/$(WORK)/VNCDisplay $(SSHSERVER)/$(WORK)/SSHServer $(RDPSERVER)/$(WORK)/RDPServer $(SHAREFS)/$(WORK)/ShareFS $(NFS)/$(WORK)/NFS $(SMB)/$(WORK)/SMB $(NETPRINTERS)/$(WORK)/NetPrinters $(CAST)/$(WORK)/Cast \
            $(ACORNSSL)/$(WORK)/AcornSSL $(WEBDAV)/$(WORK)/WebDAV $(SFTPFS)/$(WORK)/SFTPFS $(MTPFS)/$(WORK)/MTPFS $(PHONELINK)/$(WORK)/PhoneLink $(ADB)/$(WORK)/ADB $(JOYSTICK)/$(WORK)/Joystick $(CLOUDFS)/$(WORK)/CloudFS $(WIREGUARD)/$(WORK)/WireGuard \
            $(SDCARD)/$(WORK)/SDCard $(FatFS)/$(WORK)/FatFS $(NTFS)/$(WORK)/NTFS $(EXTFS)/$(WORK)/ExtFS $(UFS)/$(WORK)/UFS $(BTRFS)/$(WORK)/Btrfs $(ADFS)/$(WORK)/ADFS $(ARCHIVEFS)/$(WORK)/ArchiveFS $(RAID)/$(WORK)/RAID \
            $(KERNEL)/test/$(WORK)/TestLegacy $(KERNEL)/test/$(WORK)/TestSMP

components:
	@$(MAKE) -s -C $(TOOLS)
	@$(MAKE) -s -C $(KERNEL)
	@$(MAKE) -s -C $(KERNEL)/test
	@$(MAKE) -s -C $(FILESW)
	@$(MAKE) -s -C $(RESFS)
	@$(MAKE) -s -C $(MSGTRANS)
	@$(MAKE) -s -C $(TERRMGR)
	@$(MAKE) -s -C $(TERRUK)
	@$(MAKE) -s -C $(RAMFS)
	@$(MAKE) -s -C $(PIPEFS)
	@$(MAKE) -s -C $(PROCFS)
	@$(MAKE) -s -C $(FREE)
	@$(MAKE) -s -C $(OBEY)
	@$(MAKE) -s -C $(BOOTCMDS)
	@$(MAKE) -s -C $(USERS)
	@$(MAKE) -s -C $(SCHEDULER)
	@$(MAKE) -s -C $(SQUASH)
	@$(MAKE) -s -C $(TRANSLATOR)
	@$(MAKE) -s -C $(TERMINAL)
	@$(MAKE) -s -C $(DASH)
	@$(MAKE) -s -C $(LINUXSS)
	@$(MAKE) -s -C $(WINSS)
	@$(MAKE) -s -C $(KEYRING)
	@$(MAKE) -s -C $(FSEXTEND)
	@$(MAKE) -s -C $(FSXDEMO)
	@$(MAKE) -s -C $(DDEUTILS)
	@$(MAKE) -s -C $(SPELL)
	@$(MAKE) -s -C $(VDU)
	@$(MAKE) -s -C $(SPREXTEND)
	@$(MAKE) -s -C $(HOURGLASS)
	@$(MAKE) -s -C $(SCRBLANK)
	@$(MAKE) -s -C $(SCRMODES)
	@$(MAKE) -s -C $(BCMVIDEO)
	@$(MAKE) -s -C $(VIDEOCORE)
	@$(MAKE) -s -C $(PCI)
	@$(MAKE) -s -C $(VCHIQ)
	@$(MAKE) -s -C $(V3D)
	@for m in HDMIAudio BCMSound SoundDMA SoundControl SoundChannels SoundScheduler WaveSynth StringLib Percussion SharedSound SoundStream; do \
	  $(MAKE) -s -C $(SOUND)/$$m || exit 1; done
	@$(MAKE) -s -C $(MMAL)
	@$(MAKE) -s -C $(VDEC) BOARD=bcm2837
	@$(MAKE) -s -C $(VENC) BOARD=bcm2837
	@$(MAKE) -s -C $(COLOURS)
	@$(MAKE) -s -C $(DRAW)
	@$(MAKE) -s -C $(FONTS)
	@$(MAKE) -s -C $(WIMP)
	@$(MAKE) -s -C $(DRAGASPR)
	@$(MAKE) -s -C $(DRAGANOBJ)
	@$(MAKE) -s -C $(TASKWIN)
	@$(MAKE) -s -C $(FILER)
	@$(MAKE) -s -C $(FILERSWIS)
	@$(MAKE) -s -C $(FILEINDEX)
	@$(MAKE) -s -C $(FILERACT)
	@$(MAKE) -s -C $(RESFILER)
	@$(MAKE) -s -C $(SWITCHER)
	@$(MAKE) -s -C $(PINBOARD)
	@$(MAKE) -s -C $(WINDOWSCROLL)
	@$(MAKE) -s -C $(SHELLCLI)
	@$(MAKE) -s -C $(DISPLAY)
	@$(MAKE) -s -C $(PICKER)
	@$(MAKE) -s -C $(NOTIFY)
	@$(MAKE) -s -C $(DESKTOP)
	@$(MAKE) -s -C $(DEMO)
	@$(MAKE) -s -C $(WAYLAND)
	@$(MAKE) -s -C $(PERFTEST)
	@$(MAKE) -s -C $(USB)
	@$(MAKE) -s -C $(DISPLAYLINK)
	@$(MAKE) -s -C $(CAMERA)
	@$(MAKE) -s -C $(BLUETOOTH)
	@$(MAKE) -s -C $(DRAWFILE)
	@$(MAKE) -s -C $(PDRIVER)
	@$(MAKE) -s -C $(PDUMPSPT)
	@$(MAKE) -s -C $(PRINTSPOOL)
	@$(MAKE) -s -C $(WIFI)
	@$(MAKE) -s -C $(INTERNET)
	@$(MAKE) -s -C $(DHCP)
	@$(MAKE) -s -C $(RESOLVER)
	@$(MAKE) -s -C $(DNSSD)
	@$(MAKE) -s -C $(MIMEMAP)
	@$(MAKE) -s -C $(NETTIME)
	@$(MAKE) -s -C $(VNCSERVER)
	@$(MAKE) -s -C $(SSHSERVER)
	@$(MAKE) -s -C $(RDPSERVER)
	@$(MAKE) -s -C $(SHAREFS)
	@$(MAKE) -s -C $(NFS)
	@$(MAKE) -s -C $(SMB)
	@$(MAKE) -s -C $(NETPRINTERS)
	@$(MAKE) -s -C $(CAST)
	@$(MAKE) -s -C $(ACORNSSL)
	@$(MAKE) -s -C $(WEBDAV)
	@$(MAKE) -s -C $(SFTPFS)
	@$(MAKE) -s -C $(MTPFS)
	@$(MAKE) -s -C $(PHONELINK)
	@$(MAKE) -s -C $(ADB)
	@$(MAKE) -s -C $(JOYSTICK)
	@$(MAKE) -s -C $(WIREGUARD)
	@$(MAKE) -s -C $(CLOUDFS)
	@$(MAKE) -s -C $(SDCARD)
	@$(MAKE) -s -C $(FatFS)
	@$(MAKE) -s -C $(NTFS)
	@$(MAKE) -s -C $(EXTFS)
	@$(MAKE) -s -C $(UFS)
	@$(MAKE) -s -C $(BTRFS)
	@$(MAKE) -s -C $(ARCHIVEFS)
	@$(MAKE) -s -C $(ADFS)
	@$(MAKE) -s -C $(RAID)
	@$(MAKE) -s -C $(DEBUGGER)
	@$(MAKE) -s -C $(REMOTEDBG)
	@$(MAKE) -s -C ../../Sources/HWSupport/GPIO
	@$(MAKE) -s -C ../../Sources/HWSupport/CPUPerf
	@$(MAKE) -s -C ../../Sources/HWSupport/Portable
	@$(MAKE) -s -C ../../Sources/Programmer/TryBoot
	@$(MAKE) -s -C $(HAL)

$(IMAGE): components
	@mkdir -p $(WORK)
	$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) \
	           -m $(MODULES)

MODULES  += ../../Sources/HWSupport/GPIO/$(WORK)/GPIO
# The ARM's clock by load (HAL_CPUPerf on the firmware's mailbox), as on
# the RK3399: an idle Pi runs cool and slow, and has the heat to spare for
# its full clock under load (tnative, 26/11/2026).
MODULES  += ../../Sources/HWSupport/CPUPerf/$(WORK)/CPUPerf
# Portable, for *Sleep only (no battery: Doc.Plans.Sleep "The Pi"),
# after CPUPerf, which answers its Service_Portable Freeze.
MODULES  += ../../Sources/HWSupport/Portable/$(WORK)/Portable

# The card's !Boot (Doc.Plans.Boot): RISC OS 5.30's universal one, checked
# byte for byte against the list of what 5.30 ships (and the zip, where
# Reference has it), with RO800Hook, !System.800 (NetTime) and !Unix added,
# and every *RMEnsure it runs at 8.00 checked against the ROM's modules,
# the translator's and the 32-bit files it loads (Tools.mkboot).
# work/disc/!Boot, for Tools.pi.mkimage.list; the check's table in
# work/disc/rmensure.  UtilityModule's version is the kernel's OS_VERSION.
# UNIXROOT=<dir>: !Unix from packages, a root that Sources.Ports.mkrepo
# installed @base into (Sources/Ports/work/root; Doc.Plans.Packages 3.10):
# its usr is !Unix, with the package database, and its etc and var the
# Choices template; CLib's libc.so and ld-musl come from the clib package
# there.  USR=<dir>: a /usr laid out by hand instead.
USR      ?=
UNIXROOT ?=
DESKBOOT := ../../Sources/SystemRes/DesktopBoot
OSVER    := $(shell sed -n 's/^\#define OS_VERSION  *"\(.*\)"/\1/p' $(KERNEL)/h/version)
# !Unix from the ports' packages (@base) once Sources.Ports has been made
# (gmake ports): UNIXROOT=<root> overrides, UNIXROOT= (empty) forces the
# thin one.  Without the ports' root the card's !Unix is thin and
# Tools.cardcheck says so (need? lines in Tools/card/common.list).
PORTSROOT := $(abspath $(ROOT)/Sources/Ports/work/root)
UNIXROOT ?= $(if $(wildcard $(PORTSROOT)/usr/bin),$(PORTSROOT))
boot: components
	@$(MAKE) -s -C $(DESKBOOT)/Natives
	@$(MAKE) -s -C $(DESKBOOT)/Configure
	@python3 -I $(TOOLS)/mkboot/mkboot --desktopboot $(DESKBOOT) --out '$(WORK)/disc/!Boot' \
	   --zip $(ROOT)/../Reference/dl/HardDisc4.5.30.zip --nettime $(NETTIME)/$(WORK)/NetTime \
	   --utility $(OSVER) --translator $(TRANSLATOR) --report $(WORK)/disc/rmensure \
	   --modules $(MODULES) $(if $(USR),--usr $(USR)) $(if $(UNIXROOT),--unixroot $(UNIXROOT))
	@# passwd, su and sudo, over the Users SWIs (Doc.Plans.Users2, 3.5;
	@# Doc.Plans.RunAs), in !Unix's bin.
	@mkdir -p '$(WORK)/disc/!Boot/Resources/!Unix/bin'
	@cp $(USERS)/$(WORK)/bin/passwd,e1f $(USERS)/$(WORK)/bin/su,e1f $(USERS)/$(WORK)/bin/sudo,e1f $(KEYRING)/$(WORK)/bin/keyring,e1f '$(WORK)/disc/!Boot/Resources/!Unix/bin/'
	@# locate, over the file index (Doc.Plans.FileSearch 6).
	@cp $(FILEINDEX)/$(WORK)/locate,e1f '$(WORK)/disc/!Boot/Resources/!Unix/bin/'
	@# The tree's own applications in $.Apps: !Camera, !Remote, !Scan
	@# (Tools.mkdiscapps), where a person finds them.
	@CROSS=$(CROSS) bash ../../Tools/mkdiscapps '$(WORK)/disc/Apps'
	@# /lib/ld-musl-aarch64.so.1, musl's libc.so, which is its own dynamic
	@# loader, and libc.so, a second copy, for dynamically linked ports (FAT
	@# has no links; Doc.Plans.UnixEnv 1.3).  Our own programs are static.
	@$(MAKE) -s -C $(CLIB) sdk
	@mkdir -p '$(WORK)/disc/!Boot/Resources/!Unix/lib'
	$(if $(UNIXROOT),,@cp $(CLIB)/$(WORK)/sdk/riscos64/lib/libc.so '$(WORK)/disc/!Boot/Resources/!Unix/lib/ld-musl-aarch64.so.1,ffd')
	$(if $(UNIXROOT),,@cp $(CLIB)/$(WORK)/sdk/riscos64/lib/libc.so '$(WORK)/disc/!Boot/Resources/!Unix/lib/libc.so,ffd')

# The same ROM without the Desktop module, for the tests that drive the *
# prompt.  Those type a hundred commands at it and check every line that
# comes back; a desktop started on top of the prompt is not part of what
# they are testing, and it writes to the same console.  The shipped image
# boots into the desktop; this one has no *Desktop to run, so it stops at
# the prompt.
MODULES_NO_DESKTOP := $(filter-out $(DESKTOP)/$(WORK)/Desktop,$(MODULES))

$(WORK)/test-prompt/kernel8.img: components
	@mkdir -p $(dir $@)
	@$(ROMLINK) -b $(BASE) -o $@ $(HAL)/$(WORK)/hal.elf@0 \
	            $(KERNEL)/$(WORK)/kernel.elf@$(KOFFSET) -m $(MODULES_NO_DESKTOP) > /dev/null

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

# A card image for testers, from Tools.pi.mkimage.list: work/RiscOS-64-
# <version>-<date>.img and .img.xz (Doc.Testing.CardImage).
# gmake image [CARD_VERSION=<v>] [CARD_SIZE=<MiB>]
# CARD_SIZE 7200: laid out for an 8 GB card, the smallest supported (Andy,
# 09/12/2026).  The card's parts built outside the image (the App Store,
# !UnixGUI and AppsUnix, the SDK: Tools.card.mkparts) come first, and
# mkimage ends by running Tools.cardcheck on the finished image: a part the
# ports' long build has not made is PENDING and fails the build unless
# CARD_ALLOW_PENDING=1.
CARD_VERSION ?= dev
CARD_SIZE    ?= 7200
image: all
	bash ../../Tools/card/mkparts
	python3 ../../Tools/pi/mkimage --version $(CARD_VERSION) --size $(CARD_SIZE)

run: $(IMAGE)
	$(QEMU) $(QEMUARGS) -kernel $(IMAGE) -serial mon:stdio

test: $(IMAGE) $(WORK)/test-prompt/kernel8.img \
      $(foreach t,$(FAULT_TESTS),$(WORK)/test-$(t)/kernel8.img)
	@$(MAKE) -s -C $(KERNEL) reference-check
	@TIMEOUT=600 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot \
	  $(WORK)/test-prompt/kernel8.img test/boot.expected test/boot.input
	@QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot \
	  $(WORK)/test-prompt/kernel8.img test/escape.pattern test/escape.input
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
	# A Btrfs card made and filled by Linux (test.mkbtrfscard: mkfs.btrfs,
	# a loop mount, zlib, LZO and zstd, a subvolume and a snapshot), read
	# and written by Btrfs, its tools run and its second partition
	# formatted (Doc.Plans.Btrfs), then read back by Linux
	# (test.checkbtrfscard); the card is deleted afterwards.
	@python3 test/mkbtrfscard $(WORK)/btrfscard.img > /dev/null
	@TIMEOUT=400 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
	  -drive file=$(WORK)/btrfscard.img,if=sd,format=raw" sh test/boot $(WORK)/test-prompt/kernel8.img \
	  test/btrfs.pattern test/btrfs.input
	@python3 test/checkbtrfscard $(WORK)/btrfscard.img
	@rm -f $(WORK)/btrfscard.img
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
	# that self-test's line only.
	@python3 test/mkcard $(WORK)/bootcard.img $(KERNEL)/test/$(WORK)/TestProg --boot > /dev/null
	@TIMEOUT=400 QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS) \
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
	@set -e; for t in $(FAULT_TESTS); do \
	  QEMU="$(QEMU)" QEMUARGS="$(QEMUARGS)" sh test/boot $(WORK)/test-$$t/kernel8.img \
	    test/$$t.pattern; \
	done

clean:
	rm -rf $(WORK)
