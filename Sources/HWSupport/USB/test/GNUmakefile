# USB's host tests, built for this computer and run:
#   smsc95xxtest  c.smsc95xx, the LAN9514's registers and framing (the Pi 3
#                 Model B's wired network), against a fake chip
#   r8152test     c.r8152, the Realtek RTL8152/RTL8153's bring-up, link and
#                 framing (USB Ethernet adaptors and docks), against a fake chip
#   ehcitest      c.ehci against a model of an EHCI controller and a fake
#                 device (the RK3399's USB 2 hosts)
#   ohcitest      c.ohci against a model of an OHCI controller, the same
#   hidconstest   c.hidcons, media keys' consumer-control reports
#   hubtest       c.hub against a fake hub, USB 2 and a USB 3 hub's
#                 SuperSpeed side
#   dwc2test      c.hcd (the Pi's DWC) against a model of its channels:
#                 isochronous IN and OUT, ODDFRM, high bandwidth, a bulk
#                 transfer beside a stream, splits refused
#   uaudiotest    c.uaudio, the USB Audio Class descriptors (UAC 1 and 2):
#                 ADC1 appendix B's microphone and two headsets, by hand
#   uaudiodrvtest c.uaudiodrv, the USB Audio Class driver, on a fake usbdi
#                 and SoundStream: attach, start's requests, the transfers'
#                 samples to push, levels, stop, detach (UAC 1 and 2)
#   mbcodectest   c.mbcodec: NCM's NTB16, RNDIS, MBIM and QMUX messages against
#                 bytes worked out from their specifications, and c.mobileset's
#                 settings file (mobile broadband)
#   ethertest     a USB Ethernet link's rate, driver to DCI type to the
#                 Mb/s INETCTL_LINKS gives (h.dci, the 2.5 Gb/s fault)
#
#   gmake          build and run
CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc
HEADERS := usbclient uaudio dwc2 smsc95xx r8152 ehci ohci usb usbdi usbhc hcd hidcons hidtouch inputmerge xhci hub usbpointer mbcodec mobile
HCFLAGS := $(CFLAGS) -DUSB_HC_TEST -Wno-unused-function -I.

all: work/smsc95xxtest work/r8152test work/ehcitest work/ohcitest work/hidconstest work/hidtouchtest work/inputtest work/xhcitest work/hubtest work/ethertest work/uaudiotest work/uaudiodrvtest work/dwc2test work/mbcodectest work/clienttest

	./work/smsc95xxtest
	./work/r8152test
	./work/ehcitest
	./work/ohcitest
	./work/hidconstest
	./work/hidtouchtest
	./work/inputtest
	./work/xhcitest
	./work/hubtest
	./work/ethertest
	./work/uaudiotest
	./work/uaudiodrvtest
	./work/dwc2test
	./work/mbcodectest
	./work/clienttest
# The headers' links, made again whenever this file changes (a work/inc
# made before a header was added had no link to it, 23/11/2026).
work/inc: work/inc/.links
work/inc/.links: GNUmakefile
	@mkdir -p work/inc
	@for h in $(HEADERS); do ln -sf "$$(cd .. && pwd)/h/$$h" work/inc/$$h.h; done
	@ln -sf "$$(cd ../../../Networking/DCI && pwd)/h/dci" work/inc/dci.h
	@ln -sf "$$(cd ../../Sound/Common/h && pwd)/soundinput" work/inc/soundinput.h
	@ln -sf "$$(cd ../../Sound/Common/h && pwd)/soundsys" work/inc/soundsys.h
	@ln -sf "$$(pwd)/stub/platform.h" work/inc/platform.h
	@: > work/inc/kernel.h; : > work/inc/swis.h   # c.hub includes them and uses neither here
	@touch $@
work/smsc95xxtest: smsc95xxtest.c ../c/smsc95xx ../h/smsc95xx | work/inc
	$(CC) $(CFLAGS) -o $@ smsc95xxtest.c -x c ../c/smsc95xx -x none
work/r8152test: r8152test.c ../c/r8152 ../h/r8152 | work/inc
	$(CC) $(CFLAGS) -o $@ r8152test.c -x c ../c/r8152 -x none
work/ehcitest: ehcitest.c hcmodel.c hcmodel.h ../c/ehci ../h/ehci ../h/usbhc ../h/usbdi | work/inc
	$(CC) $(HCFLAGS) -o $@ ehcitest.c hcmodel.c -x c ../c/ehci -x none
work/ohcitest: ohcitest.c hcmodel.c hcmodel.h ../c/ohci ../h/ohci ../h/usbhc ../h/usbdi | work/inc
	$(CC) $(HCFLAGS) -o $@ ohcitest.c hcmodel.c -x c ../c/ohci -x none
work/xhcitest: xhcitest.c hcmodel.c hcmodel.h ../c/xhci ../h/xhci ../h/usbhc ../h/usbdi | work/inc
	$(CC) $(HCFLAGS) -o $@ xhcitest.c hcmodel.c -x c ../c/xhci -x none

work/ethertest: ethertest.c ../../../Networking/DCI/h/dci | work/inc
	$(CC) $(CFLAGS) -o $@ ethertest.c

work/mbcodectest: mbcodectest.c ../c/mbcodec ../h/mbcodec ../c/mobileset ../h/mobile | work/inc
	$(CC) $(CFLAGS) -DMOBILE_HOST_TEST -o $@ mbcodectest.c -x c ../c/mbcodec ../c/mobileset -x none

work/hubtest: hubtest.c ../c/hub ../h/hub ../h/usb ../h/usbdi | work/inc
	$(CC) $(CFLAGS) -o $@ hubtest.c -x c ../c/hub -x none

work/uaudiotest: uaudiotest.c uaudiodesc.h ../c/uaudio ../h/uaudio | work/inc
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ uaudiotest.c -x c ../c/uaudio -x none
work/dwc2test: dwc2test.c stub/kernel.h stub/swis.h ../c/hcd ../h/hcd ../h/dwc2 ../h/usbdi | work/inc
	$(CC) -Istub $(HCFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ dwc2test.c -x c ../c/hcd -x none
# c.uaudiodrv's SWIs go to the test's fake_swix (stub.kernel, stub.swis first).
work/uaudiodrvtest: uaudiodrvtest.c uaudiodesc.h stub/kernel.h stub/swis.h ../c/uaudiodrv ../c/uaudio ../h/uaudio ../h/usbdi | work/inc
	$(CC) -Istub $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ uaudiodrvtest.c -x c ../c/uaudiodrv ../c/uaudio -x none

work/hidconstest: hidconstest.c ../c/hidcons ../h/hidcons | work/inc
	$(CC) $(CFLAGS) -o $@ hidconstest.c -x c ../c/hidcons -x none
work/hidtouchtest: hidtouchtest.c ../c/hidtouch ../h/hidtouch | work/inc
	$(CC) $(CFLAGS) -o $@ hidtouchtest.c -x c ../c/hidtouch -x none
work/inputtest: inputtest.c ../c/inputmerge ../h/inputmerge | work/inc
	$(CC) $(CFLAGS) -o $@ inputtest.c -x c ../c/inputmerge -x none
clean:
	rm -rf work

# c.client's class driver registry (clienttest.c): registrations kept while
# the client lock is held, against its own kernel.h and swis.h.
work/clienttest: clienttest.c ../c/client ../h/usbclient ../h/usbdi | work/inc
	$(CC) -Istub/client $(CFLAGS) -Wno-unused-parameter -o $@ clienttest.c -x c ../c/client -x none
