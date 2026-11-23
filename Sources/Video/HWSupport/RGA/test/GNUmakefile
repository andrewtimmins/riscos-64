# RGA's host test: c.rgacmd's command words checked against the register
# layout (Linux rga-hw.h's facts) and run by a model of the engine's fill,
# copy and scale over host memory.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/rgatest
	./work/rgatest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/rga" work/inc/rga.h
work/rgatest: rgatest.c ../c/rgacmd ../h/rga | work/inc
	$(CC) $(CFLAGS) -o $@ rgatest.c -x c ../c/rgacmd -x none
clean:
	rm -rf work
