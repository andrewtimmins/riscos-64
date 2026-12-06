# WiFi's host tests, built for this computer and run:
#   knowntest    c.known, the remembered networks' list (the lines of
#                <Boot$ChoicesRW>.WiFi.Networks and .Settings, old and new,
#                and who may change what)
#   sdiodwtest   c.sdiodw, the DesignWare MMC SDIO host (the RK3399's),
#                against a model of the controller and an SDIO card,
#                failures and their recovery included
#   bcdctest     c.bcdc's SDPCM frames against a model of the chip's side:
#                the firmware's window, a failed read's abort and NAK, the
#                50-frame bound
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
all: work/knowntest work/sdiodwtest work/bcdctest
	./work/knowntest
	./work/sdiodwtest
	./work/bcdctest
work/inc:
	@mkdir -p work/inc
	@ln -sf "$$(cd .. && pwd)/h/known" work/inc/known.h
	@ln -sf "$$(cd .. && pwd)/h/wifi" work/inc/wifi.h
work/knowntest: knowntest.c ../c/known ../h/known | work/inc
	$(CC) $(CFLAGS) -o $@ knowntest.c -x c ../c/known -x none
work/sdiodwtest: sdiodwtest.c ../c/sdiodw ../h/wifi stub/kernel.h | work/inc
	$(CC) $(CFLAGS) -DSDIO_TEST -Istub -o $@ sdiodwtest.c -x c ../c/sdiodw -x none
work/bcdctest: bcdctest.c ../c/bcdc ../h/wifi stub/kernel.h | work/inc
	$(CC) $(CFLAGS) -Istub -o $@ bcdctest.c -x c ../c/bcdc -x none
clean:
	rm -rf work
