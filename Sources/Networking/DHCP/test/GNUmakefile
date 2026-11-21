# DHCP's host test: c.choose, the choice between interfaces (which one
# carries the default route, whose name servers come first), built for
# this computer and run through the cases the board meets.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/choosetest
	./work/choosetest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/choose" work/inc/choose.h
work/choosetest: choosetest.c ../c/choose ../h/choose | work/inc
	$(CC) $(CFLAGS) -o $@ choosetest.c -x c ../c/choose -x none
clean:
	rm -rf work
