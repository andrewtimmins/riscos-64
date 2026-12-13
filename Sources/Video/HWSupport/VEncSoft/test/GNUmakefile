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
# VEncSoft's host test: c.swenc (OpenH264, built for the host by
# Sources.Lib.openh264 'gmake host') encodes GStreamer's test pictures;
# swenctest checks the access units (one a picture, IDR where it must
# be, the profile), GStreamer's avdec_h264 (FFmpeg) decodes the stream,
# and psnr.py measures the pictures against the source.
#
#   gmake          (from VEncSoft: gmake test)

OH264 := ../../../../Lib/openh264
WORK  := work

# name: width height bitrate gop profile least-mean-dB
CASES := cif_baseline cif_main hd_baseline
ARGS_cif_baseline := 352 288 800000 30 baseline 34
ARGS_cif_main     := 352 288 800000 0 main 34
ARGS_hd_baseline  := 1280 720 3000000 60 baseline 34

.PHONY: all clean
all: $(addprefix $(WORK)/,$(addsuffix .ok,$(CASES)))

$(OH264)/work-host/libopenh264enc.a:
	$(MAKE) -C $(OH264) host

$(WORK)/swenctest: swenctest.c ../c/swenc ../h/swenc $(OH264)/work-host/libopenh264enc.a
	@mkdir -p $(WORK)/inc
	ln -sf ../../../h/swenc $(WORK)/inc/swenc.h
	gcc -O2 -g -Wall -Wextra -x c -I$(WORK)/inc -I$(OH264)/upstream/codec/api/wels -o $(WORK)/swenc.o \
	    -c ../c/swenc
	gcc -O2 -g -Wall -Wextra -I$(WORK)/inc -o $(WORK)/swenctest.o -c swenctest.c
	g++ -o $@ $(WORK)/swenctest.o $(WORK)/swenc.o $(OH264)/work-host/libopenh264enc.a \
	    $(OH264)/work-host/libopenh264common.a -lpthread

# The source: 90 pictures of a moving ball over the colour bars' pattern.
$(WORK)/src-%.i420:
	@mkdir -p $(WORK)
	gst-launch-1.0 -q videotestsrc pattern=ball motion=sweep num-buffers=90 \
	  ! video/x-raw,format=I420,width=$(word 1,$(subst x, ,$*)),height=$(word 2,$(subst x, ,$*)),framerate=30/1 \
	  ! filesink location=$@

a = $(word $(2),$(ARGS_$(1)))

$(WORK)/%.ok: $(WORK)/swenctest
	@$(MAKE) -s $(WORK)/src-$(call a,$*,1)x$(call a,$*,2).i420
	$(WORK)/swenctest $(WORK)/src-$(call a,$*,1)x$(call a,$*,2).i420 $(call a,$*,1) $(call a,$*,2) \
	  $(call a,$*,3) $(call a,$*,4) $(call a,$*,5) $(WORK)/$*.h264
	gst-launch-1.0 -q filesrc location=$(WORK)/$*.h264 ! h264parse ! avdec_h264 \
	  ! video/x-raw,format=I420 ! filesink location=$(WORK)/$*.dec
	python3 psnr.py $(WORK)/$*.dec $(WORK)/src-$(call a,$*,1)x$(call a,$*,2).i420 \
	  $(call a,$*,1) $(call a,$*,2) $(call a,$*,6)
	@rm -f $(WORK)/$*.dec
	@touch $@

clean:
	rm -rf $(WORK)
