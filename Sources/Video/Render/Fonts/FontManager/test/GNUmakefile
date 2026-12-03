# The Font Manager's host test: c.raster, the outline filled into pixels,
# built for this computer with c.outlines and c.encoding on mksplash's
# stand-in for RISC OS (Video.Render.VDU mksplash/c/riscos), and run on
# the tree's Trinity fonts.
#
#   gmake          build and run
CC       := cc
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-format-truncation -Iwork/inc
MKSPLASH := ../../../VDU/mksplash
KERNEL_H := ../../../../../Kernel/h
SOURCES  := rastertest.c $(MKSPLASH)/c/riscos ../c/outlines ../c/raster ../c/encoding
HEADERS  := $(wildcard $(MKSPLASH)/h/*) ../h/font $(KERNEL_H)/version
all: work/rastertest
	./work/rastertest ../Resources/UK/Fonts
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
