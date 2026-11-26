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

TESTS   := voptest typectest pdtest

all: $(addprefix work/,$(TESTS))
	@for t in $(TESTS); do ./work/$$t || exit 1; done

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

clean:
	rm -rf work
