# The Pi 5 HEVC engine's pure parts on the build machine (Doc.Plans.Pi5GPU
# 7.1): gmake (in this directory).
WORK   := ../work-host
CFLAGS := -O2 -Wall -Wextra -Werror -std=gnu11 -I$(WORK)/inc

.PHONY: all clean

all: $(WORK)/rpivid
	$(WORK)/rpivid

$(WORK)/rpivid: rpivid.c ../c/rpivid ../c/hevc ../h/rpivid ../h/hevc
	@mkdir -p $(WORK)/inc
	for h in hevc rpivid; do ln -sf ../../h/$$h $(WORK)/inc/$$h.h; done
	cc $(CFLAGS) -x c ../c/rpivid ../c/hevc -x c rpivid.c -o $@

clean:
	rm -rf $(WORK)
