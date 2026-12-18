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
# The native Configure plug-ins (ReadMe): work/Configure/!<name>, for
# !Boot.RO800Hook.Res.Configure (Tools.mkboot puts them there).

include ../../../../Tools/mk/aarch64.mk
include ../../../../Tools/mk/sdk.mk

WORK     := work
OBJ      := $(WORK)/o
OUT      := $(WORK)/Configure
WIFI     := ../../../Networking/WiFi
BT       := ../../../HWSupport/Bluetooth
TRYBOOT  := ../../../Programmer/TryBoot
KBFLASH  := ../../../Programmer/KBFlash

.PHONY: all clean test FORCE
.SECONDARY:

all: $(OUT)/!BootLoader/!RunImage,e1f $(OUT)/!UnixSetup/!RunImage,e1f \
     $(OUT)/!LockSetup/!RunImage,e1f $(OUT)/!TaskWinSetup/!RunImage,e1f $(OUT)/!SSHSetup/!RunImage,e1f \
     $(OUT)/!VNCSetup/!RunImage,e1f $(OUT)/!RDPSetup/!RunImage,e1f $(OUT)/!ScrnSetup/!RunImage,e1f $(OUT)/!DiscSetup/!RunImage,e1f \
     $(OUT)/!RAMSetup/!RunImage,e1f $(OUT)/!WaylandSetup/!RunImage,e1f $(OUT)/!WindSetup/!RunImage,e1f \
     $(OUT)/!InetSetup/!RunImage,e1f $(OUT)/!MousSetup/!RunImage,e1f $(OUT)/!CPUSetup/!RunImage,e1f \
     $(OUT)/!MemSetup/!RunImage,e1f $(OUT)/!BoardSetup/!RunImage,e1f $(OUT)/!BoardSetup/KBFlash,ffa $(OUT)/!ShareSetup/!RunImage,e1f \
     $(OUT)/!AcctSetup/!RunImage,e1f $(OUT)/!WineSetup/!RunImage,e1f $(OUT)/!ThmeSetup/!RunImage,e1f $(OUT)/!CamSetup/!RunImage,e1f $(OUT)/!FilrSetup/!RunImage,e1f $(OUT)/!PinSetup/!RunImage,e1f $(OUT)/!JobSetup/!RunImage,e1f $(OUT)/!FireSetup/!RunImage,e1f $(OUT)/!SecSetup/!RunImage,e1f $(OUT)/!JoySetup/!RunImage,e1f \
     $(OUT)/!PrntSetup/!RunImage,e1f $(OUT)/!DeskSetup/!RunImage,e1f $(OUT)/!SoundSetup/!RunImage,e1f $(OUT)/!BinSetup/!RunImage,e1f $(OUT)/!AISetup/!RunImage,e1f $(OUT)/!PhoneSetup/!RunImage,e1f $(OUT)/!CastSetup/!RunImage,e1f $(OUT)/!IconBarSetup/!RunImage,e1f $(OUT)/!RAIDSetup/!RunImage,e1f $(OUT)/!VMSetup/!RunImage,e1f $(OUT)/!TimeSetup/!RunImage,e1f $(OUT)/!KbdSetup/!RunImage,e1f $(OUT)/!SysMerge/!RunImage,e1f $(WORK)/Properties/!Properties/!RunImage,e1f $(WORK)/stubs $(WORK)/iconsdone $(WORK)/App/!Configure/!RunImage,e1f

$(WORK)/inc/plugin.h: h/plugin
	@mkdir -p $(WORK)/inc
	cp $< $@

# Configure's Find index, which the desktop search shares (FileIndex).
$(WORK)/inc/pagewords.h: h/pagewords
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/screenfiles.h: h/screenfiles
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Mouse page's text (c.mousefiles) and the USB module's pointer SWIs.
$(WORK)/inc/winereg.h: h/winereg
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Scheduled jobs page's: the Scheduler module's SWIs and its rules
# (Programmer.Scheduler h.scheduler, h.when, c.when).
SCHEDULER := ../../../Programmer/Scheduler

$(WORK)/inc/scheduler.h: $(SCHEDULER)/h/scheduler
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/when.h: $(SCHEDULER)/h/when
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/when.o: $(SCHEDULER)/c/when $(WORK)/inc/when.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

# The Discs page's formats and actions (Doc.Interface.FSExtensions):
# KernelLib's property lists and FSExtend's numbers, plain C.
KERNELLIB_DIR := ../../../Lib/KernelLib
$(WORK)/inc/fsx.h: $(KERNELLIB_DIR)/h/fsx
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/fsextend.h: $(KERNELLIB_DIR)/h/fsextend
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/fsx.o: $(KERNELLIB_DIR)/c/fsx $(WORK)/inc/fsx.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

# The partition type each format wants (KernelLib h.parttypes), the
# kernel's own table.
$(WORK)/inc/parttypes.h: $(KERNELLIB_DIR)/h/parttypes
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/discmgr.o: $(WORK)/inc/fsx.h $(WORK)/inc/fsextend.h $(WORK)/inc/parttypes.h $(WORK)/inc/bin.h

# The Theme page's files (c.themefiles), which test.themetest checks.
$(WORK)/inc/themefiles.h: h/themefiles
	@mkdir -p $(WORK)/inc
	cp $< $@

# The pages made in the Network page's manner (h.uipage: c.uikit, c.uipage)
# and their own headers.
UI_HEADERS := $(WORK)/inc/uipage.h $(WORK)/inc/jobpage.h $(WORK)/inc/raidpage.h $(WORK)/inc/raid.h $(WORK)/inc/firepage.h $(WORK)/inc/secpage.h $(WORK)/inc/deskpage.h \
              $(WORK)/inc/filerpage.h $(WORK)/inc/proppage.h $(WORK)/inc/pinpage.h $(WORK)/inc/themepage.h $(WORK)/inc/sndpage.h \
              $(WORK)/inc/prntpage.h $(WORK)/inc/printspool.h $(WORK)/inc/netprint.h \
              $(WORK)/inc/binpage.h $(WORK)/inc/vmcfgpage.h $(WORK)/inc/vmdef.h $(WORK)/inc/vmm.h $(WORK)/inc/qcow2.h $(WORK)/inc/vmcat.h $(WORK)/inc/vmget.h $(WORK)/inc/bin.h $(WORK)/inc/phonepage.h $(WORK)/inc/castpage.h $(WORK)/inc/barpage.h $(WORK)/inc/weather.h \
              $(WORK)/inc/aipage.h $(WORK)/inc/aijson.h $(WORK)/inc/aiswi.h $(WORK)/inc/timepage.h $(WORK)/inc/kbdpage.h $(WORK)/inc/syspage.h $(WORK)/inc/sysmerge.h $(WORK)/inc/sysupdate.h $(WORK)/inc/sysinstall.h
UI_OBJS    := $(OBJ)/uikit.o $(OBJ)/uipage.o

$(WORK)/inc/kbdpage.h: h/kbdpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/uipage.h: h/uipage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/pinpage.h: h/pinpage $(WORK)/inc/pinpanels.h $(WORK)/inc/panelfile.h
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Widgets list (Doc.Interface.PinboardPanels): the panels' numbers
# (KernelLib h.pinpanels) and the Pinboard's placement file (c.panelfile).
$(WORK)/inc/pinpanels.h: ../../../Lib/KernelLib/h/pinpanels
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/panelfile.h: ../../../Desktop/Pinboard/h/panelfile
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/panelfile.o: ../../../Desktop/Pinboard/c/panelfile $(WORK)/inc/panelfile.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

# The Pinboard page says which place the weather card found for the name
# typed, from the Pinboard's own reading of Choices:Pinboard.Weather
# (Desktop.Pinboard c.weather, h.weather).
PINBOARD := ../../../Desktop/Pinboard

$(WORK)/inc/weather.h: $(PINBOARD)/h/weather
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/weather.o: $(PINBOARD)/c/weather $(WORK)/inc/weather.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

# The Bin page's (h.binpage) and the Bin's own code (Desktop.Filer c.bin,
# h.bin), shared with the Filer and Filer_Action.
FILER := ../../../Desktop/Filer

$(WORK)/inc/binpage.h: h/binpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/syspage.h: h/syspage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/sysmerge.h: h/sysmerge
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/sysupdate.h: h/sysupdate
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/sysinstall.h: h/sysinstall
	@mkdir -p $(WORK)/inc
	cp $< $@

# The update package's checks (c.sysupdate): SHA-256 and SHA-512 from
# mbedTLS, Ed25519 from dropbear through the SFTPFS module's c.curve25519
# (TweetNaCl, public domain; dropbear's MIT licence), as the host test
# builds them; upstream code, so its own warnings are not ours.
SY_MBEDTLS  := ../../../Lib/mbedTLS/upstream
SY_DROPBEAR := $(abspath ../../../Networking/SSHServer/upstream/dropbear/src/curve25519.c)
SY_UPFLAGS  := $(filter-out -Werror -Wshadow -Wstrict-prototypes -Wmissing-prototypes,$(SDK_CFLAGS)) -w \
               -I$(SY_MBEDTLS)/include -I$(WORK)/inc -DMBEDTLS_USER_CONFIG_FILE='"sysmbedtls.h"'

$(WORK)/inc/sysmbedtls.h: h/sysmbedtls
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/mbed_%.o: $(SY_MBEDTLS)/library/%.c $(WORK)/inc/sysmbedtls.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SY_UPFLAGS) -c -o $@ $<

$(OBJ)/sy_curve25519.o: ../../../Networking/SFTPFS/c/curve25519 $(SY_DROPBEAR) $(WORK)/inc/sysmbedtls.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SY_UPFLAGS) -DDROPBEAR_CURVE25519_C='"$(SY_DROPBEAR)"' -x c -c -o $@ $<

$(OBJ)/sysupdate.o: CFLAGS_EXTRA := -I$(SY_MBEDTLS)/include -DMBEDTLS_USER_CONFIG_FILE='"sysmbedtls.h"'
$(OBJ)/sysupdate.o: $(WORK)/inc/sysmbedtls.h

$(WORK)/inc/aipage.h: h/aipage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/aijson.h: ../../../Desktop/AI/h/aijson
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/aiswi.h: ../../../Desktop/AI/h/aiswi
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/phonepage.h: h/phonepage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/castpage.h: h/castpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/barpage.h: h/barpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/timepage.h: h/timepage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/bin.h: $(FILER)/h/bin
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/bin.o: $(FILER)/c/bin $(WORK)/inc/bin.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/inc/themepage.h: h/themepage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/proppage.h: h/proppage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/filerpage.h: h/filerpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/deskpage.h: h/deskpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/sndpage.h: h/sndpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/secpage.h: h/secpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/firepage.h: h/firepage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/jobpage.h: h/jobpage
	@mkdir -p $(WORK)/inc
	cp $< $@

# RAID (c.raidsetup, c.raidlayout; Doc.Plans.RAID 7), on the RAID module's SWIs
# (Sources.HWSupport.RAID h.raid); its icon mkicons' co_raid.
$(WORK)/inc/raidpage.h: h/raidpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/raid.h: ../../../HWSupport/RAID/h/raid
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/rows.h: h/rows
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/discenc.h: h/discenc
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Board page's keyboard firmware (c.kbfiles, c.kbfetch) and KBFlash's
# SWIs.
$(WORK)/inc/kbfiles.h: h/kbfiles
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/kbfetch.h: h/kbfetch
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/kbhttp.h: h/kbhttp
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/kbflash.h: $(KBFLASH)/h/kbflash
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Board page's copying (c.bootcopy), which test.boardtest runs here.
$(WORK)/inc/bootcopy.h: h/bootcopy
	@mkdir -p $(WORK)/inc
	cp $< $@

# The install itself (c.installer, 14/12/2026).
$(WORK)/inc/installer.h: h/installer
	@mkdir -p $(WORK)/inc
	cp $< $@

# Its boot arguments file (c.bootargs), and OS_BootOrder's records
# (KernelLib h.bootorder, Doc.Interface.BootDevices 3).
$(WORK)/inc/bootargs.h: h/bootargs
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/bootorder.h: ../../../Lib/KernelLib/h/bootorder
	@mkdir -p $(WORK)/inc
	cp $< $@

# And its reading of an ADFS map's free space (c.adfsmap).
$(WORK)/inc/adfsmap.h: h/adfsmap
	@mkdir -p $(WORK)/inc
	cp $< $@

# The shares list's text (KernelLib h.shares, c.shares), for the File
# sharing page: plain C, compiled in here as the modules link it.
$(WORK)/inc/shares.h: ../../../Lib/KernelLib/h/shares
	@mkdir -p $(WORK)/inc
	cp $< $@

# The online accounts' text (KernelLib h.drives, c.drives), for the Online
# Accounts page, as the shares list is compiled in.
$(WORK)/inc/drives.h: ../../../Lib/KernelLib/h/drives
	@mkdir -p $(WORK)/inc
	cp $< $@

# The machine's name (KernelLib h.machname, c.machname): the Network page
# shows the board's own while none is set, as the modules give it.
$(WORK)/inc/machname.h: ../../../Lib/KernelLib/h/machname
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/machname.o: ../../../Lib/KernelLib/c/machname $(WORK)/inc/machname.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(OBJ)/drives.o: ../../../Lib/KernelLib/c/drives $(WORK)/inc/drives.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(OBJ)/shares.o: ../../../Lib/KernelLib/c/shares $(WORK)/inc/shares.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/inc/mousefiles.h: h/mousefiles
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Archives page's text (c.archfiles), which test.archtest checks.
$(WORK)/inc/archfiles.h: h/archfiles
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/usbpointer.h: ../../../HWSupport/USB/h/usbpointer
	@mkdir -p $(WORK)/inc
	cp $< $@

# The Network page's headers, and the modules' it reads: DHCP_Status's
# record and the Internet module's Socket_Sysctl records.
NET_HEADERS := $(WORK)/inc/uipage.h $(WORK)/inc/netfiles.h $(WORK)/inc/netpage.h $(WORK)/inc/dhcpstatus.h $(WORK)/inc/inetstat.h \
               $(WORK)/inc/dnssd.h $(WORK)/inc/machname.h

$(WORK)/inc/netfiles.h: h/netfiles
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/netpage.h: h/netpage
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/dhcpstatus.h: ../../../Networking/DHCP/h/dhcpstatus
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/inetstat.h: ../../../Lib/KernelLib/h/inetstat
	@mkdir -p $(WORK)/inc
	cp $< $@

$(WORK)/inc/dnssd.h: ../../../Lib/KernelLib/h/dnssd
	@mkdir -p $(WORK)/inc
	cp $< $@

# GraphicsV 40 Scanout's calls (KernelLib h.scanout), for the Windows
# page's question whether the display can have hardware planes.
$(WORK)/inc/scanout.h: ../../../Lib/KernelLib/h/scanout
	@mkdir -p $(WORK)/inc
	cp $< $@

# Text in the current alphabet (the ellipsis, the degree sign).
$(WORK)/inc/alphabet.h: ../../../Lib/KernelLib/h/alphabet
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/%.o: c/% $(WORK)/inc/alphabet.h $(WORK)/inc/plugin.h $(WORK)/inc/pagewords.h $(WORK)/inc/screenfiles.h $(NET_HEADERS) \
             $(WORK)/inc/mousefiles.h $(WORK)/inc/usbpointer.h $(WORK)/inc/rows.h $(WORK)/inc/discenc.h \
             $(WORK)/inc/bootcopy.h $(WORK)/inc/bootargs.h $(WORK)/inc/bootorder.h \
             $(WORK)/inc/installer.h $(WORK)/inc/parttypes.h $(WORK)/inc/adfsmap.h $(WORK)/inc/shares.h $(WORK)/inc/drives.h \
             $(WORK)/inc/winereg.h $(WORK)/inc/kbfiles.h $(WORK)/inc/kbfetch.h $(WORK)/inc/kbhttp.h $(WORK)/inc/kbflash.h \
             $(WORK)/inc/themefiles.h $(WORK)/inc/archfiles.h $(WORK)/inc/scheduler.h $(WORK)/inc/when.h \
             $(WORK)/inc/scanout.h $(UI_HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc $(CFLAGS_EXTRA) -x c -c -o $@ $<

$(WORK)/res/BootLoader/Templates $(WORK)/res/UnixSetup/Templates \
$(WORK)/res/UsersSetup/Templates $(WORK)/res/TaskWinSetup/Templates $(WORK)/res/SSHSetup/Templates \
$(WORK)/res/VNCSetup/Templates $(WORK)/res/RDPSetup/Templates $(WORK)/res/DisplaySetup/Templates \
$(WORK)/res/DiscManager/Templates $(WORK)/res/RAMSetup/Templates $(WORK)/res/WaylandSetup/Templates $(WORK)/res/CPUSetup/Templates \
$(WORK)/res/MemSetup/Templates \
$(WORK)/res/WindowSetup/Templates $(WORK)/res/NetSetup/Templates \
$(WORK)/res/MouseSetup/Templates $(WORK)/res/BoardSetup/Templates \
$(WORK)/res/ShareSetup/Templates $(WORK)/res/AcctSetup/Templates $(WORK)/res/WineSetup/Templates \
$(WORK)/res/ThemeSetup/Templates $(WORK)/res/CameraSetup/Templates $(WORK)/res/FilerSetup/Templates $(WORK)/res/Properties/Templates $(WORK)/res/PinSetup/Templates $(WORK)/res/FireSetup/Templates $(WORK)/res/SecSetup/Templates $(WORK)/res/JoySetup/Templates $(WORK)/res/JobSetup/Templates $(WORK)/res/PrntSetup/Templates $(WORK)/res/DeskSetup/Templates $(WORK)/res/SoundSetup/Templates $(WORK)/res/BinSetup/Templates $(WORK)/res/AISetup/Templates $(WORK)/res/PhoneSetup/Templates $(WORK)/res/CastSetup/Templates $(WORK)/res/IconBarSetup/Templates $(WORK)/res/RAIDSetup/Templates $(WORK)/res/VMSetup/Templates $(WORK)/res/TimeSetup/Templates $(WORK)/res/KbdSetup/Templates $(WORK)/res/SystemSetup/Templates $(WORK)/res/ConfigApp/Templates &: mkres ../../../../Tools/mk/wimpgrid.py
	@python3 -I mkres $(WORK)/res > /dev/null

# A page: its source directory (1), its C file (2) and the name it is
# published under in RO800Hook.Res.Configure (3).
define page
$(WORK)/$(1).elf: $(OBJ)/$(2).o $(OBJ)/plugin.o $(EXTRA_$(1)) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $$@ $(OBJ)/$(2).o $(OBJ)/plugin.o $(EXTRA_$(1))

$(OUT)/!$(3)/!RunImage,e1f: $(WORK)/$(1).elf $(WORK)/res/$(1)/Templates $(1)/!Run,feb $(1)/Messages
	@mkdir -p $(OUT)/!$(3)
	$(CROSS)strip -o $$@ $$<
	cp $(1)/!Run,feb $(1)/Messages $(WORK)/res/$(1)/Templates $(OUT)/!$(3)/
	mv $(OUT)/!$(3)/Templates $(OUT)/!$(3)/Templates,fec
	mv $(OUT)/!$(3)/Messages $(OUT)/!$(3)/Messages,fff
endef
$(eval $(call page,BootLoader,bootloader,BootLoader))
$(eval $(call page,UnixSetup,unixsetup,UnixSetup))
# The Users page is published as !LockSetup.  5.30's Configure lists every
# !* directory in each BootResources:Configure on the path and keeps the
# first of a name (Config2Main c.Plugin, plugin_scan); it has no way to hide
# one.  RO800Hook.Res comes first on 8.00's path (RO800Paths), so the Users
# page, which does FSLock's job (Doc.Plans.Users2 3.6), takes Lock's place:
# one Users icon and no Lock on 8.00, 5.30's Lock on older OSes, and the
# shared RO500Hook untouched (Andy, 18/11: no Lock entry).
$(eval $(call page,UsersSetup,userssetup,LockSetup))
$(eval $(call page,TaskWinSetup,taskwinsetup,TaskWinSetup))
$(eval $(call page,SSHSetup,sshsetup,SSHSetup))
$(eval $(call page,VNCSetup,vncsetup,VNCSetup))
$(eval $(call page,RDPSetup,rdpsetup,RDPSetup))
# The screen and displays page is published as !ScrnSetup, in 5.30 Screen's
# place on 8.00 as the Users page takes Lock's (above; Andy, 19/11/2026),
# with 5.30 Screen's own icon, co_screen (HardDisc4 RO500Hook's !ScrnSetup
# CoSprites, copied in iconsdone).
# c.screenfiles: the text of the files it writes, which test.screentest
# checks on this computer ("gmake test").
EXTRA_DisplaySetup := $(OBJ)/screenfiles.o
$(eval $(call page,DisplaySetup,displaysetup,ScrnSetup))
# The disc manager is the Discs page, published as !DiscSetup, in 5.30
# Discs' place on 8.00 as the Users page takes Lock's (Andy, 20/11/2026:
# Doc.Plans.DiscManager D2), with 5.30 Discs' own icon, co_discs (copied
# in iconsdone).  The RAM discs page is its own, !RAMSetup, its icon
# mkicons' co_ramdisc.
EXTRA_DiscManager := $(OBJ)/rows.o $(OBJ)/fsx.o $(OBJ)/bin.o $(OBJ)/discenc.o
$(eval $(call page,DiscManager,discmgr,DiscSetup))
$(eval $(call page,RAMSetup,ramsetup,RAMSetup))
# Wayland (c.waylandsetup), its icon mkicons' co_wayland.
$(eval $(call page,WaylandSetup,waylandsetup,WaylandSetup))
# Windows (c.windsetup), published as !WindSetup in 5.30 Windows' place on
# 8.00 as the Users page takes Lock's (Doc.Plans.V3DEffects 5; Andy,
# 20/11/2026), with 5.30 Windows' own icon, co_windows (copied in
# iconsdone), until mkicons draws it.
$(eval $(call page,WindowSetup,windsetup,WindSetup))
# Network (c.netsetup, its layout c.netlayout, its model c.netmodel, its
# files c.netfiles;
# Doc.Plans.Network), published as !InetSetup, in 5.30 !InetSetup's place
# on 8.00 as the Users page takes Lock's (decision N1; disc manager D2),
# with 5.30's own co_network icon (copied in iconsdone) and its sprites
# (mkicons' ns_*).
EXTRA_NetSetup := $(OBJ)/netlayout.o $(OBJ)/netmodel.o $(OBJ)/netfiles.o $(OBJ)/uikit.o $(OBJ)/machname.o
$(eval $(call page,NetSetup,netsetup,InetSetup))
# Mouse (c.mousesetup, its boot file c.mousefiles), published as
# !MousSetup in 5.30 Mouse's place on 8.00 as the Users page takes Lock's
# (Andy, 23/11/2026: one universal page, what a machine lacks greyed),
# with 5.30 Mouse's own icon, co_mouse (copied in iconsdone).
EXTRA_MouseSetup := $(OBJ)/mousefiles.o
$(eval $(call page,MouseSetup,mousesetup,MousSetup))
# Processor (c.cpusetup; CPUPerf, HWSupport.CPUPerf), published as
# !CPUSetup, with its own icon (mkicons' grid_cpu: a chip with ARM on it).
$(eval $(call page,CPUSetup,cpusetup,CPUSetup))
# Controllers (c.joysetup, Doc.Plans.GameControllers 3): the Joystick
# module's pads and a live test of each; its icon mkicons' grid_joy.
$(eval $(call page,JoySetup,joysetup,JoySetup))
# Camera (c.camsetup; the Camera module, HWSupport.Camera; Doc.Plans.Webcam
# 2f), published as !CamSetup, with its own icon (mkicons' grid_camera).
$(eval $(call page,CameraSetup,camsetup,CamSetup))
# Memory (c.memsetup; compressed memory, Doc.Plans.Swap 2.7), published as
# !MemSetup, its icon mkicons' co_memory (a memory module).
$(eval $(call page,MemSetup,memsetup,MemSetup))
# Board (c.boardsetup): what the board is, from its HAL, and Install to
# another disc (c.bootcopy, c.bootargs and c.adfsmap, tested here by test.boardtest and
# test.gcopy), published as
# !BoardSetup with its own icon (mkicons' grid_board: a circuit board).
# And the keyboard and touchpad firmware (c.kbfiles, tested here by
# test.kbtest; c.kbfetch, HTTPS through AcornSSL) on KBFlash's SWIs, the
# module carried in !BoardSetup and loaded when wanted.
EXTRA_BoardSetup := $(OBJ)/installer.o $(OBJ)/bootcopy.o $(OBJ)/bootargs.o $(OBJ)/adfsmap.o $(OBJ)/kbfiles.o $(OBJ)/kbfetch.o $(OBJ)/kbhttp.o
$(eval $(call page,BoardSetup,boardsetup,BoardSetup))

$(KBFLASH)/$(WORK)/KBFlash: FORCE
	@$(MAKE) -s -C $(KBFLASH)

$(OUT)/!BoardSetup/KBFlash,ffa: $(KBFLASH)/$(WORK)/KBFlash $(OUT)/!BoardSetup/!RunImage,e1f
	cp $< $@
# File sharing (c.sharesetup; Doc.Plans.FileSharing), the shares list's
# text from KernelLib (c.shares), its icon mkicons' co_share.
EXTRA_ShareSetup := $(OBJ)/shares.o
$(eval $(call page,ShareSetup,sharesetup,ShareSetup))
# Online Accounts (c.acctsetup; Doc.Plans.FileSharing 5b), the accounts'
# text from KernelLib (c.drives), its icon mkicons' co_accounts.
EXTRA_AcctSetup := $(OBJ)/drives.o
$(eval $(call page,AcctSetup,acctsetup,AcctSetup))
EXTRA_WineSetup := $(OBJ)/winereg.o
$(eval $(call page,WineSetup,winesetup,WineSetup))
# Firewall (c.firesetup; Doc.Plans.Firewall), the Internet module's, its
# icon mkicons' co_firewall.
EXTRA_FireSetup := $(OBJ)/firelayout.o $(UI_OBJS)
$(eval $(call page,FireSetup,firesetup,FireSetup))
# Security (c.secsetup, c.seclayout; Doc.Plans.Security, Kernel h.security):
# the protections' switches and exceptions, its icon mkicons' co_security.
EXTRA_SecSetup := $(OBJ)/seclayout.o $(UI_OBJS)
$(eval $(call page,SecSetup,secsetup,SecSetup))
# Virtual machines (c.vmsetup, c.vmcfglayout; Doc.Plans.Hypervisor 10): the settings and the list of
# machines running are !VMs' own (Sources.Apps.VMs c.vmdef, h.vmdef), its icon mkicons' co_vms.
VMS := ../../../Apps/VMs

$(WORK)/inc/vmcfgpage.h: h/vmcfgpage
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/vmdef.h: $(VMS)/h/vmdef
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/vmm.h: $(VMS)/h/vmm
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/qcow2.h: $(VMS)/h/qcow2
	@mkdir -p $(WORK)/inc
	cp $< $@
$(OBJ)/vmdef.o: $(VMS)/c/vmdef $(WORK)/inc/vmdef.h $(WORK)/inc/vmm.h $(WORK)/inc/qcow2.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(WORK)/inc/vmcat.h: $(VMS)/h/vmcat
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/vmget.h: $(VMS)/h/vmget
	@mkdir -p $(WORK)/inc
	cp $< $@
$(OBJ)/vmcat.o: $(VMS)/c/vmcat $(WORK)/inc/vmcat.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
$(OBJ)/vmget.o: $(VMS)/c/vmget $(WORK)/inc/vmget.h $(WORK)/inc/vmcat.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
EXTRA_VMSetup := $(OBJ)/vmcfglayout.o $(OBJ)/vmdef.o $(OBJ)/vmcat.o $(OBJ)/vmget.o $(UI_OBJS)
$(eval $(call page,VMSetup,vmsetup,VMSetup))

# Desktops (c.desksetup, c.desklayout; Doc.Plans.VirtualDesktops), its own
# entry since 04/12/2026, the desktops taken off the Windows page; its icon
# mkicons' co_desks.
EXTRA_DeskSetup := $(OBJ)/desklayout.o $(UI_OBJS)
# Keyboard (c.kbdsetup, c.kbdlayout; Doc.Interface.Keyboard), published as
# !KbdSetup in 5.30 Keyboard's place on 8.00 as the Users page takes Lock's,
# with 5.30 Keyboard's own icon, co_keyboard (copied in iconsdone).
EXTRA_KbdSetup := $(OBJ)/kbdlayout.o $(UI_OBJS)
$(eval $(call page,KbdSetup,kbdsetup,KbdSetup))
$(eval $(call page,DeskSetup,desksetup,DeskSetup))
# Time and date (c.timesetup, c.timelayout; h.timepage), published as
# !TimeSetup in 5.30 TimeSetup's place on 8.00 (!Alarm's "Set clock..."
# starts BootResources:Configure.!TimeSetup), with 5.30's own icon,
# co_time (copied in iconsdone).
EXTRA_TimeSetup := $(OBJ)/timelayout.o $(UI_OBJS)
$(eval $(call page,TimeSetup,timesetup,TimeSetup))
# Sound in the Modern look (c.sndsetup, c.sndlayout), published as
# !SoundSetup beside 5.30's !SndSetup: Configure lists one or the other by
# the look (c.configure), so Classic keeps 5.30's page; its icon 5.30's
# co_sound (the Modern theme's own in Modern).
EXTRA_SoundSetup := $(OBJ)/sndlayout.o $(UI_OBJS)
$(eval $(call page,SoundSetup,sndsetup,SoundSetup))
# Configure itself (c.configure), !Configure for !Boot.RO800Hook.Res
# (Tools.mkboot puts work/App/!Configure there), on the page toolkit.
$(WORK)/ConfigApp.elf: $(OBJ)/configure.o $(OBJ)/plugin.o $(UI_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/configure.o $(OBJ)/plugin.o $(UI_OBJS)

$(WORK)/App/!Configure/!RunImage,e1f: $(WORK)/ConfigApp.elf $(WORK)/res/ConfigApp/Templates ConfigApp/!Run,feb \
                                     ConfigApp/!Boot,feb ConfigApp/Messages ConfigApp/!Help
	@mkdir -p $(WORK)/App/!Configure
	$(CROSS)strip -o $@ $<
	cp ConfigApp/!Run,feb ConfigApp/!Boot,feb $(WORK)/App/!Configure/
	cp ConfigApp/Messages $(WORK)/App/!Configure/Messages,fff
	cp ConfigApp/!Help $(WORK)/App/!Configure/!Help,fff
	cp $(WORK)/res/ConfigApp/Templates $(WORK)/App/!Configure/Templates,fec

# Scheduled jobs (c.jobsetup; Doc.Plans.ScheduledJobs 5), on the Scheduler
# module's SWIs, with its rules (c.when) to show them; its icon mkicons'
# co_jobs.
EXTRA_JobSetup := $(OBJ)/when.o $(OBJ)/joblayout.o $(UI_OBJS)
$(eval $(call page,JobSetup,jobsetup,JobSetup))
EXTRA_RAIDSetup := $(OBJ)/raidlayout.o $(UI_OBJS)
$(eval $(call page,RAIDSetup,raidsetup,RAIDSetup))
# Printers (c.prntsetup, c.prntlayout; Doc.Plans.Printing 5), on the
# PrintSpool module's SWIs (Lib.KernelLib h.printspool); its icon mkicons'
# co_printers.
$(WORK)/inc/prntpage.h: h/prntpage
	@mkdir -p $(WORK)/inc
	cp $< $@
$(WORK)/inc/printspool.h: ../../../Lib/KernelLib/h/printspool
	@mkdir -p $(WORK)/inc
	cp $< $@
# The older-printer dialogue reads 5.30 printer definitions with
# NetPrinters' reader (c.prdefs), the one c.pdumper prints with.
NETPRINTERS := ../../../Networking/NetPrinters
$(WORK)/inc/netprint.h: $(NETPRINTERS)/h/netprint
	@mkdir -p $(WORK)/inc
	cp $< $@
$(OBJ)/prdefs.o: $(NETPRINTERS)/c/prdefs $(WORK)/inc/netprint.h $(SDK_LIBS)
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
EXTRA_PrntSetup := $(OBJ)/prntlayout.o $(OBJ)/prdefs.o $(UI_OBJS)
$(eval $(call page,PrntSetup,prntsetup,PrntSetup))
# Filer (c.filersetup, c.filerlayout), published as !FilrSetup in 5.30
# Filer's place on 8.00 as the Users page takes Lock's, with 5.30 Filer's
# own icon, co_filer (copied in iconsdone): 5.30's Filer settings, and
# since 04/12/2026 the Archives page (c.archfiles; Doc.Plans.Archives 2),
# file search (Doc.Plans.FileSearch 5) and thumbnails (Doc.Plans.
# Thumbnails 4) as its sections.  The Archives entry (!ArchSetup) went.
# The Filer's Properties window (c.propsetup, c.proplayout; Doc.Plans.FilerToolbar 4),
# built into work/Properties/!Properties, which Tools.mkboot puts in
# !Boot.RO800Hook.Res.  It reads the shares list as the File sharing page does.
EXTRA_Properties := $(OBJ)/proplayout.o $(OBJ)/shares.o $(UI_OBJS)
$(WORK)/Properties.elf: $(OBJ)/propsetup.o $(OBJ)/plugin.o $(EXTRA_Properties) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/propsetup.o $(OBJ)/plugin.o $(EXTRA_Properties)

$(WORK)/Properties/!Properties/!RunImage,e1f: $(WORK)/Properties.elf $(WORK)/res/Properties/Templates Properties/!Run,feb Properties/Messages
	@mkdir -p $(WORK)/Properties/!Properties
	$(CROSS)strip -o $@ $<
	cp Properties/!Run,feb Properties/Messages $(WORK)/res/Properties/Templates $(WORK)/Properties/!Properties/
	mv $(WORK)/Properties/!Properties/Templates $(WORK)/Properties/!Properties/Templates,fec
	mv $(WORK)/Properties/!Properties/Messages $(WORK)/Properties/!Properties/Messages,fff

EXTRA_FilerSetup := $(OBJ)/filerlayout.o $(OBJ)/archfiles.o $(UI_OBJS)
$(eval $(call page,FilerSetup,filersetup,FilrSetup))
# Pinboard (c.pinsetup, c.pinlayout), published as !PinSetup in 5.30
# Pinboard's place on 8.00, with 5.30 Pinboard's own icon, co_pinboard
# (copied in iconsdone) and its Sprites (mkicons pin_sprites: the
# pictures' thumbnails and the colour swatches, Doc.Plans.PinboardPage).
EXTRA_PinSetup := $(OBJ)/pinlayout.o $(OBJ)/weather.o $(OBJ)/panelfile.o $(UI_OBJS)
$(eval $(call page,PinSetup,pinsetup,PinSetup))
# The Bin (c.binsetup, c.binlayout; Desktop.Filer h.bin), its own page
# (Andy, 05/12/2026), its icon mkicons' co_bin.
EXTRA_BinSetup := $(OBJ)/binlayout.o $(OBJ)/bin.o $(UI_OBJS)
$(eval $(call page,BinSetup,binsetup,BinSetup))
# System (c.syssetup, c.syslayout; h.syspage), published as !SysMerge in
# 5.30 System Merge's place on 8.00 (as the Users page takes Lock's), with
# 5.30's own icon, co_system (copied in iconsdone): Text (UTF-8, *Configure
# Alphabet) and System resources (c.sysmerge: 5.30's System Merge).
EXTRA_SystemSetup := $(OBJ)/syslayout.o $(OBJ)/sysmerge.o $(OBJ)/sysupdate.o $(OBJ)/sysinstall.o \
                     $(OBJ)/kbfetch.o $(OBJ)/kbhttp.o $(OBJ)/aijson.o $(OBJ)/mbed_sha256.o $(OBJ)/mbed_sha512.o \
                     $(OBJ)/mbed_platform_util.o $(OBJ)/sy_curve25519.o $(UI_OBJS)
$(eval $(call page,SystemSetup,syssetup,SysMerge))
# The keys updates are checked with (h.sysupdate): the Ports key's public
# half (Ports/keys), which Tools.card.mkupdate signs with by default.
SY_KEYS := $(wildcard ../../../../Ports/keys/*.pub)
$(WORK)/syskeys: $(SY_KEYS) $(OUT)/!SysMerge/!RunImage,e1f
	mkdir -p $(OUT)/!SysMerge/Keys
	for k in $(SY_KEYS); do cp "$$k" "$(OUT)/!SysMerge/Keys/$$(basename "$$k" .pub)_pub,fff" || exit 1; done
	touch $@

all: $(WORK)/syskeys
# AI (c.aisetup, c.ailayout; Desktop.AI h.aiswi, c.aijson; Doc.Plans.AI 5.2,
# 6): Oak's settings, the models and the tools, its icon mkicons' co_ai.
$(OBJ)/aijson.o: ../../../Desktop/AI/c/aijson $(WORK)/inc/aijson.h $(SDK_LIBS)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<
EXTRA_AISetup := $(OBJ)/ailayout.o $(OBJ)/aijson.o $(UI_OBJS)
$(eval $(call page,AISetup,aisetup,AISetup))
# Phone (c.phonesetup, c.phonelayout; Networking.PhoneLink h.phonelinkapi,
# Doc.Plans.PhoneLink 6), its icon mkicons' co_phone.
EXTRA_PhoneSetup := $(OBJ)/phonelayout.o $(UI_OBJS)
$(eval $(call page,PhoneSetup,phonesetup,PhoneSetup))
# Casting (c.castsetup, c.castlayout; Networking.Cast h.castapi,
# Doc.Plans.Casting), its icon mkicons' co_cast.
EXTRA_CastSetup := $(OBJ)/castlayout.o $(UI_OBJS)
$(eval $(call page,CastSetup,castsetup,CastSetup))
# The Icon bar (c.barsetup, c.barlayout; Doc.Plans.IconBarPage), its icon
# mkicons' co_iconbar (and Themes.mkpaper's in Paper).
EXTRA_IconBarSetup := $(OBJ)/barlayout.o $(UI_OBJS)
$(eval $(call page,IconBarSetup,barsetup,IconBarSetup))
# Theme (c.themesetup, its files c.themefiles, tested here by
# test.themetest; Doc.Plans.ModernTheme 3.5), published as !ThmeSetup in
# 5.30 Theme's place on 8.00 as the Windows page takes Windows', with 5.30
# Theme's own icon, co_theme (copied in iconsdone), and the accent
# swatches (mkicons' tha*, 32 bits with alpha) in its Sprites; laid out by
# c.themelayout (h.themepage), opened inside Configure's window.
EXTRA_ThemeSetup := $(OBJ)/themefiles.o $(OBJ)/themelayout.o $(UI_OBJS)
$(eval $(call page,ThemeSetup,themesetup,ThmeSetup))

# The kernel's *TryBoot, which !BootLoader loads if it is not there.
# The Bluetooth entry: the ROM program's Messages and sprites, so
# Configure lists it, and a !Run that starts the ROM's.  (Wi-Fi's entry,
# !WiFiSetup, went with Doc.Plans.Network 7: Wi-Fi is on the Network page.)
$(WORK)/OpenApp.elf: $(OBJ)/openapp.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/openapp.o

$(WORK)/stubs: $(WORK)/OpenApp.elf $(TRYBOOT)/$(WORK)/TryBoot BTSetup/!Run,feb \
              BTSetup/Messages CrashSetup/!Run,feb CrashSetup/Messages $(OUT)/!BootLoader/!RunImage,e1f
	@mkdir -p $(OUT)/!BTSetup $(OUT)/!CrashSetup
	rm -rf $(OUT)/!WiFiSetup             # where an older build put Wi-Fi's entry
	rm -rf $(OUT)/!RecordSetup           # Screen recording: an application in Apps, not a page (05/12/2026)
	cp $(TRYBOOT)/$(WORK)/TryBoot $(OUT)/!BootLoader/TryBoot,ffa
	cp BTSetup/!Run,feb $(OUT)/!BTSetup/
	$(CROSS)strip -o $(OUT)/!BTSetup/OpenApp,e1f $(WORK)/OpenApp.elf
	cp BTSetup/Messages $(OUT)/!BTSetup/Messages,fff
	# Crash reports (Desktop.CrashRep): the same, opening !CrashRep's window.
	cp CrashSetup/!Run,feb $(OUT)/!CrashSetup/
	$(CROSS)strip -o $(OUT)/!CrashSetup/OpenApp,e1f $(WORK)/OpenApp.elf
	cp CrashSetup/Messages $(OUT)/!CrashSetup/Messages,fff
	touch $@

# The icons, to 5.30's standard (mkicons): each page's CoSprite, CoSprite22
# and CoSprite11, over what mkres made; the Users page's in !LockSetup.
$(WORK)/icons/BootLoader/CoSprite11: mkicons
	@python3 -I mkicons $(WORK)/icons > /dev/null

$(WORK)/iconsdone: $(WORK)/icons/BootLoader/CoSprite11 $(WORK)/stubs \
                   $(OUT)/!BootLoader/!RunImage,e1f $(OUT)/!UnixSetup/!RunImage,e1f \
                   $(OUT)/!LockSetup/!RunImage,e1f $(OUT)/!TaskWinSetup/!RunImage,e1f \
                   $(OUT)/!SSHSetup/!RunImage,e1f $(OUT)/!VNCSetup/!RunImage,e1f $(OUT)/!RDPSetup/!RunImage,e1f \
                   $(OUT)/!ScrnSetup/!RunImage,e1f $(OUT)/!DiscSetup/!RunImage,e1f \
                   $(OUT)/!RAMSetup/!RunImage,e1f $(OUT)/!WaylandSetup/!RunImage,e1f \
                   $(OUT)/!WindSetup/!RunImage,e1f $(OUT)/!InetSetup/!RunImage,e1f \
                   $(OUT)/!MousSetup/!RunImage,e1f $(OUT)/!CPUSetup/!RunImage,e1f \
                   $(OUT)/!MemSetup/!RunImage,e1f $(OUT)/!BoardSetup/!RunImage,e1f $(OUT)/!ShareSetup/!RunImage,e1f \
                   $(OUT)/!AcctSetup/!RunImage,e1f $(OUT)/!WineSetup/!RunImage,e1f \
                   $(OUT)/!CamSetup/!RunImage,e1f $(OUT)/!FilrSetup/!RunImage,e1f $(OUT)/!PinSetup/!RunImage,e1f $(OUT)/!FireSetup/!RunImage,e1f $(OUT)/!SecSetup/!RunImage,e1f $(OUT)/!JoySetup/!RunImage,e1f $(OUT)/!JobSetup/!RunImage,e1f \
                   $(OUT)/!PrntSetup/!RunImage,e1f $(OUT)/!DeskSetup/!RunImage,e1f $(OUT)/!SoundSetup/!RunImage,e1f $(OUT)/!ThmeSetup/!RunImage,e1f \
                   $(OUT)/!BinSetup/!RunImage,e1f $(OUT)/!AISetup/!RunImage,e1f $(OUT)/!PhoneSetup/!RunImage,e1f $(OUT)/!CastSetup/!RunImage,e1f \
                   $(OUT)/!IconBarSetup/!RunImage,e1f $(OUT)/!RAIDSetup/!RunImage,e1f $(OUT)/!VMSetup/!RunImage,e1f \
                   $(OUT)/!TimeSetup/!RunImage,e1f $(OUT)/!KbdSetup/!RunImage,e1f $(OUT)/!SysMerge/!RunImage,e1f
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!KbdSetup/$$s,ff9" $(OUT)/!KbdSetup/ || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!SysMerge/$$s,ff9" $(OUT)/!SysMerge/ || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!ThmeSetup/$$s,ff9" $(OUT)/!ThmeSetup/ || exit 1; done
	cp $(WORK)/icons/ThemeSetup/Sprites $(OUT)/!ThmeSetup/Sprites,ff9
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/CPUSetup/$$s $(OUT)/!CPUSetup/$$s,ff9 || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/CameraSetup/$$s $(OUT)/!CamSetup/$$s,ff9 || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/MemSetup/$$s $(OUT)/!MemSetup/$$s,ff9 || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/BoardSetup/$$s $(OUT)/!BoardSetup/$$s,ff9 || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/Resources/Configure/!InetSetup/$$s,ff9" $(OUT)/!InetSetup/ || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!MousSetup/$$s,ff9" $(OUT)/!MousSetup/ || exit 1; done
	cp $(WORK)/icons/MouseSetup/Sprites $(OUT)/!MousSetup/Sprites,ff9
	cp $(WORK)/icons/NetSetup/Sprites $(OUT)/!InetSetup/Sprites,ff9
	for s in CoSprite CoSprite22 CoSprite11; do \
	  if [ -f $(WORK)/icons/WindowSetup/$$s ]; then cp $(WORK)/icons/WindowSetup/$$s $(OUT)/!WindSetup/$$s,ff9; \
	  else cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!WindSetup/$$s,ff9" $(OUT)/!WindSetup/ || exit 1; fi; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!ScrnSetup/$$s,ff9" $(OUT)/!ScrnSetup/ || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!FilrSetup/$$s,ff9" $(OUT)/!FilrSetup/ || exit 1; done
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!PinSetup/$$s,ff9" $(OUT)/!PinSetup/ || exit 1; done
	cp $(WORK)/icons/PinSetup/Sprites $(OUT)/!PinSetup/Sprites,ff9
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!SndSetup/$$s,ff9" $(OUT)/!SoundSetup/ || exit 1; done
	rm -rf $(OUT)/!ArchSetup             # the Archives page, a Filer section since 04/12/2026
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!DiscSetup/$$s,ff9" $(OUT)/!DiscSetup/ || exit 1; done
	cp $(WORK)/icons/DiscManager/Sprites $(OUT)/!DiscSetup/Sprites,ff9
	for s in CoSprite CoSprite22 CoSprite11; do \
	  cp "../HardDisc4/!Boot/RO500Hook/Res/Configure/!TimeSetup/$$s,ff9" $(OUT)/!TimeSetup/ || exit 1; done
	for p in BootLoader UnixSetup BTSetup CrashSetup TaskWinSetup SSHSetup VNCSetup RDPSetup WaylandSetup RAMSetup ShareSetup AcctSetup WineSetup FireSetup SecSetup JoySetup JobSetup RAIDSetup VMSetup PrntSetup DeskSetup BinSetup AISetup PhoneSetup CastSetup IconBarSetup; do \
	  for s in CoSprite CoSprite22 CoSprite11; do \
	    cp $(WORK)/icons/$$p/$$s $(OUT)/!$$p/$$s,ff9 || exit 1; done; done
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/UsersSetup/$$s $(OUT)/!LockSetup/$$s,ff9; done
	rm -rf $(OUT)/!UsersSetup           # where an older build put the Users page
	touch $@

# The Screen page's files, built and checked on this computer.
test:
	$(MAKE) -C test

# Spelling (c.spellsetup, Doc.Plans.SpellCheck 2.7), the SpellCheck
# module's SWIs (Desktop.SpellCheck h.spellcheck); its icon mkicons'
# co_spell.
SPELLCHECK := ../../../Desktop/SpellCheck

all: $(OUT)/!SpellSetup/!RunImage,e1f $(WORK)/spellicons

$(WORK)/inc/spellcheck.h: $(SPELLCHECK)/h/spellcheck
	@mkdir -p $(WORK)/inc
	cp $< $@

$(OBJ)/spellsetup.o: $(WORK)/inc/spellcheck.h

$(WORK)/res/SpellSetup/Templates: mkres ../../../../Tools/mk/wimpgrid.py
	@python3 -I mkres $(WORK)/res > /dev/null

$(eval $(call page,SpellSetup,spellsetup,SpellSetup))

$(WORK)/spellicons: $(WORK)/icons/BootLoader/CoSprite11 $(OUT)/!SpellSetup/!RunImage,e1f
	for s in CoSprite CoSprite22 CoSprite11; do cp $(WORK)/icons/SpellSetup/$$s $(OUT)/!SpellSetup/$$s,ff9 || exit 1; done
	touch $@

# Microphone (c.micsetup; ModernGaps A4): the sound inputs' level and a
# level meter, beside 5.30's Sound page; its own templates (MicSetup
# mkmic) and the Sound page's picture renamed co_mic.
all: $(OUT)/!MicSetup/!RunImage,e1f

$(WORK)/res/MicSetup/Templates: MicSetup/mkmic ../../../../Tools/mk/wimpgrid.py
	@mkdir -p $(WORK)/res/MicSetup
	@python3 -I MicSetup/mkmic $@

EXTRA_MicSetup := -lm
$(eval $(call page,MicSetup,micsetup,MicSetup))

# Configure lists a plug-in from its CoSprite as well as its Messages: the
# page had none, so it was not in Configure's window (Pi, 04/12/2026).
# The Sound page's picture under the page's own name, co_mic (its
# Messages, 06/12/2026, tpaudit), so the Modern theme's layer can give
# Microphone a microphone (Themes.mkpaper) while Classic keeps 5.30's.
all: $(WORK)/micicons
$(WORK)/micicons: $(OUT)/!MicSetup/!RunImage,e1f MicSetup/rename
	for s in CoSprite CoSprite22 CoSprite11; do \
	  python3 -I MicSetup/rename "../HardDisc4/!Boot/RO500Hook/Res/Configure/!SndSetup/$$s,ff9" \
	    $(OUT)/!MicSetup/$$s,ff9 co_sound co_mic || exit 1; done
	touch $@

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)

# The Properties window's plain C on the host (test.proptest): gmake proptest.
.PHONY: proptest
proptest: h/proppage h/uipage c/proplayout test/proptest.c
	@mkdir -p $(WORK)/host/inc
	@cp h/proppage $(WORK)/host/inc/proppage.h
	@cp h/uipage $(WORK)/host/inc/uipage.h
	$(or $(HOSTCC),cc) -std=gnu11 -Wall -Wextra -Werror -I$(WORK)/host/inc -o $(WORK)/host/proptest -x c test/proptest.c -x c c/proplayout
	$(WORK)/host/proptest
