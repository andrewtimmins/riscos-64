# CloudFS's host test (Doc.Plans.CloudDrives 8): the plain-C half built
# for this computer and run against the replies in test/c/hosttest.
SRC   := ../c
PLAIN := json request oauthmsg onedrive gdrive dropbox pcloud box
CFLAGS := -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow -Iwork/inc -fsanitize=address,undefined

.PHONY: all run clean
all: work/hosttest
work/hosttest: c/hosttest $(addprefix $(SRC)/,$(PLAIN)) ../h/cloud
	@mkdir -p work/inc
	ln -sf ../../../h/cloud work/inc/cloud.h
	cc $(CFLAGS) -x c -o $@ c/hosttest $(addprefix $(SRC)/,$(PLAIN))
run: work/hosttest
	./work/hosttest
clean:
	rm -rf work
