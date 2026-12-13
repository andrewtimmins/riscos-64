# Bluetooth's host tests: the parts that need no chip (c.h4, c.l2cap,
# c.sdp, c.inquiry, c.hid), built for this computer with the OS's calls
# replaced (stubs.c), fed what a controller and a HID device send, and
# checked against what the specification and Linux say must come back.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -Iwork/inc -D_DEFAULT_SOURCE
SRC     := h4 l2cap sdp inquiry hid hidparse crypto le smp gatt hog storeline storeset sbc avdtp avrcp rfcomm
all: work/bttest work/kbdtest work/uartdwtest work/hcitest work/voicetest
	./work/bttest
	./work/voicetest
	./work/hcitest
	./work/kbdtest
	./work/uartdwtest
work/inc:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done
# KernelLib h.machname (c.gatt, c.bcm): machine_name is stubs.c's.
work/kinc/machname.h:
	@mkdir -p work/kinc
	@ln -s "$$(cd ../../../Lib/KernelLib && pwd)/h/machname" $@
work/bttest: tests.c stubs.c $(addprefix ../c/,$(SRC)) | work/inc work/kinc/machname.h
	$(CC) $(CFLAGS) -Iwork/kinc -o $@ tests.c stubs.c $(foreach s,$(SRC),-x c ../c/$(s)) -x none -ldl -lm
# c.keyboard with the OS's calls recorded (kbdtest.c, kbdinc) and the USB
# driver's key map it shares: every key along KeyV.
VOICE   := at sbc msbc sco hfp sppmap
work/voicetest: voicetest.c hfptest.c $(addprefix ../c/,$(VOICE)) | work/inc
	$(CC) $(CFLAGS) -Ikbdinc -D_kernel_swi_regs=void -o $@ voicetest.c hfptest.c $(foreach s,$(VOICE),-x c ../c/$(s)) -x none -ldl -lm

work/usbinc:
	@mkdir -p work/usbinc
	@for h in ../../USB/h/*; do ln -sf "$$(cd ../../USB && pwd)/h/$$(basename $$h)" work/usbinc/$$(basename $$h).h; done
work/kbdtest: kbdtest.c ../c/keyboard ../../USB/c/keymap kbdinc/swis.h | work/inc work/usbinc
	$(CC) $(CFLAGS) -Ikbdinc -Iwork/usbinc -o $@ kbdtest.c -x c ../c/keyboard ../../USB/c/keymap -x none
# c.uartdw (the HAL-described 16550/DesignWare UART) against a register model.
work/hcitest: hcitest.c ../c/hci | work/inc
	$(CC) $(CFLAGS) -Ikbdinc -D_kernel_swi_regs=void -DHCI_TEST -o $@ hcitest.c -x c ../c/hci -x none

work/uartdwtest: uartdwtest.c ../c/uartdw | work/inc
	$(CC) $(CFLAGS) -Ikbdinc -DUARTDW_TEST -o $@ uartdwtest.c -x c ../c/uartdw -x none
clean:
	rm -rf work
