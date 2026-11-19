# Bluetooth's host tests: the parts that need no chip (c.h4, c.l2cap,
# c.sdp, c.inquiry, c.hid), built for this computer with the OS's calls
# replaced (stubs.c), fed what a controller and a HID device send, and
# checked against what the specification and Linux say must come back.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -Iwork/inc -D_DEFAULT_SOURCE
SRC     := h4 l2cap sdp inquiry hid hidparse crypto le smp gatt hog storeline storeset sbc avdtp avrcp
all: work/bttest
	./work/bttest
work/inc:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done
work/bttest: tests.c stubs.c $(addprefix ../c/,$(SRC)) | work/inc
	$(CC) $(CFLAGS) -o $@ tests.c stubs.c $(foreach s,$(SRC),-x c ../c/$(s)) -x none -ldl -lm
clean:
	rm -rf work
