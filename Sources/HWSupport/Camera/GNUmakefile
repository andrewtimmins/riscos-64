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
# Camera, cameras for programs (USB Video Class, Doc.Plans.Webcam): a module, built as any
# module is (cmhg, KernelLib, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/Camera
#   gmake test     the UVC payload and descriptor checks on the host
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
USB      := ../USB
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module uvc uvcparse v4l2 csi camsensor debayer
OBJECTS  := $(OBJ)/CameraHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/rawcopy.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/Camera

# Our own headers, and the USB module's (h.usbclient and what it includes).
headers:
	$(call link_headers,$(WORK)/inc)
	$(call link_headers,$(WORK)/inc,$(USB))

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/CameraHdr.s $(OBJ)/CameraHdr.h &: cmhg/CameraHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/CameraHdr.s -d $(OBJ)/CameraHdr.h cmhg/CameraHdr

$(OBJ)/CameraHdr.o: $(OBJ)/CameraHdr.s
	$(AS) -o $@ $<

# The one file built for the SIMD unit (KernelLib h.simd): called only
# inside an OS_SIMD claim (c.csi).
$(OBJ)/rawcopy.o: c/rawcopy | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(SIMD_CFLAGS) -x c -c -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/CameraHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Camera.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Camera: $(WORK)/Camera.elf | tools
	$(BIN)/modlink -o $@ $<

# The host test: the UVC payload assembler and descriptor parser (c.uvcparse)
# with the host's compiler and C library.
HOSTCC   ?= cc
HOSTINC  := $(WORK)/hostinc

test:
	@mkdir -p $(HOSTINC)
	@ln -sf "$$(pwd)/h/uvcparse" $(HOSTINC)/uvcparse.h
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror -Wshadow -I$(HOSTINC) -x c c/uvcparse \
	      test/uvctest.c -o $(WORK)/uvctest
	$(WORK)/uvctest
	@ln -sf "$$(pwd)/h/camsensor" $(HOSTINC)/camsensor.h
	@ln -sf "$$(pwd)/h/debayer" $(HOSTINC)/debayer.h
	$(HOSTCC) -std=c11 -D_DEFAULT_SOURCE -O2 -Wall -Wextra -Werror -Wshadow -I$(HOSTINC) -x c c/camsensor \
	      -x c c/debayer -x none test/camtest.c -lm -o $(WORK)/camtest
	$(WORK)/camtest

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
