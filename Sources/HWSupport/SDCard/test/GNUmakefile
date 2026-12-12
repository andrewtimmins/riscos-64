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
# SDCard's host tests: c.dwmmc (the RK3399's SD slot) against a model of
# the DesignWare controller with an SD card behind it, and c.emmc (the
# eMMC: adopted, read, written, flushed, boot partitions) against a model SDHCI and eMMC,
# c.sdlock (the card's lock) with host threads, and c.sdhci (a standard
# SDHCI: bring-up, UHS-I and its fallbacks) against a model SDHCI and SD card.

CC      := cc
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Iwork/inc -DDWMMC_HOST_TEST

all: work/dwmmctest work/emmctest work/sdlocktest work/sdhcitest
	./work/dwmmctest
	./work/emmctest
	./work/sdlocktest
	./work/sdhcitest

work/inc:
	@mkdir -p work/inc
	@for h in dwmmc sd sdcard sdhci sdlock; do ln -sf "$$(cd .. && pwd)/h/$$h" work/inc/$$h.h; done
	@ln -sf "$$(pwd)/stub-kernel.h" work/inc/kernel.h

work/dwmmctest: dwmmctest.c ../c/dwmmc ../h/dwmmc ../h/sd ../h/sdcard | work/inc
	$(CC) $(CFLAGS) -o $@ dwmmctest.c -x c ../c/dwmmc -x none

work/emmctest: emmctest.c ../c/emmc ../h/sdhci ../h/sd ../h/sdcard | work/inc work/sdhciinc
	$(CC) $(CFLAGS) -DEMMC_HOST_TEST -Iwork/sdhciinc -o $@ emmctest.c -x c ../c/emmc -x none

work/sdhciinc:
	@mkdir -p work/sdhciinc
	@for h in swis modlog platform; do ln -sf "$$(pwd)/stub-swis.h" work/sdhciinc/$$h.h; done

work/sdhcitest: sdhcitest.c ../c/sdhci ../h/sdhci ../h/sd ../h/sdcard stub-swis.h | work/inc work/sdhciinc
	$(CC) $(CFLAGS) -Wno-format-truncation -DSDHCI_HOST_TEST -Iwork/sdhciinc -o $@ sdhcitest.c -x c ../c/sdhci -x none

work/sdlocktest: sdlocktest.c ../c/sdlock ../h/sdlock | work/inc
	$(CC) $(CFLAGS) -DSDLOCK_HOST_TEST -pthread -o $@ sdlocktest.c -x c ../c/sdlock -x none

clean:
	rm -rf work
