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
# VDecSoft's host test: c.swh264 (OpenH264, built for the host by
# Sources.Lib.openh264 'gmake host') decodes streams GStreamer's x264enc
# makes in each profile the engine offers, and its pictures must be the
# same bytes as GStreamer's avdec_h264 (FFmpeg's decoder) makes of them,
# or so close that only rounding can be the difference (compare.py).
#
# Measured 13/12/2026 with OpenH264 2.7.0: baseline, main and high are bit
# exact; crop (1080p High, B pictures) has one picture with 11 luma
# samples 1 or 2 off.  Not covered, because OpenH264 gets them wrong:
# B slices with temporal direct prediction (x264 --direct temporal: 36 dB
# and drifting; x264's default and most encoders' is spatial, which is
# exact).  2.4.1 also had B_8x8 wrong, which 2.7.0 put right.
#
#   gmake          (from VDecSoft: gmake test)
#
# Needs gst-launch-1.0 with x264enc and avdec_h264 (gstreamer1.0-plugins-
# ugly and gstreamer1.0-libav).  Everything is made in work/.

OH264 := ../../../../Lib/openh264
WORK  := work
SRC   := videotestsrc pattern=ball motion=sweep num-buffers=60 ! video/x-raw,format=I420

# name : width x height : x264enc's options
STREAMS := baseline main high crop
OPT_baseline := speed-preset=medium bframes=0 cabac=false
PROF_baseline := constrained-baseline
SIZE_baseline := 352,288
OPT_main := bframes=3 b-adapt=false cabac=true
PROF_main := main
SIZE_main := 352,288
OPT_high := bframes=2 cabac=true dct8x8=true weightb=true
PROF_high := high
SIZE_high := 640,368
OPT_crop := bframes=2 cabac=true
PROF_crop := high
SIZE_crop := 1920,1080

.PHONY: all clean
all: $(addprefix $(WORK)/,$(addsuffix .ok,$(STREAMS)))

$(OH264)/work-host/libopenh264dec.a:
	$(MAKE) -C $(OH264) host

$(WORK)/swdectest: swdectest.c ../c/swh264 ../h/swh264 $(OH264)/work-host/libopenh264dec.a
	@mkdir -p $(WORK)/inc
	ln -sf ../../../h/swh264 $(WORK)/inc/swh264.h
	gcc -O2 -g -Wall -Wextra -x c -I$(WORK)/inc -I$(OH264)/upstream/codec/api/wels -o $(WORK)/swh264.o \
	    -c ../c/swh264
	gcc -O2 -g -Wall -Wextra -I$(WORK)/inc -o $(WORK)/swdectest.o -c swdectest.c
	g++ -o $@ $(WORK)/swdectest.o $(WORK)/swh264.o $(OH264)/work-host/libopenh264dec.a \
	    $(OH264)/work-host/libopenh264common.a -lpthread

$(WORK)/%.h264:
	@mkdir -p $(WORK)
	gst-launch-1.0 -q $(SRC),width=$(word 1,$(subst $(comma), ,$(SIZE_$*))),height=$(word 2,$(subst $(comma), ,$(SIZE_$*))),framerate=30/1 \
	  ! x264enc $(OPT_$*) ! video/x-h264,profile=$(PROF_$*),stream-format=byte-stream \
	  ! filesink location=$@

$(WORK)/%.ref: $(WORK)/%.h264
	gst-launch-1.0 -q filesrc location=$< ! h264parse ! avdec_h264 ! video/x-raw,format=I420 ! filesink location=$@

$(WORK)/%.ok: $(WORK)/%.h264 $(WORK)/%.ref $(WORK)/swdectest
	$(WORK)/swdectest $< $(WORK)/$*.i420
	python3 compare.py $(WORK)/$*.i420 $(WORK)/$*.ref $(subst $(comma), ,$(SIZE_$*))
	@rm -f $(WORK)/$*.i420 $(WORK)/$*.ref
	@touch $@

comma := ,

clean:
	rm -rf $(WORK)
