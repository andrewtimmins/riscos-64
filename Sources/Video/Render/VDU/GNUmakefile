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
# VDU, text on the screen: a module, built as any module is (cmhg,
# the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/VDU
#   gmake clean

include ../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := vdu vdu5 font vars palette plot ecf hline blockcopy tile pointer sprite ttr putscaled putscalev rowsv modes legacymodes shown present swis driver engines banks output splash splashlook seat
OBJECTS  := $(OBJ)/VDUHdr.o $(OBJ)/vector.s.o $(OBJ)/splashart.o $(OBJ)/splashlogo.o $(OBJ)/splashback.o \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean preview backdrop FORCE
.SECONDARY:

all: $(WORK)/VDU

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VDUHdr.s $(OBJ)/VDUHdr.h &: cmhg/VDUHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VDUHdr.s -d $(OBJ)/VDUHdr.h cmhg/VDUHdr

$(OBJ)/VDUHdr.o: $(OBJ)/VDUHdr.s
	$(AS) -o $@ $<

$(OBJ)/vector.s.o: s/vector
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/VDUHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The scaled sprite rows by NEON (c.putscalev), only inside an FP/SIMD
# claim: the one file built to use the unit (Tools.mk aarch64.mk).
$(OBJ)/putscalev.o: c/putscalev h/putscalev | libraries headers
	$(CC) $(SIMD_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $@ $<

# The drawing calls' rows by NEON (c.rowsv), the same: only inside a claim.
$(OBJ)/rowsv.o: c/rowsv h/rowsv | libraries headers
	$(CC) $(SIMD_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc -x c -c -o $@ $<

# --- the boot splash's art (c.splashlook, mksplash) ----------------------
#
# Made on the build machine, the text by the Font Manager's own outline
# code from RISC OS's Trinity fonts, because the splash is up long before
# the Font Manager can be called (mksplash/c/mksplash), and the RISC OS
# cogwheel scaled down from mksplash/Resources/RISCOSCog.png with a box
# filter (mksplash/mklogo; Doc.Interface.Boot, section 6).  Both at
# SPLASH_ART_SCALE, art pixels to one of RISC OS 3's 640 by 480 screen
# in 1/256: the board's, 1.5 at 1920 by 1080 (c.splashlook), so that on
# the board the art is copied pixel for pixel; the logo
# SPLASH_LOGO_HEIGHT of those pixels tall.  The host
# tool compiles the Font Manager's c.outlines, c.raster and c.encoding
# against mksplash's own kernel.h and swis.h (mksplash/c/riscos); its
# headers are kept apart from the module's, whose h.font is the system
# font's.
HOSTCC     ?= cc
HOSTCFLAGS := -std=gnu11 -O2 -Wall -Wextra -Wno-format-truncation
FONTMGR    := ../Fonts/FontManager
KERNEL_H   := ../../../Kernel/h
HOST       := $(WORK)/host
SPLASH_FONTS   := $(FONTMGR)/Resources/UK/Fonts
SPLASH_ART_SCALE   := 384
SPLASH_INTER       := ../../../SystemRes/DesktopBoot/Fonts
SPLASH_LOGO        := mksplash/Resources/RISCOSCog.png
SPLASH_LOGO_HEIGHT := 112
MKSPLASH_SRC   := mksplash/c/mksplash mksplash/c/riscos $(FONTMGR)/c/outlines \
                  $(FONTMGR)/c/raster $(FONTMGR)/c/encoding
HOST_HEADERS   := $(wildcard mksplash/h/*) h/splashlook $(FONTMGR)/h/font $(KERNEL_H)/version

$(HOST)/inc/.made: $(HOST_HEADERS)
	@mkdir -p $(HOST)/inc
	@for h in $(HOST_HEADERS); do \
	   ln -sf "$$(cd "$$(dirname "$$h")" && pwd)/$$(basename "$$h")" \
	          "$(HOST)/inc/$$(basename "$$h").h"; \
	 done
	@touch $@

$(HOST)/mksplash: $(MKSPLASH_SRC) $(HOST)/inc/.made
	$(HOSTCC) $(HOSTCFLAGS) -I$(HOST)/inc $(foreach f,$(MKSPLASH_SRC),-x c $(f)) -o $@

$(WORK)/splashart.c: $(HOST)/mksplash $(wildcard $(SPLASH_FONTS)/Trinity/*/*) $(wildcard $(SPLASH_INTER)/Inter/*/*) GNUmakefile
	$(HOST)/mksplash $(SPLASH_FONTS) $@ $(SPLASH_ART_SCALE) $(SPLASH_INTER)

$(WORK)/splashlogo.c: mksplash/mklogo $(SPLASH_LOGO) GNUmakefile
	@mkdir -p $(WORK)
	python3 mksplash/mklogo $(SPLASH_LOGO) $@ $(SPLASH_ART_SCALE) $(SPLASH_LOGO_HEIGHT)

$(OBJ)/splashlogo.o: $(WORK)/splashlogo.c | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

# The Paper look's wallpaper is kept made, not made at build time (it
# needs Pillow to read the Themes' JPEGs): mksplash/mkbackdrop makes it
# again if the Themes' Backdrop changes.
SPLASH_BACK := mksplash/Resources/splashback.c

$(OBJ)/splashback.o: $(SPLASH_BACK) | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

backdrop:
	python3 mksplash/mkbackdrop ../../../SystemRes/DesktopBoot/Themes $(SPLASH_BACK)

$(OBJ)/splashart.o: $(WORK)/splashart.c | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -c -o $@ $<

# gmake preview: the splash drawn on the build machine by c.splashlook from
# the same art, at PREVIEW_SIZE with PREVIEW_STATUS, into work/preview.ppm.
PREVIEW_SIZE   ?= 1920 1080
PREVIEW_STATUS ?= Starting modules: 12 of 33, FileSwitch

$(HOST)/splashpreview: mksplash/c/preview c/splashlook $(WORK)/splashart.c $(WORK)/splashlogo.c $(SPLASH_BACK) \
                       $(HOST)/inc/.made
	$(HOSTCC) $(HOSTCFLAGS) -I$(HOST)/inc -x c mksplash/c/preview -x c c/splashlook \
	          -x c $(WORK)/splashart.c -x c $(WORK)/splashlogo.c -x c $(SPLASH_BACK) -o $@

preview: $(HOST)/splashpreview
	$(HOST)/splashpreview $(WORK)/preview.ppm $(PREVIEW_SIZE) 1 3 "$(PREVIEW_STATUS)"

$(WORK)/VDU.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VDU: $(WORK)/VDU.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
