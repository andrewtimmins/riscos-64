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
# AcornURI (Doc.Plans.OnlineAccounts 2): 5.30's URI handler interface, the
# module (c.module) and its Wimp task (c.task, a program on CLib carried in
# the module's ResourceFS as Resources.URI.URITask, WiFi's way).

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS     := ../../../Tools
BIN       := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK      := work
OBJ       := $(WORK)/o
OBJECTS   := $(OBJ)/URIHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o
CFLAGS    := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/URI

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/URIHdr.s $(OBJ)/URIHdr.h &: cmhg/URIHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/URIHdr.s -d $(OBJ)/URIHdr.h cmhg/URIHdr

$(OBJ)/URIHdr.o: $(OBJ)/URIHdr.s
	$(AS) -o $@ $<

$(OBJ)/module.o: c/module h/uri $(OBJ)/URIHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(OBJ)/sdk/task.o: c/task h/uri $(SDK_LIBS) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/URITask.elf: $(OBJ)/sdk/task.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/task.o

$(WORK)/URITask,e1f: $(WORK)/URITask.elf
	$(CROSS)strip -o $@ $<

RES_NAME  := URI
RES_FILES := Messages
RES_EXTRA := $(WORK)/URITask,e1f Resources.URI.URITask
include $(TOOLS)/mk/resources.mk

$(WORK)/URI.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) $(LIBGCC)

$(WORK)/URI: $(WORK)/URI.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
