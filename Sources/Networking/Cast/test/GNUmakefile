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
# Cast's host tests: the protocol code (c.dnssd, c.mice, c.rtsp, c.wfd,
# c.wfds, c.ts) and the self-tests the module runs, built for the host;
# then a transport stream from !Recorder's own encoder, decoded by
# GStreamer (no ffmpeg on the host), every frame counted.
#
#   gmake          build and run the self-tests
#   gmake decode   and the stream decoded
#   gmake clean

WORK    := ../work/test
REC     := ../../../Apps/Recorder
PROTO   := dnssd mice rtsp wfd wfds ts selftest
CFLAGS  := -O2 -Wall -Wextra -Werror -I$(WORK)/inc -std=gnu11

.PHONY: all decode clean

all: $(WORK)/hosttest
	$(WORK)/hosttest

$(WORK)/hosttest: hosttest.c $(addprefix ../c/,$(PROTO)) $(REC)/c/swenc ../h/cast ../h/castapi
	@mkdir -p $(WORK)/inc
	for h in cast castapi; do ln -sf ../../../h/$$h $(WORK)/inc/$$h.h; done
	ln -sf ../../../../../Apps/Recorder/h/swenc $(WORK)/inc/swenc.h
	cc $(CFLAGS) -x c $(addprefix ../c/,$(PROTO)) $(REC)/c/swenc -x c hosttest.c -lpthread -lm -o $@

decode: $(WORK)/hosttest
	$(WORK)/hosttest $(WORK)/cast.ts
	n=$$(gst-launch-1.0 -v filesrc location=$(WORK)/cast.ts ! tsdemux ! h264parse ! avdec_h264 ! \
	     fakesink silent=false 2>&1 | grep -c 'chain'); \
	echo "decode: $$n frames decoded"; test $$n -ge 60

clean:
	rm -f $(WORK)/hosttest $(WORK)/cast.ts
