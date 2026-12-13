# The Pi 5 HEVC engine's pure parts on the build machine (Doc.Plans.Pi5GPU
# 7.1), and the RK3399 rkvdec's pure parts (c.rkvpure): gmake (in this directory).
WORK   := ../work-host
CFLAGS := -O2 -Wall -Wextra -Werror -std=gnu11 -I$(WORK)/inc -I$(WORK)

.PHONY: all clean

all: $(WORK)/rpivid
	$(WORK)/rpivid

$(WORK)/scale.h $(WORK)/ten.h: mkstream.py
	@mkdir -p $(WORK)
	python3 -I mkstream.py $(WORK)/scale.h265 scale $(WORK)/scale.h >/dev/null
	python3 -I mkstream.py $(WORK)/ten.h265 ten $(WORK)/ten.h >/dev/null

$(WORK)/rpivid: rpivid.c gstlists.h $(WORK)/scale.h $(WORK)/ten.h ../../VDecRPIVID/c/rpivid ../c/hevc \
                ../../VDecRKVDEC/c/rkvpure ../../VDecRPIVID/h/rpivid ../h/hevc ../../VDecRKVDEC/h/rkvdec
	@mkdir -p $(WORK)/inc
	for h in hevc vp9; do ln -sf ../../h/$$h $(WORK)/inc/$$h.h; done; ln -sf ../../../VDecRKVDEC/h/rkvdec $(WORK)/inc/rkvdec.h
	ln -sf ../../../VDecRPIVID/h/rpivid $(WORK)/inc/rpivid.h
	cc $(CFLAGS) -x c ../../VDecRPIVID/c/rpivid ../c/hevc ../../VDecRKVDEC/c/rkvpure -x c rpivid.c -o $@

clean:
	rm -rf $(WORK)
