# Portable's host tests: c.bmu, PortableHAL's BMU SWIs, against a fake
# HAL_BMU; App.c.powerrule, when !Power shuts down.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/bmutest work/powerruletest
	./work/bmutest
	./work/powerruletest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/bmu" work/inc/bmu.h
	@ln -sf "$$(cd .. && pwd)/h/powerrule" work/inc/powerrule.h
work/bmutest: bmutest.c ../c/bmu ../h/bmu | work/inc
	$(CC) $(CFLAGS) -o $@ bmutest.c -x c ../c/bmu -x none
work/powerruletest: powerruletest.c ../App/c/powerrule ../h/powerrule | work/inc
	$(CC) $(CFLAGS) -o $@ powerruletest.c -x c ../App/c/powerrule -x none
clean:
	rm -rf work
