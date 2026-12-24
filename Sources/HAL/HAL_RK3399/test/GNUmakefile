# Copyright 2026 RISC OS Developments Ltd
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# HAL_RK3399's host tests: the parts of the HAL that are logic over
# registers, run on the host against register arrays, since nobody here
# can run them on the Pinebook (gmake test in the HAL).

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wno-unused-function -Iwork/inc
HALINC  := $(abspath ../h)
KINC    := $(abspath ../../../Kernel/h)

TESTS   := voptest typectest pdtest rkboottest wdtest tracetest sduhstest

all: $(addprefix work/,$(TESTS))
	@for t in $(TESTS); do if [ $$t = rkboottest ]; then ./work/$$t work/fat.img work/fatfiles || exit 1; else ./work/$$t || exit 1; fi; done

work/inc:
	@mkdir -p work/inc
	@for h in vop video board rk3399 init typec usbpd; do ln -sf $(HALINC)/$$h work/inc/$$h.h; done
	@ln -sf $(KINC)/halapi work/inc/halapi.h
	@ln -sf $(abspath stub-log.h) work/inc/log.h

work/voptest: voptest.c ../c/vop ../c/video ../h/vop ../h/video | work/inc
	$(CC) $(CFLAGS) -DVIDEO_HOST_TEST -o $@ voptest.c -x c ../c/vop ../c/video -x none

work/typectest: typectest.c ../c/typec ../h/typec ../c/usbpd ../h/usbpd | work/inc
	$(CC) $(CFLAGS) -o $@ typectest.c -x c ../c/typec ../c/usbpd -x none

work/pdtest: pdtest.c ../c/usbpd ../h/usbpd ../h/typec | work/inc
	$(CC) $(CFLAGS) -o $@ pdtest.c -x c ../c/usbpd -x none

# RKBoot (HAL_RK3399 rkboot): its logic, its tree read back by c.fdt, and
# its FAT reader on a FAT32 image as Tools.rk3399.mkcard makes the card's
# first partition (mkfs.vfat, mtools; at sector 2048 behind an MBR):
# Image fragmented round a deleted file, a long-named Image.try.
work/rkboottest: rkboottest.c ../rkboot/c/choose ../rkboot/c/fdtw ../rkboot/c/fat ../c/fdt \
                 ../rkboot/h/rkboot ../h/board work/fat.img | work/inc
	@ln -sf $(abspath ../rkboot/h/rkboot) work/inc/rkboot.h
	$(CC) $(CFLAGS) -o $@ rkboottest.c -x c ../rkboot/c/choose ../rkboot/c/fdtw ../rkboot/c/fat \
	  ../c/fdt -x none

# c.watchdog against a model of WDT0 (wdtest.c), with its own headers so
# that the registers and the counter are the model's.
work/wdtest: wdtest.c ../c/watchdog ../h/watchdog stub-rkio.h stub-timer.h stub-log.h | work/inc
	@mkdir -p work/wdinc
	@ln -sf $(abspath stub-rkio.h) work/wdinc/rkio.h
	@ln -sf $(abspath stub-timer.h) work/wdinc/timer.h
	@ln -sf $(abspath stub-log.h) work/wdinc/log.h
	@ln -sf $(KINC)/halapi work/wdinc/halapi.h
	@ln -sf $(HALINC)/watchdog work/wdinc/watchdog.h
	$(CC) $(filter-out -Iwork/inc,$(CFLAGS)) -Iwork/wdinc -o $@ wdtest.c -x c ../c/watchdog -x none

# c.sduhs against a model of the Pinebook Pro's SD slot (sduhstest.c): two
# threads are two CPUs, a driver's power cycle and HAL_Reset's SAFE.
work/sduhstest: sduhstest.c ../c/sduhs ../h/board sduhsstub/rk3399.h sduhsstub/rkio.h stub-log.h | work/inc
	@mkdir -p work/sduhsinc
	@ln -sf $(abspath sduhsstub/rk3399.h) work/sduhsinc/rk3399.h
	@ln -sf $(abspath sduhsstub/rkio.h) work/sduhsinc/rkio.h
	@ln -sf $(abspath stub-log.h) work/sduhsinc/log.h
	@ln -sf $(KINC)/halapi work/sduhsinc/halapi.h
	@ln -sf $(HALINC)/board work/sduhsinc/board.h
	$(CC) $(filter-out -Iwork/inc,$(CFLAGS)) -Iwork/sduhsinc -o $@ sduhstest.c -x c ../c/sduhs -x none -lpthread

work/tracetest: tracetest.c ../c/rkbtrace ../h/rkbtrace ../h/rk3399 | work/inc
	@ln -sf $(HALINC)/rkbtrace work/inc/rkbtrace.h
	$(CC) $(CFLAGS) -o $@ tracetest.c -x c ../c/rkbtrace -x none

work/fat.img:
	@mkdir -p work/fatfiles
	@head -c 3000000 /dev/urandom > work/fatfiles/Image
	@head -c 700001 /dev/urandom > work/fatfiles/Image.try
	@head -c 2048 /dev/urandom > work/fatfiles/CMOS
	@printf 'rbootargs=cpus=6 jackserial\r\nx=1\r\n' > work/fatfiles/riscos.txt
	@head -c 1500000 /dev/urandom > work/fatfiles/Gone
	@rm -f work/p1.img && truncate -s 64M work/p1.img
	@mkfs.vfat -F 32 -n PBPBOOT -s 1 work/p1.img >/dev/null
	@mcopy -i work/p1.img work/fatfiles/Gone ::/Gone
	@mcopy -i work/p1.img work/fatfiles/CMOS ::/CMOS
	@# A filler leaving 2.5 MB free at the end, so that Image wraps round
	@# into the hole Gone leaves: a file in two runs.
	@free=$$(mdir -i work/p1.img ::/ | sed -n 's/ //g; s/bytesfree//p'); \
	  head -c $$((free - 2500000)) /dev/zero > work/filler && \
	  mcopy -i work/p1.img work/filler ::/Filler && rm -f work/filler
	@mdel -i work/p1.img ::/Gone
	@mcopy -i work/p1.img work/fatfiles/Image ::/Image
	@mcopy -i work/p1.img work/fatfiles/Image.try ::/Image.try
	@mcopy -i work/p1.img work/fatfiles/riscos.txt ::/riscos.txt
	@rm -f work/fat.img.tmp && truncate -s 65M work/fat.img.tmp
	@printf 'label: dos\nunit: sectors\nstart=2048, size=131072, type=c\n' | \
	  sfdisk --no-reread --no-tell-kernel -q work/fat.img.tmp
	@dd if=work/p1.img of=work/fat.img.tmp bs=512 seek=2048 conv=notrunc status=none
	@rm -f work/p1.img && mv work/fat.img.tmp work/fat.img
	@mshowfat -i work/fat.img@@1M ::/Image

clean:
	rm -rf work
