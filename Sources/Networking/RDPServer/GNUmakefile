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
# RDPServer (Doc.Plans.RDPServer 6.2): the module, and in its ResourceFS
# files RDPSession, the program that speaks the protocol for one
# connection, on FreeRDP's server library (Sources.Ports recipe freerdp:
# ./mkpkg freerdp first; PORTSWORK names another ports work directory).
#
#   c/module c/sha256     the module (KernelLib)
#   session/              RDPSession (CLib, FreeRDP, OpenSSL's libcrypto
#                         for FreeRDP's hashes; TLS is AcornSSL's)

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

RESDIR    ?= RDPServer
CFLAGS    += -DRESDIR='"$(RESDIR)"'

PORTSWORK ?= ../../Ports/work
# RDP_PORTSWORK: FreeRDP from another ports work directory than the one
# the card's apps take (13/12/2026: the RDP server's FreeRDP has the server
# NTLM verify hook, trdpusers', where !Remote's and !Scan's come from
# tvmall's).  Unset: PORTSWORK's.
RDP_PORTSWORK ?= $(PORTSWORK)
PORTS     := $(abspath $(RDP_PORTSWORK))/p
FREERDP   := $(PORTS)/freerdp/root/usr
RDP_INC   := -I$(FREERDP)/include/freerdp3 -I$(FREERDP)/include/winpr3 \
             -I$(PORTS)/openssl/root/usr/include
RDP_LIBS  := -L$(FREERDP)/lib -L$(PORTS)/openssl/root/usr/lib -L$(PORTS)/zlib/root/usr/lib \
             -lfreerdp-server3 -lfreerdp3 -lwinpr3 -lssl -lcrypto -lz -lm -lpthread

.PHONY: all session libraries tools clean FORCE

all: $(WORK)/RDPServer
session: $(WORK)/RDPSession,e1f

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

# --- RDPSession ---------------------------------------------------------------

$(FREERDP)/lib/libfreerdp-server3.a:
	@echo "RDPServer: no FreeRDP in $(RDP_PORTSWORK) (Sources/Ports: ./mkpkg freerdp)" >&2; exit 1

$(OBJ)/session_%.o: session/%.c session/keys.h $(SDK_LIBS) $(FREERDP)/lib/libfreerdp-server3.a
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -Wno-strict-prototypes -Wno-unused-parameter -Wno-deprecated-declarations \
	    $(RDP_INC) -c -o $@ $<

$(WORK)/RDPSession.elf: $(OBJ)/session_main.o $(OBJ)/session_keys.o $(SDK_LIBS) \
                        $(FREERDP)/lib/libfreerdp-server3.a
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/session_main.o $(OBJ)/session_keys.o $(RDP_LIBS)

$(WORK)/RDPSession,e1f: $(WORK)/RDPSession.elf
	$(CROSS)strip -o $@ $<

# --- the module ---------------------------------------------------------------

$(OBJ)/RDPServerHdr.s $(OBJ)/RDPServerHdr.h &: cmhg/RDPServerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RDPServerHdr.s -d $(OBJ)/RDPServerHdr.h cmhg/RDPServerHdr

$(OBJ)/RDPServerHdr.o: $(OBJ)/RDPServerHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module $(OBJ)/RDPServerHdr.h $(WORK)/resdir.$(RESDIR) | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/sha256.o: c/sha256 | libraries
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/resdir.$(RESDIR):
	@mkdir -p $(WORK)
	rm -f $(WORK)/resdir.*
	touch $@

# RDPSession goes into the module's ResourceFS files when FreeRDP has been
# built (Sources/Ports: ./mkpkg freerdp); without it the module is built
# alone, says so when started, and runs <RDPServer$Session> if that is set.
ifneq ($(wildcard $(FREERDP)/lib/libfreerdp-server3.a),)
SESSION   := $(WORK)/RDPSession,e1f
RES_EXTRA := $(SESSION) Resources.$(RESDIR).RDPSession
else
$(info RDPServer: no FreeRDP in $(RDP_PORTSWORK): the module is built without RDPSession)
endif
RES_NAME  := RDPServer
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/RDPServer.elf: $(OBJ)/RDPServerHdr.o $(OBJ)/module.o $(OBJ)/sha256.o $(OBJ)/resources.s.o \
                       $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/RDPServerHdr.o $(OBJ)/module.o $(OBJ)/sha256.o $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/RDPServer: $(WORK)/RDPServer.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
