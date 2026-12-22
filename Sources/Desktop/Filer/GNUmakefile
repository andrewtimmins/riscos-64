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
# The Filer: a program built on CLib (Tools.mk.sdk/mk; Doc.Plans.SDK, 6),
# carried as a file by a module of its own, on KernelLib
# (Tools.mk.resources/mk), which is how a program
# reaches a machine with no disc.
#
#   gmake          build work/Filer (the module) and work/FilerTask
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Filer

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FilerHdr.s $(OBJ)/FilerHdr.h &: cmhg/FilerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FilerHdr.s -d $(OBJ)/FilerHdr.h cmhg/FilerHdr

$(OBJ)/FilerHdr.o: $(OBJ)/FilerHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/FilerHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
# KernelLib's h.drives (plain C: the network filing systems, which
# !Network gives their icons) and h.fsbadge (the discs' badges' colours,
# Doc.Plans.FSBadge) alone, not its other headers, which are the kernel
# side's and would shadow CLib's.
$(OBJ)/sdkinc/drives.h: $(KERNELLIB)/h/drives
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@

# And its property lists and FSExtend's numbers (h.fsx, h.fsextend,
# Doc.Interface.FSExtensions), plain C too, with c.fsx built in; and the
# disc badges' colours (h.fsbadge, Doc.Plans.FSBadge).
$(OBJ)/sdkinc/fsx.h: $(KERNELLIB)/h/fsx
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@
$(OBJ)/sdkinc/fsextend.h: $(KERNELLIB)/h/fsextend
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@
$(OBJ)/sdkinc/fsbadge.h: $(KERNELLIB)/h/fsbadge
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@
# And the toolbar's look (h.filerbar), which !Network's window shares.
$(OBJ)/sdkinc/filerbar.h: $(KERNELLIB)/h/filerbar
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@
# The Bin's window's list (c.binwin) is the Configure Printers page's:
# Configure's c.uikit (uk_list) made Wimp icons by its c.uipage
# (up_update) on its c.plugin, compiled from Configure's own sources as
# !CrashRep, !Printers and !PhoneLink do, so there is one list and no
# copy of it.
CFG         := ../../SystemRes/DesktopBoot/Configure
CFG_SOURCES := plugin uikit uipage
$(OBJ)/sdkinc/plugin.h: $(CFG)/h/plugin
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@
$(OBJ)/sdkinc/uipage.h: $(CFG)/h/uipage
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@
SDKINC := $(OBJ)/sdkinc/drives.h $(OBJ)/sdkinc/fsx.h $(OBJ)/sdkinc/fsextend.h $(OBJ)/sdkinc/fsbadge.h \
          $(OBJ)/sdkinc/filerbar.h $(OBJ)/sdkinc/plugin.h $(OBJ)/sdkinc/uipage.h

$(addprefix $(OBJ)/sdk/cfg_,$(addsuffix .o,$(CFG_SOURCES))): $(OBJ)/sdk/cfg_%.o: $(CFG)/c/% $(SDKINC) $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/sdkinc -x c -c -o $@ $<

$(OBJ)/sdk/fsx.o: $(KERNELLIB)/c/fsx $(SDKINC) $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/sdkinc -x c -c -o $@ $<

$(OBJ)/sdk/%.o: c/% $(OBJ)/FilerHdr.h $(SDKINC) $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(OBJ)/sdkinc -x c -c -o $@ $<

# The image libraries the thumbnails are read and made with (Doc.Plans.
# Thumbnails): CLib's ports, static, installed in the SDK if they are not
# there yet.
PORT_LIBS := $(SDK_DIR)/riscos64/lib/libz.a $(SDK_DIR)/riscos64/lib/libpng.a \
             $(SDK_DIR)/riscos64/lib/libjpeg.a

# The thumbnailer includes their headers, which their installs put in the
# SDK: built after them (a clean gmake -j8 compiled it first, 04/12/2026).
$(OBJ)/sdk/thumbnailer.o: | $(PORT_LIBS)

$(SDK_DIR)/riscos64/lib/libz.a: | $(SDK_LIBS)
	$(MAKE) -s -C ../../Lib/zlib install
$(SDK_DIR)/riscos64/lib/libpng.a: $(SDK_DIR)/riscos64/lib/libz.a
	$(MAKE) -s -C ../../Lib/libpng install
$(SDK_DIR)/riscos64/lib/libjpeg.a: | $(SDK_LIBS)
	$(MAKE) -s -C ../../Lib/libjpeg install

# The Filer itself: an ELF program at &8000, entered at the C library's
# _start.
TASK_OBJS := $(OBJ)/sdk/filer.o $(OBJ)/sdk/dir.o $(OBJ)/sdk/clicks.o $(OBJ)/sdk/menu.o $(OBJ)/sdk/action.o \
             $(OBJ)/sdk/recache.o \
             $(OBJ)/sdk/keys.o $(OBJ)/sdk/rename.o $(OBJ)/sdk/close.o $(OBJ)/sdk/cpm.o $(OBJ)/sdk/discmenu.o \
             $(OBJ)/sdk/thumbs.o $(OBJ)/sdk/thumbname.o \
             $(OBJ)/sdk/bin.o $(OBJ)/sdk/undo.o $(OBJ)/sdk/binwin.o $(OBJ)/sdk/binicon.o \
             $(OBJ)/sdk/toolbar.o $(OBJ)/sdk/fsx.o $(OBJ)/sdk/safeboot.o \
             $(addprefix $(OBJ)/sdk/cfg_,$(addsuffix .o,$(CFG_SOURCES)))

$(TASK_OBJS) $(THUMB_OBJS): $(PORT_LIBS)

$(WORK)/FilerTask: $(TASK_OBJS) $(SDK_LIBS) $(PORT_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(TASK_OBJS) -lpng -lz -lm

# The Thumbnailer: the pictures made, in the background (c.thumbnailer).
THUMB_OBJS := $(OBJ)/sdk/thumbnailer.o $(OBJ)/sdk/gif.o $(OBJ)/sdk/thumbname.o

$(WORK)/ThumbnailerTask: $(THUMB_OBJS) $(SDK_LIBS) $(PORT_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(THUMB_OBJS) -ljpeg -lpng -lz -lm

$(WORK)/Thumbnailer,e1f: $(WORK)/ThumbnailerTask
	$(CROSS)strip -o $@ $<

# Host tests: MD5 against RFC 1321, the URI, the GIF decoder against
# files made with PIL (test/).
.PHONY: test
test:
	$(MAKE) -C test

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/Filer,e1f: $(WORK)/FilerTask
	$(CROSS)strip -o $@ $<

RES_NAME  := Filer
RES_FILES :=
RES_EXTRA := $(WORK)/Filer,e1f Resources.Filer.Filer \
             $(WORK)/Thumbnailer,e1f Resources.Filer.Thumbnailer \
             Resources/UK/Templates,fec Resources.Filer.Templates \
             Resources/UK/Messages Resources.Filer.Messages \
             Resources/FSColours Resources.Filer.FSColours \
             $(WORK)/BinSprites,ff9 Resources.Filer.BinSprites \
             $(WORK)/ToolSprites,ff9 Resources.Filer.ToolSprites
include $(TOOLS)/mk/resources.mk

# The Bin's icon on the icon bar in Classic (c.binicon): "bin" and
# "binfull", 34 by 34 at 4 bits a pixel with a palette, as 5.30's icons
# are; drawn by Bin/mkbinsprites.  Modern's are Themes.mkpaper's.
$(WORK)/BinSprites,ff9: Bin/mkbinsprites
	@mkdir -p $(WORK)
	python3 Bin/mkbinsprites $(WORK)/BinSprites,ff9

# The toolbar's pictures (c.toolbar), drawn by Bin/mktoolbar.
$(WORK)/ToolSprites,ff9: Bin/mktoolbar
	@mkdir -p $(WORK)
	python3 Bin/mktoolbar $(WORK)/ToolSprites,ff9

all: $(RES_SOURCES)

$(WORK)/Filer.elf: $(OBJ)/FilerHdr.o $(OBJ)/module.o $(OBJ)/command.o $(OBJ)/upcall.o \
                   $(OBJ)/resources.s.o \
                   $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/FilerHdr.o $(OBJ)/module.o $(OBJ)/command.o $(OBJ)/upcall.o \
	      $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/Filer: $(WORK)/Filer.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
