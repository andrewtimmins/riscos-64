# A DDE-style Makefile, written for the tests from AMU's public syntax.
CC      = cc
LINK    = link
CFLAGS  = -c -fussy -Ih -DANSWER=42 -Otime
OBJS    = o.main o.util
LIBS    = C:o.Stubs

.SUFFIXES: .o .c .h
.c.o:;  ${CC} ${CFLAGS} -o $@ $<

all: hello
	@echo built

hello: ${OBJS}
	${LINK} -o hello ${OBJS} ${LIBS}

o.main: c.main h.util
o.util: c.util h.util

clean:
	-delete o.main
	-delete o.util
	-delete hello
