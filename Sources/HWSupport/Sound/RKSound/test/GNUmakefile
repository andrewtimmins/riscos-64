# RKSound's host test: c.pl330's cyclic program run by an interpreter of
# the DMA-330's instructions, and c.es8316's codec set-up.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/rksoundtest
	./work/rksoundtest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/rksound" work/inc/rksound.h
work/rksoundtest: rksoundtest.c ../c/pl330 ../c/es8316 ../h/rksound | work/inc
	$(CC) $(CFLAGS) -o $@ rksoundtest.c -x c ../c/pl330 ../c/es8316 -x none
clean:
	rm -rf work
