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
# Cast, a Miracast (Wi-Fi Display) source (Doc.Plans.Casting): a module,
# built as VNCServer is.  It shares two files with others rather than
# copying them: VNCServer's c.screen and c.planes (the primary display
# read, Pi HVS planes included, for mirroring) and !Recorder's c.swenc
# (H.264 where the VideoCore is not there or busy), built here with
# SWENC_EXTERNAL_THREADS and the SIMD flags (every call into it is inside
# an OS_SIMD claim, c.encode).
#
#   gmake          build work/Cast
#   gmake test     the host tests (test.GNUmakefile), the stream decoded
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
VNC      := ../VNCServer
REC      := ../../Apps/Recorder
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module session p2p capture encode audio pool dnssd mice rtsp wfd wfds ts selftest
OBJECTS  := $(OBJ)/CastHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/screen.o $(OBJ)/planes.o $(OBJ)/swenc.o $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -DSWENC_EXTERNAL_THREADS -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
.SECONDARY:

all: $(WORK)/Cast

# Our headers, and the two borrowed ones (VNCServer's h.vnc, !Recorder's
# h.swenc), as work/inc/*.h.
headers:
	$(call link_headers,$(WORK)/inc)
	@ln -sf ../../$(VNC)/h/vnc $(WORK)/inc/vnc.h
	@ln -sf ../../$(REC)/h/swenc $(WORK)/inc/swenc.h
	@ln -sf ../../../../HWSupport/Sound/Common/h/sharedsound $(WORK)/inc/sharedsound.h

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/CastHdr.s $(OBJ)/CastHdr.h &: cmhg/CastHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/CastHdr.s -d $(OBJ)/CastHdr.h cmhg/CastHdr

$(OBJ)/CastHdr.o: $(OBJ)/CastHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/CastHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/screen.o: $(VNC)/c/screen $(OBJ)/CastHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/planes.o: $(VNC)/c/planes $(OBJ)/CastHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/swenc.o: $(REC)/c/swenc $(OBJ)/CastHdr.h | libraries headers
	$(CC) $(SIMD_CFLAGS) -O2 -DSWENC_EXTERNAL_THREADS -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc \
	      -x c -c -o $@ $<

$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := Cast
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.Cast.Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/Cast.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Cast: $(WORK)/Cast.elf | tools
	$(BIN)/modlink -o $@ $<

test:
	@$(MAKE) -C test decode

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
