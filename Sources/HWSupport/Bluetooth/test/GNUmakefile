# Bluetooth's host tests: the parts that need no chip (c.h4, c.l2cap,
# c.sdp, c.inquiry, c.hid), built for this computer with the OS's calls
# replaced (stubs.c), fed what a controller and a HID device send, and
# checked against what the specification and Linux say must come back.
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -Iwork/inc -D_DEFAULT_SOURCE
SRC     := h4 l2cap sdp inquiry hid hidparse crypto le smp gatt hog storeline storeset sbc avdtp avrcp rfcomm ldacenc blemidi obex bnep usbhciasm usbfw a2dpcodec aptx aptxtables aptxa2dp
# The vendored codecs (Doc.Plans.BluetoothFull 3), built for the host.
LDAC    := ../../../Lib/libldac/upstream
LDACINC := -I$(LDAC)/inc -I$(LDAC)/src -I$(LDAC)/abr/inc
LDACOBJ := work/ldac/ldaclib.o work/ldac/ldacBT.o work/ldac/ldacBT_abr.o
LC3     := ../../../Lib/liblc3/upstream
LC3OBJ  := $(addprefix work/lc3/,$(addsuffix .o,attdet bits bwdet energy lc3 ltpf mdct plc sns spec tables tns))
all: work/bttest work/kbdtest work/uartdwtest work/hcitest work/voicetest work/codectest work/aptxtest work/connecttest
	@if [ -f /lib/firmware/rtl_bt/rtl8761bu_fw.bin.zst ] && command -v zstd >/dev/null; then zstd -dqf /lib/firmware/rtl_bt/rtl8761bu_fw.bin.zst -o work/rtl8761bu_fw.bin; fi
	./work/bttest
	./work/codectest
	./work/aptxtest
	./work/voicetest
	./work/hcitest
	./work/kbdtest
	./work/uartdwtest
	./work/connecttest
.PHONY: work/inc
work/inc:
	@mkdir -p work/inc
	@for h in ../h/*; do ln -sf "$$(cd .. && pwd)/h/$$(basename $$h)" work/inc/$$(basename $$h).h; done
# KernelLib h.machname (c.gatt, c.bcm): machine_name is stubs.c's.
work/kinc/machname.h:
	@mkdir -p work/kinc
	@ln -s "$$(cd ../../../Lib/KernelLib && pwd)/h/machname" $@
work/ldac/%.o: $(LDAC)/src/%.c
	@mkdir -p work/ldac
	$(CC) -O2 -w $(LDACINC) -c -o $@ $<
work/ldac/ldacBT_abr.o: $(LDAC)/abr/src/ldacBT_abr.c
	@mkdir -p work/ldac
	$(CC) -O2 -w $(LDACINC) -c -o $@ $<
work/lc3/%.o: $(LC3)/src/%.c
	@mkdir -p work/lc3
	$(CC) -O2 -w -I$(LC3)/include -I$(LC3)/src -c -o $@ $<
# The aptX and aptX HD encoders (c.aptx) against every vector of
# Doc/Plans/aptX-Spec.md 14, optimised as the module is.
APTX    := aptx aptxtables aptxa2dp a2dpcodec
work/aptxtest: aptxtest.c aptxvectors.h $(addprefix ../c/,$(APTX)) | work/inc work/kinc/machname.h
	$(CC) $(CFLAGS) -O2 -DAPTX_TRACE -Iwork/kinc -o $@ aptxtest.c $(foreach s,$(APTX),-x c ../c/$(s)) -x none -lm
work/codectest: codectest.c ../c/ldacenc ../c/lc3codec $(LDACOBJ) $(LC3OBJ) | work/inc
	$(CC) $(CFLAGS) -DWITH_LC3 -Isimdinc $(LDACINC) -I$(LC3)/include -o $@ codectest.c -x c ../c/ldacenc -x c ../c/lc3codec -x none $(LDACOBJ) $(LC3OBJ) -lm
work/bttest: tests.c stubs.c $(addprefix ../c/,$(SRC)) $(LDACOBJ) | work/inc work/kinc/machname.h
	$(CC) $(CFLAGS) -Iwork/kinc -Isimdinc $(LDACINC) -o $@ tests.c stubs.c $(foreach s,$(SRC),-x c ../c/$(s)) -x none $(LDACOBJ) -ldl -lm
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

# Bluetooth_Connect and Bluetooth_Disconnect (c.connect) on a scripted stack.
work/connecttest: connecttest.c ../c/connect | work/inc
	$(CC) $(CFLAGS) -Ikbdinc -o $@ connecttest.c

work/uartdwtest: uartdwtest.c ../c/uartdw | work/inc
	$(CC) $(CFLAGS) -Ikbdinc -DUARTDW_TEST -o $@ uartdwtest.c -x c ../c/uartdw -x none
clean:
	rm -rf work
