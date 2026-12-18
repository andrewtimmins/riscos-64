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
all: work/rastertest work/notosanstest work/contexttest work/utf8test work/fonts/.made facetest
	./work/rastertest $(FONTS)
	./work/utf8test
	./work/contexttest
	./work/notosanstest work/fonts

# The readers of modern fonts (h.face, facetest.c), with AddressSanitizer
# and UndefinedBehaviorSanitizer: each real font the build machine has of
# each kind opened and every glyph drawn (facetest info), then damaged
# copies of each read (facetest fuzz; FUZZ=n for a longer run).  Fonts not
# on the machine are left out.  The WOFF is made here from DejaVu Serif.
FACE_SRC   := facetest.c ../c/sfnt ../c/cff ../c/type1 ../c/woff ../c/inflate ../c/png
BROTLI_SRC := $(wildcard ../upstream/brotli/c/common/*.c ../upstream/brotli/c/dec/*.c)
HB         := ../../../../../Lib/harfbuzz/upstream/test
FACE_FONTS := $(wildcard /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
                /usr/share/fonts/truetype/liberation/LiberationSerif-Italic.ttf \
                /usr/share/fonts/truetype/noto/NotoSans-Regular.ttf \
                ../../../../../../Ports/recipes/font-inter/Inter-Regular.ttf \
                /usr/share/fonts/opentype/urw-base35/NimbusRoman-Regular.otf \
                /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc \
                $(HB)/subset/data/fonts/AdobeVFPrototype.otf \
                /usr/share/fonts/X11/Type1/NimbusSans-Regular.pfb \
                /usr/share/fonts/X11/Type1/c0419bt_.pfb \
                /usr/share/fonts/truetype/noto/NotoColorEmoji.ttf \
                $(HB)/api/fonts/chromacheck-sbix.ttf $(HB)/api/fonts/chromacheck-colr.ttf \
                $(HB)/api/fonts/chromacheck-cbdt.ttf \
                /projects/rpcemu-website/public/assets/fonts/archivo.woff2) work/DejaVuSerif.woff
FUZZ       ?= 150
facetest: work/facetest work/DejaVuSerif.woff
	AGL=../Resources/UK/Fonts/Encodings/UTF8Full ./work/facetest info $(FACE_FONTS)
	@for f in $(FACE_FONTS); do \
	   AGL=../Resources/UK/Fonts/Encodings/UTF8Full ./work/facetest fuzz $$f $(FUZZ) 1 || exit 1; \
	 done
work/facetest: $(FACE_SRC) ../h/face ../h/facepriv $(BROTLI_SRC)
	@mkdir -p work/finc
	@for h in face facepriv; do ln -sf "$$(cd ../h && pwd)/$$h" work/finc/$$h.h; done
	$(CC) -std=gnu11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined \
	      -Wall -Wextra -Wshadow -Iwork/finc -I../upstream/brotli/include -o $@ \
	      $(foreach f,$(FACE_SRC),-x c $(f)) -x none $(BROTLI_SRC)
work/DejaVuSerif.woff: mkwoff
	@mkdir -p work
	python3 mkwoff /usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf $@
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
# The current font and colours, one set for each thread (c.context).
CTX_SRC  := contexttest.c ../c/context
work/contexttest: $(CTX_SRC) work/inc/.made
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ $(foreach f,$(CTX_SRC),-x c $(f))

# A UTF8 font's reading of a string (c.encoding, font_next_char): bytes
# that are not UTF-8 read as their Latin-1 characters, never dropped.
UTF8_SRC := utf8test.c $(MKSPLASH)/c/riscos ../c/outlines ../c/raster ../c/encoding
work/utf8test: $(UTF8_SRC) work/inc/.made
	$(CC) $(CFLAGS) -fsanitize=address,undefined -o $@ $(foreach f,$(UTF8_SRC),-x c $(f))

work/rastertest: $(SOURCES) work/inc/.made
	$(CC) $(CFLAGS) -o $@ $(foreach f,$(SOURCES),-x c $(f))
clean:
	rm -rf work
