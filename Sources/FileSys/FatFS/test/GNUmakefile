# FatFS host test: directory scaling (dirscale.c).  "gmake check" builds
# it from ../c, fills a FAT32 image with N long-named files, then checks
# the image with fsck.fat and the listing with mtools (all N, all unique).
N      ?= 10000
IMG    ?= /dev/shm/fatfs-dirscale.img
SRC    := ../c/dir ../c/fat ../c/name ../c/time
CFLAGS := -O2 -std=gnu11 -Istub -Iinc -include stdint.h

dirscale: dirscale.c $(SRC) stub/swis.h
	mkdir -p inc
	for f in ../h/*; do ln -sf ../$$f inc/$$(basename $$f).h; done
	cc $(CFLAGS) -o $@ dirscale.c $(foreach f,$(SRC),-x c $(f)) -x none

check: dirscale
	truncate -s 0 $(IMG)
	truncate -s 64M $(IMG)
	mkfs.vfat -F 32 -n SCALE $(IMG) >/dev/null
	./dirscale $(IMG) $(N)
	fsck.fat -n $(IMG)
	test "$$(mdir -b -i $(IMG) ::/ | wc -l)" = $(N)
	test "$$(mdir -b -i $(IMG) ::/ | sort -u | wc -l)" = $(N)
	truncate -s 0 $(IMG)
	@echo "dirscale: $(N) files, image clean"

.PHONY: check
