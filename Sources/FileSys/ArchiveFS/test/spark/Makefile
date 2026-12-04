# Host harness for ArchiveFS's Spark, Arc and ArcFS readers (c.fmtspark,
# c.fmtarcfs, c.lzw).  gmake; ./harness archive [outdir]

TOP   = ../..
BUILD = build
CC   ?= gcc

all: $(BUILD)/harness

$(BUILD)/inc/archivefs.h $(BUILD)/inc/lzw.h:
	mkdir -p $(BUILD)/inc
	ln -sf ../../$(TOP)/h/archivefs $(BUILD)/inc/archivefs.h
	ln -sf ../../$(TOP)/h/lzw $(BUILD)/inc/lzw.h

$(BUILD)/harness: harness.c $(TOP)/c/fmtspark $(TOP)/c/fmtarcfs $(TOP)/c/lzw $(TOP)/h/archivefs $(TOP)/h/lzw | $(BUILD)/inc/archivefs.h $(BUILD)/inc/lzw.h
	$(CC) -std=c11 -D_DEFAULT_SOURCE -O2 -g -Wall -Wextra -Werror -Wshadow -fsanitize=address,undefined \
	  -I. -I$(BUILD)/inc -o $@ harness.c -x c $(TOP)/c/fmtspark -x c $(TOP)/c/fmtarcfs -x c $(TOP)/c/lzw

clean:
	rm -rf $(BUILD)

.PHONY: all clean
