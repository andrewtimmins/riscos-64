# CloudFS's host test (Doc.Plans.CloudDrives 8): the plain-C half built
# for this computer and run against the replies in test/c/hosttest, with
# MEGA's cryptography (test/c/megatest) on mbedTLS built here from the
# tree's own copy (its default configuration).  megahost drives MEGA's
# operations (c.megaops) against test/mockmega.py over plain sockets:
# "make mega" starts the mock, runs it and stops the mock.
SRC     := ../c
PLAIN   := json request oauthmsg onedrive gdrive dropbox pcloud box megacrypto megaops
MBED    := ../../../Lib/mbedTLS/upstream
MBEDLIB := work/mbedtls/libmbedcrypto.a
MBEDSRC := $(wildcard $(MBED)/library/*.c)
MBEDOBJ := $(patsubst $(MBED)/library/%.c,work/mbedtls/%.o,$(MBEDSRC))
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow -Iwork/inc -I$(MBED)/include \
           -fsanitize=address,undefined
PORT    ?= 8659

.PHONY: all run mega clean
all: work/hosttest work/megahost

work/mbedtls/%.o: $(MBED)/library/%.c
	@mkdir -p work/mbedtls
	cc -O2 -I$(MBED)/include -I$(MBED)/library -c -o $@ $<

$(MBEDLIB): $(MBEDOBJ)
	ar rcs $@ $^

work/inc/cloud.h: ../h/cloud ../h/mega
	@mkdir -p work/inc
	ln -sf ../../../h/cloud work/inc/cloud.h
	ln -sf ../../../h/mega work/inc/mega.h

work/hosttest: c/hosttest c/megatest $(addprefix $(SRC)/,$(PLAIN)) ../h/cloud ../h/mega \
               work/inc/cloud.h $(MBEDLIB)
	cc $(CFLAGS) -D_GNU_SOURCE -x c -o $@ c/hosttest c/megatest $(addprefix $(SRC)/,$(PLAIN)) \
	   -x none $(MBEDLIB)

work/megahost: c/megahost $(addprefix $(SRC)/,$(PLAIN)) ../h/cloud ../h/mega work/inc/cloud.h \
               $(MBEDLIB)
	cc $(CFLAGS) -D_GNU_SOURCE -pthread -x c -o $@ c/megahost $(addprefix $(SRC)/,$(PLAIN)) \
	   -x none $(MBEDLIB)

run: work/hosttest
	./work/hosttest

mega: work/megahost
	@python3 mockmega.py $(PORT) --bind 127.0.0.1 2>work/mockmega.log & echo $$! > work/mock.pid; \
	 for i in $$(seq 1 120); do curl -sf http://127.0.0.1:$(PORT)/mock/stats >/dev/null && break; sleep 1; done; \
	 ./work/megahost http://127.0.0.1:$(PORT); r=$$?; kill $$(cat work/mock.pid); exit $$r

clean:
	rm -rf work
