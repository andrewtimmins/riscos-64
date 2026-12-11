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
# rfbtest on this computer (c.rfbtest): c.rfb and c.zrle as they are,
# zlib from Lib.zlib, and VNCServer's c.des without des_challenge (the
# one function that reads the AArch64 timer).

WORK  := work
ZLIB  := ../../../Lib/zlib/upstream
VNC   := ../../../Networking/VNCServer
HOSTCC ?= cc
ZSRC  := adler32.c crc32.c deflate.c inflate.c inffast.c inftrees.c trees.c zutil.c
CFLAGS := -std=c11 -O1 -g -Wall -Wextra -Werror -D_GNU_SOURCE -I$(WORK)/inc -I$(ZLIB)

.PHONY: all clean
all: $(WORK)/rfbtest
	./$(WORK)/rfbtest

$(WORK)/inc/rfb.h: ../h/rfb
	@mkdir -p $(WORK)/inc
	cp $< $@
	printf '#include "rfb.h"\n' > $(WORK)/inc/vnc.h
	: > $(WORK)/inc/kernel.h
	: > $(WORK)/inc/swis.h

$(WORK)/des.c: $(VNC)/c/des
	@mkdir -p $(WORK)
	sed '/^static uint8_t state\[8\];/,$$d' $< > $@

$(WORK)/rfbtest: c/rfbtest ../c/rfb ../c/zrle $(WORK)/des.c $(WORK)/inc/rfb.h
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/rfbtest -x c ../c/rfb -x c ../c/zrle -x c $(WORK)/des.c \
	    -x none $(addprefix $(ZLIB)/,$(ZSRC)) -w

# rfbgrab: c.rfb against a real server (by hand; see c.rfbgrab).
$(WORK)/rfbgrab: c/rfbgrab ../c/rfb ../c/zrle $(WORK)/des.c $(WORK)/inc/rfb.h
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/rfbgrab -x c ../c/rfb -x c ../c/zrle -x c $(WORK)/des.c \
	    -x none $(addprefix $(ZLIB)/,$(ZSRC)) -w

# rdpgrab: c.rdp against a real RDP server (by hand; see c.rdpgrab), on a
# FreeRDP built for this computer from the recipe's release:
#   gmake work/rdpgrab FREERDP_HOST=<its build dir> FREERDP_SRC=<its source>
# and run with LD_LIBRARY_PATH at the build's library directories.
FREERDP_HOST ?=
FREERDP_SRC  ?=
$(WORK)/rdpgrab: c/rdpgrab ../c/rdp ../h/rdp
	@mkdir -p $(WORK)/inc
	cp ../h/rdp $(WORK)/inc/rdp.h
	$(HOSTCC) -std=gnu11 -O1 -g -Wall -I$(WORK)/inc -I$(FREERDP_HOST)/include -I$(FREERDP_SRC)/include \
	    -I$(FREERDP_HOST)/winpr/include -I$(FREERDP_SRC)/winpr/include -o $@ -x c c/rdpgrab -x c ../c/rdp \
	    -L$(FREERDP_HOST)/client/common -L$(FREERDP_HOST)/libfreerdp -L$(FREERDP_HOST)/winpr/libwinpr \
	    -lfreerdp-client3 -lfreerdp3 -lwinpr3 -lpthread

clean:
	rm -rf $(WORK)
