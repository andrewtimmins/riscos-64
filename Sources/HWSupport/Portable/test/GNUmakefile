# Portable's host tests: c.bmu, PortableHAL's BMU SWIs, against a fake
# HAL_BMU; App.c.powerrule, when !Power shuts down; c.sleep, the lid.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/bmutest work/powerruletest work/sleeptest
	./work/bmutest
	./work/powerruletest
	./work/sleeptest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/bmu" work/inc/bmu.h
	@ln -sf "$$(cd .. && pwd)/h/powerrule" work/inc/powerrule.h
	@ln -sf "$$(cd .. && pwd)/h/sleep" work/inc/sleep.h
work/bmutest: bmutest.c ../c/bmu ../h/bmu | work/inc
	$(CC) $(CFLAGS) -o $@ bmutest.c -x c ../c/bmu -x none
work/powerruletest: powerruletest.c ../App/c/powerrule ../h/powerrule | work/inc
	$(CC) $(CFLAGS) -o $@ powerruletest.c -x c ../App/c/powerrule -x none
work/sleeptest: sleeptest.c ../c/sleep ../h/sleep | work/inc
	$(CC) $(CFLAGS) -o $@ sleeptest.c -x c ../c/sleep -x none
clean:
	rm -rf work
