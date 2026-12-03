# ColourTrans's host test: c.dither, SetGCOL's dither patterns (from
# Colours s.Dither), built for this computer and run against patterns
# worked through by hand from the original's arithmetic.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/dithertest
	./work/dithertest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/dither" work/inc/dither.h
work/dithertest: dithertest.c ../c/dither ../h/dither | work/inc
	$(CC) $(CFLAGS) -o $@ dithertest.c -x c ../c/dither -x none
clean:
	rm -rf work
