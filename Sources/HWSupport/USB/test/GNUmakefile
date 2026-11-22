# USB's host test: c.smsc95xx, the LAN9514's registers and framing (the
# Pi 3 Model B's wired network), built for this computer and run against
# a fake chip and crafted transfers.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/smsc95xxtest
	./work/smsc95xxtest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/smsc95xx" work/inc/smsc95xx.h
work/smsc95xxtest: smsc95xxtest.c ../c/smsc95xx ../h/smsc95xx | work/inc
	$(CC) $(CFLAGS) -o $@ smsc95xxtest.c -x c ../c/smsc95xx -x none
clean:
	rm -rf work
