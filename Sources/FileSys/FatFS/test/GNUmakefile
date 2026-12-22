# FatFS host test: directory scaling (dirscale.c).  "gmake check" builds
# it from ../c, fills a FAT32 image with N long-named files and two of
# 255 characters, then checks the image with fsck.fat and the listing with
# mtools (all N + 2, all unique).
N      ?= 10000
IMG    ?= /dev/shm/fatfs-dirscale.img
SRC    := ../c/dir ../c/dindex ../c/fat ../c/name ../c/time
CFLAGS := -O2 -std=gnu11 -Istub -Iinc -include stdint.h
KLIB   := ../../../Lib/KernelLib
NSRC   := ../c/dir ../c/dindex ../c/fat ../c/name ../c/time ../c/exdir ../c/exfat ../c/exname $(KLIB)/c/fsnames

inc/.made: ../h/fat ../h/exfat ../h/dindex $(KLIB)/h/fsnames
	mkdir -p inc
	for f in ../h/*; do ln -sf ../$$f inc/$$(basename $$f).h; done
	ln -sf ../$(KLIB)/h/fsnames inc/fsnames.h
	touch $@

dirscale: dirscale.c $(SRC) $(KLIB)/c/fsnames stub/swis.h inc/.made
	cc $(CFLAGS) -DFSNAMES_HOST -o $@ dirscale.c $(foreach f,$(SRC) $(KLIB)/c/fsnames,-x c $(f)) -x none

# Names in UTF-8 (names.c, namescheck): FAT32 and exFAT images.
names: names.c $(NSRC) stub/swis.h inc/.made
	cc $(CFLAGS) -Wall -fsanitize=address,undefined -DFSNAMES_HOST -o $@ names.c $(foreach f,$(NSRC),-x c $(f)) -x none

names-check: names
	./namescheck

# exFAT's directory scaling (exdirscale.c): N files on an exFAT image,
# then fsck.exfat.
exdirscale: exdirscale.c $(NSRC) stub/swis.h inc/.made
	cc $(CFLAGS) -Wall -DFSNAMES_HOST -o $@ exdirscale.c $(foreach f,$(NSRC),-x c $(f)) -x none

excheck: exdirscale
	truncate -s 0 $(IMG)
	truncate -s 64M $(IMG)
	mkfs.exfat -L SCALE $(IMG) >/dev/null
	./exdirscale $(IMG) $(N)
	fsck.exfat -n $(IMG)
	truncate -s 0 $(IMG)
	truncate -s 64M $(IMG)
	mkfs.exfat -L FLAT $(IMG) >/dev/null
	./exdirscale $(IMG) 150 straight
	fsck.exfat -n $(IMG)
	./exdirscale $(IMG) 150 flat
	fsck.exfat -n $(IMG)
	truncate -s 0 $(IMG)
	@echo "exdirscale: $(N) files, and a NoFatChain directory grown; images clean"

check: dirscale
	truncate -s 0 $(IMG)
	truncate -s 64M $(IMG)
	mkfs.vfat -F 32 -n SCALE $(IMG) >/dev/null
	./dirscale $(IMG) $(N)
	fsck.fat -n $(IMG)
	test "$$(mdir -b -i $(IMG) ::/ | wc -l)" = $$(($(N) + 2))
	test "$$(mdir -b -i $(IMG) ::/ | sort -u | wc -l)" = $$(($(N) + 2))
	truncate -s 0 $(IMG)
	@echo "dirscale: $(N) files, image clean"

.PHONY: check names-check excheck
