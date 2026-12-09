# A RISC OS makefile, as amu and gmake take it
COMPONENT = Program
OBJS      = o.main o.wimp
CFLAGS   += -Wall ${INCLUDES}

include ../../Tools/mk/sdk.mk

ifeq ($(DEBUG),1)
CFLAGS += -g
endif

all: $(COMPONENT)

$(COMPONENT): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

o.%: c.%
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	-rm -rf o $(COMPONENT)

.PHONY: all clean
