# WiFi's host test: c.known, the remembered networks' list (the lines of
# <Boot$ChoicesRW>.WiFi.Networks and .Settings, old and new, and who may
# change what), built for this computer and run through its cases.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/knowntest
	./work/knowntest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/known" work/inc/known.h
work/knowntest: knowntest.c ../c/known ../h/known | work/inc
	$(CC) $(CFLAGS) -o $@ knowntest.c -x c ../c/known -x none
clean:
	rm -rf work
