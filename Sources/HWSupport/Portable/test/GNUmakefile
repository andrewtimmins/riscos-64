# Portable's host test: c.bmu, PortableHAL's BMU SWIs, against a fake
# HAL_BMU.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/bmutest
	./work/bmutest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/bmu" work/inc/bmu.h
work/bmutest: bmutest.c ../c/bmu ../h/bmu | work/inc
	$(CC) $(CFLAGS) -o $@ bmutest.c -x c ../c/bmu -x none
clean:
	rm -rf work
