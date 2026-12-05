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
# !Recorder, the screen recorder (Doc.Plans.ScreenRecording): a native
# static program on the SDK (c.main, c.capture, c.mp4, c.audio), its
# Templates and sprites (mkapp).  Carried in VideoEncode's ResourceFS as
# Apps.!Recorder (Video.HWSupport.VideoEncode GNUmakefile).
#
#   gmake          work/RecorderApp,e1f, work/Templates, work/Sprites,ff9
#   gmake test     the MP4 writer on the host, checked with ffprobe
#                  (FFPROBE, FFMPEG: a host FFmpeg with H.264 decoding)

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := main capture mp4 audio swenc shot
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

.PHONY: all headers test clean
.SECONDARY:

all: $(WORK)/RecorderApp,e1f $(WORK)/Templates

headers:
	$(call link_headers,$(WORK)/inc)

# zlib (CLib's port, static) for the screenshots' PNGs (c.shot), installed
# in the SDK if it is not there yet.
ZLIB := $(SDK_DIR)/riscos64/lib/libz.a
$(ZLIB): | $(SDK_LIBC)
	$(MAKE) -s -C ../../Lib/zlib install

$(OBJ)/%.o: c/% h/capture h/mp4 h/audio h/swenc h/shot $(SDK_LIBC) $(ZLIB) | headers
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wall -Wextra -Werror -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/RecorderApp: $(OBJECTS) $(SDK_LIBC) $(ZLIB)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJECTS) -lz

$(WORK)/RecorderApp,e1f: $(WORK)/RecorderApp
	$(CROSS)strip -o $@ $<

$(WORK)/Templates $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 &: mkapp $(TOOLS)/mk/wimpgrid.py \
                                   ../../SystemRes/DesktopBoot/Configure/mkicons
	@mkdir -p $(WORK)
	@python3 mkapp $(WORK)/Templates $(WORK)/Sprites,ff9 $(WORK)/Sprites11,ff9 > /dev/null

# The host test: c.mp4 built for the host, an H.264 stream (60 frames of
# *VEncTest's pattern, made on a Pi) muxed at 30 frames a second with and
# without sound, and what ffprobe counts checked.
FFPROBE ?= ffprobe
FFMPEG  ?= ffmpeg
TEST_STREAM ?= test/pattern.h264
test: | headers
	@mkdir -p $(WORK)/test
	cc -O2 -Wall -Wextra -Werror -I$(WORK)/inc -x c c/mp4 -x c test/mp4test.c -lm -o $(WORK)/test/mp4test
	$(WORK)/test/mp4test $(TEST_STREAM) $(WORK)/test/v.mp4 30
	$(WORK)/test/mp4test $(TEST_STREAM) $(WORK)/test/va.mp4 30 48000
	test "$$($(FFPROBE) -v error -count_frames -select_streams v -show_entries stream=nb_read_frames -of csv=p=0 $(WORK)/test/v.mp4)" = 60
	test "$$($(FFPROBE) -v error -select_streams v -show_entries stream=r_frame_rate -of csv=p=0 $(WORK)/test/v.mp4)" = 30/1
	test "$$($(FFPROBE) -v error -select_streams a -show_entries stream=codec_name -of csv=p=0 $(WORK)/test/va.mp4)" = pcm_s16le
	$(FFMPEG) -v error -i $(WORK)/test/va.mp4 -an -c:v rawvideo -f null -
	cc -O2 -Wall -Wextra -Werror -I$(WORK)/inc -x c c/swenc -x c test/swenctest.c -lm -lpthread -o $(WORK)/test/swenctest
	set -e; for t in "330 250 20 7 1" "330 250 40 13 0" "330 250 40 13 2" "1280 720 30 100 1" "64 48 10 3 1"; do \
	  set -- $$t; \
	  $(WORK)/test/swenctest $$1 $$2 $$3 $$4 $(WORK)/test/s.h264 $(WORK)/test/s-expected.yuv $$5; \
	  $(FFMPEG) -v error -y -i $(WORK)/test/s.h264 -f rawvideo -pix_fmt yuv420p $(WORK)/test/s-decoded.yuv; \
	  cmp $(WORK)/test/s-decoded.yuv $(WORK)/test/s-expected.yuv; \
	done
	@echo "Recorder: mp4 and own-encoder tests passed"

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf work
