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
# SprExtend's host test: the JPEG decoder (c.jpeg) compiled for the host
# with AddressSanitizer and UBSan (host.c stands in for KernelLib's
# bands and SIMD claim), run on JPEGs that jpegs.py makes with the host's
# own libjpeg-turbo (Pillow, ImageMagick) and checked against it (run).
#
#   gmake          build work/t_jpeg and run the test
#   gmake clean

HOSTCC   ?= gcc
WORK     := work
CFLAGS   := -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined \
            -Iinc -I$(WORK)/inc

.PHONY: all clean
all: $(WORK)/t_jpeg
	./run

$(WORK)/inc:
	@mkdir -p $@
	@ln -sf ../../../h/image $@/image.h
	@ln -sf ../../../h/jpegv $@/jpegv.h
	@ln -sf ../../../../../../Lib/KernelLib/h/bands $@/bands.h

$(WORK)/o/jpeg.o: ../c/jpeg | $(WORK)/inc
	@mkdir -p $(WORK)/o
	$(HOSTCC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/o/host.o: host.c | $(WORK)/inc
	@mkdir -p $(WORK)/o
	$(HOSTCC) $(CFLAGS) -c -o $@ $<

$(WORK)/t_jpeg: $(WORK)/o/jpeg.o $(WORK)/o/host.o
	$(HOSTCC) -fsanitize=address,undefined -o $@ $^

clean:
	rm -rf $(WORK)
