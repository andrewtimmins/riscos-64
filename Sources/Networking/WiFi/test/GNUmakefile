# WiFi's host tests, built for this computer and run:
#   knowntest    c.known, the remembered networks' list (the lines of
#                <Boot$ChoicesRW>.WiFi.Networks and .Settings, old and new,
#                and who may change what)
#   sdiodwtest   c.sdiodw, the DesignWare MMC SDIO host (the RK3399's),
#                against a model of the controller and an SDIO card
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/knowntest work/sdiodwtest
	./work/knowntest
	./work/sdiodwtest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/known" work/inc/known.h
	@ln -sf "$$(cd .. && pwd)/h/wifi" work/inc/wifi.h
work/knowntest: knowntest.c ../c/known ../h/known | work/inc
	$(CC) $(CFLAGS) -o $@ knowntest.c -x c ../c/known -x none
work/sdiodwtest: sdiodwtest.c ../c/sdiodw ../h/wifi stub/kernel.h | work/inc
	$(CC) $(CFLAGS) -DSDIO_TEST -Istub -o $@ sdiodwtest.c -x c ../c/sdiodw -x none
clean:
	rm -rf work
