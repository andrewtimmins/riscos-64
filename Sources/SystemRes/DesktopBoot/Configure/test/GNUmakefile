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
# The Screen page's host test: c.screenfiles, the text of the PreDesk
# configure file (Choices:Boot.PreDesk.Configure.Monitor) and of
# Choices:Boot.Tasks.ScrnSetup, built for this computer; themetest, the
# Theme page's ThemeSetup files (its window is pageshots'); and nettest, the
# Network page's Startup, Routes and Hosts files (c.netfiles).  It holds the
# 21/11/2026 fault: Set with the monitor type Auto wrote an empty Monitor
# file (the next boot came up in mode 28) and dropped the screen saver.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc -D_DEFAULT_SOURCE

all: work/screentest work/nettest work/netshots work/pageshots work/mousetest work/boardtest work/kbtest work/archtest work/themetest work/clicktest work/oldertest work/systest work/updtest work/committest
	./work/clicktest
	./work/oldertest '$(PRINTDEFS)'
	./work/archtest
	./work/themetest
	./work/kbtest $(KB_FIRMWARE)
	./work/screentest
	./work/mousetest
	./work/boardtest
	python3 -I gcopy ./work/boardtest work
	./work/nettest
	@mkdir -p work/shots
	./work/netshots
	./work/systest
	./work/updtest
	./work/committest
	./work/pageshots
	@mkdir -p work/plsprites
	python3 ../../../../Networking/PhoneLink/App/mkapp work/plsprites/Templates work/plsprites/Sprites \
	        work/plsprites/preview.png work/plsprites > /dev/null
	python3 -I ../mkicons --pin-png work/plsprites
	SPRITES=work/plsprites python3 -I netrender work/shots
	python3 -I ../mkres work/res > /dev/null
	python3 -I tplrender work/res/BoardSetup/Templates work/shots boardtexts

# The System page's merge (c.sysmerge) and update package (c.sysupdate).
work/inc/sysmerge.h: ../h/sysmerge
	@mkdir -p work/inc
	cp $< $@

work/inc/sysupdate.h: ../h/sysupdate
	@mkdir -p work/inc
	cp $< $@

work/inc/kbhttp.h: ../h/kbhttp
	@mkdir -p work/inc
	cp $< $@

work/inc/aijson.h: ../../../../Desktop/AI/h/aijson
	@mkdir -p work/inc
	cp $< $@

# SHA-256 and SHA-512 are mbedTLS's, Ed25519 dropbear's through the SFTPFS
# module's c.curve25519, as the page has them.
MBEDTLS  := ../../../../Lib/mbedTLS/upstream
DROPBEAR := $(abspath ../../../../Networking/SSHServer/upstream/dropbear/src/curve25519.c)
UP_FLAGS := -std=c11 -O1 -g -I$(MBEDTLS)/include -D_DEFAULT_SOURCE -w

work/o/%.o: $(MBEDTLS)/library/%.c
	@mkdir -p work/o
	$(CC) $(UP_FLAGS) -c -o $@ $<

work/o/curve25519.o: ../../../../Networking/SFTPFS/c/curve25519 $(DROPBEAR)
	@mkdir -p work/o
	$(CC) $(UP_FLAGS) -DDROPBEAR_CURVE25519_C='"$(DROPBEAR)"' -x c -c -o $@ $<

UPD_OBJS := work/o/sha256.o work/o/sha512.o work/o/platform_util.o work/o/curve25519.o

# The System updater's commit (c.sysinstall commit_set, its routines taken
# from the source by mkcommitpart) over a host directory: renames, the
# person's additions kept, and the undo when any rename fails.
work/commitpart.c: mkcommitpart ../c/sysinstall
	@mkdir -p work
	python3 -I mkcommitpart ../c/sysinstall $@

work/commitinc/swis.h work/commitinc/kernel.h: committest.c
	@mkdir -p work/commitinc
	@printf '#ifndef swis_h\n#define swis_h\n#include "kernel.h"\nextern _kernel_oserror *_swix(int swi_no, unsigned int, ...);\n#define _IN(i) (1U << (i))\n#define _INR(i,j) (~0U << (i) ^ ~0U << ((j) + 1))\n#define _OUT(i) (1U << (31 - (i)))\n#define _OUTR(i,j) (~0U >> (i) ^ ~0U >> ((j) + 1))\n#endif\n' > work/commitinc/swis.h
	@printf '#ifndef kernel_h\n#define kernel_h\ntypedef struct { int errnum; char errmess[252]; } _kernel_oserror;\n#endif\n' > work/commitinc/kernel.h

work/committest: committest.c work/commitpart.c work/commitinc/swis.h work/commitinc/kernel.h work/inc/sysupdate.h
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Wno-unused-function -Wno-format-truncation -D_DEFAULT_SOURCE -Iwork/commitinc -Iwork/inc -o $@ committest.c

work/systest: systest.c ../c/sysmerge ../c/sysupdate ../../../../Desktop/AI/c/aijson work/inc/sysmerge.h \
              work/inc/sysupdate.h work/inc/aijson.h $(UPD_OBJS)
	$(CC) $(CFLAGS) -I$(MBEDTLS)/include -o $@ systest.c -x c ../c/sysmerge -x c ../c/sysupdate \
	      -x c ../../../../Desktop/AI/c/aijson -x none $(UPD_OBJS)

# The System page's online check (c.kbhttp, c.sysupdate) against
# updserver as a private repository, on systest's work/upd/rel.
work/updtest: updtest.c ../c/kbhttp ../c/sysupdate ../../../../Desktop/AI/c/aijson work/inc/kbhttp.h \
              work/inc/sysupdate.h work/inc/aijson.h $(UPD_OBJS)
	$(CC) $(CFLAGS) -I$(MBEDTLS)/include -o $@ updtest.c -x c ../c/kbhttp -x c ../c/sysupdate \
	      -x c ../../../../Desktop/AI/c/aijson -x none $(UPD_OBJS)

work/inc/screenfiles.h: ../h/screenfiles
	@mkdir -p work/inc
	cp $< $@

work/screentest: screentest.c ../c/screenfiles work/inc/screenfiles.h
	$(CC) $(CFLAGS) -o $@ screentest.c -x c ../c/screenfiles

# The Mouse page's boot file and the reports it reads (c.mousefiles).
work/inc/mousefiles.h: ../h/mousefiles
	@mkdir -p work/inc
	cp $< $@

work/inc/usbpointer.h: ../../../../HWSupport/USB/h/usbpointer
	@mkdir -p work/inc
	cp $< $@

work/mousetest: mousetest.c ../c/mousefiles work/inc/mousefiles.h work/inc/usbpointer.h
	$(CC) $(CFLAGS) -o $@ mousetest.c -x c ../c/mousefiles

# The Archives page's text (c.archfiles): *ArchiveFormats read, the
# command and the boot file.
work/inc/archfiles.h: ../h/archfiles
	@mkdir -p work/inc
	cp $< $@

work/archtest: archtest.c ../c/archfiles work/inc/archfiles.h
	$(CC) $(CFLAGS) -o $@ archtest.c -x c ../c/archfiles

# The Board page's Install to another disc (c.bootcopy, c.bootargs): two
# image files in work/, a card laid out as Tools.rk3399.mkcard lays it out
# and a target disc.
work/inc/bootargs.h: ../h/bootargs
	@mkdir -p work/inc
	cp $< $@

work/inc/bootcopy.h: ../h/bootcopy
	@mkdir -p work/inc
	cp $< $@

work/inc/adfsmap.h: ../h/adfsmap
	@mkdir -p work/inc
	cp $< $@

work/boardtest: boardtest.c ../c/bootcopy ../c/adfsmap ../c/bootargs work/inc/bootcopy.h \
                work/inc/adfsmap.h work/inc/bootargs.h
	$(CC) $(CFLAGS) -o $@ boardtest.c -x c ../c/bootcopy -x c ../c/adfsmap -x c ../c/bootargs

# The Network page's files (c.netfiles): nettest, against 5.30's Startup,
# Routes and Hosts files in the tree.
work/inc/netfiles.h: ../h/netfiles
	@mkdir -p work/inc
	cp $< $@

work/nettest: nettest.c ../c/netfiles work/inc/netfiles.h work/inc/machname.h
	$(CC) $(CFLAGS) -o $@ nettest.c -x c ../c/netfiles

# The page's sections (c.netlayout) laid out here and drawn to
# work/shots/*.png by netrender, to be looked at.
work/inc/netpage.h: ../h/netpage
	@mkdir -p work/inc
	cp $< $@

work/inc/inetstat.h: ../../../../Lib/KernelLib/h/inetstat
	@mkdir -p work/inc
	cp $< $@

work/inc/uipage.h: ../h/uipage
	@mkdir -p work/inc
	cp $< $@

# The pages made in the Network page's manner (h.uipage, c.uikit), laid
# out here by pageshots and drawn with netrender: Scheduled jobs (c.
# joblayout, with the Scheduler's rules, c.when).
SCHEDULER := ../../../../Programmer/Scheduler
PAGE_HEADERS := work/inc/secpage.h work/inc/weather.h work/inc/uipage.h work/inc/qpage.h work/inc/prntpage.h work/inc/printspool.h work/inc/jobpage.h work/inc/raidpage.h work/inc/raid.h work/inc/when.h work/inc/firepage.h work/inc/inetstat.h work/inc/deskpage.h work/inc/filerpage.h work/inc/archfiles.h work/inc/pinpage.h work/inc/themepage.h work/inc/themefiles.h work/inc/sndpage.h work/inc/binpage.h work/inc/phonepage.h work/inc/devpage.h work/inc/castpage.h work/inc/barpage.h work/inc/pinpanels.h work/inc/panelfile.h work/inc/timepage.h work/inc/syspage.h work/inc/sysmerge.h
PAGE_SOURCES := ../c/uikit ../c/seclayout ../c/prntlayout ../../../../Desktop/Printers/c/qlayout ../c/joblayout ../c/raidlayout $(SCHEDULER)/c/when ../c/firelayout ../c/desklayout ../c/filerlayout ../c/archfiles ../c/pinlayout ../../../../Desktop/Pinboard/c/weather ../../../../Desktop/Pinboard/c/panelfile ../c/themelayout ../c/themefiles ../c/sndlayout ../c/binlayout ../c/phonelayout ../../../../Networking/PhoneLink/App/c/devlayout ../c/castlayout ../c/barlayout ../c/timelayout ../c/syslayout ../c/sysmerge

work/inc/pinpage.h: ../h/pinpage
	@mkdir -p work/inc
	cp $< $@

# The Pinboard page's place found (Desktop.Pinboard c.weather).
work/inc/pinpanels.h: ../../../../Lib/KernelLib/h/pinpanels
	@mkdir -p work/inc
	cp $< $@

work/inc/panelfile.h: ../../../../Desktop/Pinboard/h/panelfile
	@mkdir -p work/inc
	cp $< $@

work/inc/weather.h: ../../../../Desktop/Pinboard/h/weather
	@mkdir -p work/inc
	cp $< $@

work/inc/binpage.h: ../h/binpage
	@mkdir -p work/inc
	cp $< $@

work/inc/phonepage.h: ../h/phonepage
	@mkdir -p work/inc
	cp $< $@

work/inc/castpage.h: ../h/castpage
	@mkdir -p work/inc
	cp $< $@

work/inc/barpage.h: ../h/barpage
	@mkdir -p work/inc
	cp $< $@
work/inc/syspage.h: ../h/syspage
	@mkdir -p work/inc
	cp $< $@
work/inc/timepage.h: ../h/timepage
	@mkdir -p work/inc
	cp $< $@

# !PhoneLink's windows (Networking.PhoneLink App c.devlayout), and its
# sprites as PNGs for netrender (App mkapp).
work/inc/devpage.h: ../../../../Networking/PhoneLink/App/h/devpage
	@mkdir -p work/inc
	cp $< $@

work/inc/themepage.h: ../h/themepage
	@mkdir -p work/inc
	cp $< $@

work/inc/sndpage.h: ../h/sndpage
	@mkdir -p work/inc
	cp $< $@

work/inc/filerpage.h: ../h/filerpage
	@mkdir -p work/inc
	cp $< $@

work/inc/deskpage.h: ../h/deskpage
	@mkdir -p work/inc
	cp $< $@

work/inc/secpage.h: ../h/secpage
	@mkdir -p work/inc
	cp $< $@

work/inc/firepage.h: ../h/firepage
	@mkdir -p work/inc
	cp $< $@

work/inc/qpage.h: ../../../../Desktop/Printers/h/qpage
	@mkdir -p work/inc
	cp $< $@

work/inc/prntpage.h: ../h/prntpage
	@mkdir -p work/inc
	cp $< $@

work/inc/printspool.h: ../../../../Lib/KernelLib/h/printspool
	@mkdir -p work/inc
	cp $< $@

work/inc/jobpage.h: ../h/jobpage
	@mkdir -p work/inc
	cp $< $@

work/inc/raidpage.h: ../h/raidpage
	@mkdir -p work/inc
	cp $< $@

work/inc/raid.h: ../../../../HWSupport/RAID/h/raid
	@mkdir -p work/inc
	cp $< $@

work/inc/when.h: $(SCHEDULER)/h/when
	@mkdir -p work/inc
	cp $< $@

work/pageshots: pageshots.c $(PAGE_SOURCES) $(PAGE_HEADERS)
	$(CC) $(CFLAGS) -o $@ pageshots.c $(addprefix -x c ,$(PAGE_SOURCES))

work/netshots: netshots.c ../c/netlayout ../c/netmodel ../c/netfiles work/inc/netpage.h work/inc/netfiles.h work/inc/uipage.h \
               work/inc/inetstat.h
	$(CC) $(CFLAGS) -o $@ netshots.c -x c ../c/netlayout -x c ../c/netmodel -x c ../c/netfiles

# Configure's own window (c.configure) through c.uipage and c.uikit into a
# small Wimp, every page icon clicked in Classic and Modern (clicktest.c);
# the SWI names from KernelLib's headers (built by the image's build).
KLIB := ../../../../Lib/KernelLib

work/clickinc:
	@mkdir -p work/clickinc
	@ln -sf "$(abspath $(KLIB))/h/kernel" work/clickinc/kernel.h
	@ln -sf "$(abspath $(KLIB))/h/swis" work/clickinc/swis.h
	@ln -sf "$(abspath $(KLIB))/work/inc/swinums.h" work/clickinc/swinums.h
	@ln -sf "$(abspath $(KLIB))/work/inc/swinums_os.h" work/clickinc/swinums_os.h
	@ln -sf "$(abspath ..)/h/plugin" work/clickinc/plugin.h
	@ln -sf "$(abspath ..)/h/uipage" work/clickinc/uipage.h
	@ln -sf "$(abspath ..)/h/pagewords" work/clickinc/pagewords.h

work/clicktest: clicktest.c ../c/configure ../c/uipage ../c/uikit ../h/plugin ../h/uipage ../h/pagewords | work/clickinc
	$(CC) $(CFLAGS) -Iwork/clickinc -Wno-format-truncation -Wno-restrict -fsanitize=address,undefined -o $@ clicktest.c -x c ../c/uipage -x c ../c/uikit

# The Printers page's "Add an older printer" lists (c.prntsetup) against
# every definition in !Boot's !PrintDefs: each model offered and read, with
# all its modes, for all seven of 5.30's PDumpers (oldertest.c).
NETPRINTERS := ../../../../Networking/NetPrinters
PRINTDEFS   := ../../HardDisc4/!Boot/Resources/!PrintDefs

work/olderinc:
	@mkdir -p work/olderinc
	@ln -sf "$(abspath $(NETPRINTERS))/h/netprint" work/olderinc/netprint.h

work/oldertest: oldertest.c ../c/prntsetup ../c/prntlayout ../c/uikit $(NETPRINTERS)/c/prdefs $(NETPRINTERS)/h/netprint \
                work/inc/prntpage.h work/inc/printspool.h | work/clickinc work/olderinc
	$(CC) $(CFLAGS) -Iwork/clickinc -Iwork/olderinc -Wno-format-truncation -fsanitize=address,undefined -o $@ oldertest.c \
	  -x c ../c/prntlayout -x c ../c/uikit -x c $(NETPRINTERS)/c/prdefs

clean:
	rm -rf work

# The keyboard firmware's plain C (c.kbfiles): SHA-256, the next step from
# each state, and with KB_FIRMWARE=<a clone's firmware directory> the
# pinned files' sizes and SHA-256.
work/inc/kbfiles.h: ../h/kbfiles
	@mkdir -p work/inc
	cp $< $@

work/inc/kbflash.h: ../../../../Programmer/KBFlash/h/kbflash
	@mkdir -p work/inc
	cp $< $@

work/kbtest: kbtest.c ../c/kbfiles work/inc/kbfiles.h work/inc/kbflash.h
	$(CC) $(CFLAGS) -o $@ kbtest.c -x c ../c/kbfiles

# The Theme page's files (c.themefiles): ThemeSetup for each choice, read
# back; the saved Classic file put back; the wallpaper and Linux files.
work/inc/themefiles.h: ../h/themefiles
	@mkdir -p work/inc
	cp $< $@

work/themetest: themetest.c ../c/themefiles work/inc/themefiles.h
	$(CC) $(CFLAGS) -o $@ themetest.c -x c ../c/themefiles

# KernelLib h.machname: what counts as no name (inline, no SWIs).
work/inc/machname.h: ../../../../Lib/KernelLib/h/machname
	@mkdir -p work/inc
	cp $< $@
