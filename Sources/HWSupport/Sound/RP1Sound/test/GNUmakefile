# RP1Sound's host test: c.axidma's descriptors and channel set-up, and
# c.dwi2s's register writes, against register files in memory.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -DRP1SOUND_HOST -Iwork/inc
all: work/rp1soundtest
	./work/rp1soundtest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/rp1sound" work/inc/rp1sound.h
work/rp1soundtest: rp1soundtest.c ../c/axidma ../c/dwi2s ../h/rp1sound | work/inc
	$(CC) $(CFLAGS) -o $@ rp1soundtest.c -x c ../c/axidma ../c/dwi2s -x none
clean:
	rm -rf work
