# The Font Manager's host test: c.raster, the outline filled into pixels,
# built for this computer with c.outlines and c.encoding on mksplash's
# stand-in for RISC OS (Video.Render.VDU mksplash/c/riscos), and run on
# the tree's Trinity fonts; and notosanstest, the same on the Modern
# theme's NotoSans as Sources.SystemRes.DesktopBoot.Themes.mkfont makes it.
#
#   gmake               build and run both
#   gmake notosans.pgm  also a line of NotoSans text, work/notosans.pgm
CC       := cc
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-format-truncation -Iwork/inc
MKSPLASH := ../../../VDU/mksplash
KERNEL_H := ../../../../../Kernel/h
SOURCES  := rastertest.c $(MKSPLASH)/c/riscos ../c/outlines ../c/raster ../c/encoding
NOTO_SRC := notosanstest.c $(MKSPLASH)/c/riscos ../c/outlines ../c/raster ../c/encoding
HEADERS  := $(wildcard $(MKSPLASH)/h/*) ../h/font $(KERNEL_H)/version
FONTS    := ../Resources/UK/Fonts
NOTOSANS := ../../../../../SystemRes/DesktopBoot/Fonts/NotoSans
all: work/rastertest work/notosanstest work/fonts/.made
	./work/rastertest $(FONTS)
	./work/notosanstest work/fonts
notosans.pgm: work/notosanstest work/fonts/.made
	./work/notosanstest work/fonts work/notosans.pgm
# The Font Manager's own files and NotoSans in one directory, as Font$Path
# has them on the machine.
work/fonts/.made:
	@mkdir -p work/fonts
	@for f in Base0 Latin1 Encodings; do \
	   ln -sfn "$$(cd $(FONTS) && pwd)/$$f" "work/fonts/$$f"; \
	 done
	@ln -sfn "$$(cd $(NOTOSANS) && pwd)" work/fonts/NotoSans
	@touch $@
work/notosanstest: $(NOTO_SRC) work/inc/.made
	$(CC) $(CFLAGS) -o $@ $(foreach f,$(NOTO_SRC),-x c $(f))
work/inc/.made: $(HEADERS)
	@mkdir -p work/inc
	@for h in $(HEADERS); do \
	   ln -sf "$$(cd "$$(dirname "$$h")" && pwd)/$$(basename "$$h")" \
	          "work/inc/$$(basename "$$h").h"; \
	 done
	@touch $@
work/rastertest: $(SOURCES) work/inc/.made
	$(CC) $(CFLAGS) -o $@ $(foreach f,$(SOURCES),-x c $(f))
clean:
	rm -rf work
