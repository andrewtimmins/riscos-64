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
# VNCServer, an RFB 3.8 server (RFC 6143): a module, built as any module
# is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink),
# with its Messages and *Help text in ResourceFS (Tools.mk.resources/mk).
#
#   gmake          build work/VNCServer
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module net rfb screen planes encode deflate des input pool
OBJECTS  := $(OBJ)/VNCServerHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/VNCServer $(WORK)/VNCDisplay

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/VNCServerHdr.s $(OBJ)/VNCServerHdr.h &: cmhg/VNCServerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/VNCServerHdr.s -d $(OBJ)/VNCServerHdr.h cmhg/VNCServerHdr

$(OBJ)/VNCServerHdr.o: $(OBJ)/VNCServerHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/VNCServerHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The Messages in ResourceFS are the Messages with the CmdHelp after
# them, as 32-bit RISC OS's build puts them together (BuildSys
# Makefiles.CModule, resources_cmdhelp: FAPPEND Messages CmdHelp), and as
# Desktop.ShellCLI's makefile does here.
$(WORK)/Messages: Resources/UK/Messages Resources/UK/CmdHelp
	@mkdir -p $(WORK)
	cat Resources/UK/Messages Resources/UK/CmdHelp > $@

RES_NAME  := VNCServer
RES_FILES :=
RES_EXTRA := $(WORK)/Messages Resources.VNCServer.Messages
include $(TOOLS)/mk/resources.mk

$(WORK)/VNCServer.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VNCServer: $(WORK)/VNCServer.elf | tools
	$(BIN)/modlink -o $@ $<

# VNCDisplay: the same sources with VNC_DISPLAY, c.display in place of
# c.screen and c.planes (Doc.Plans.Displays, "The test driver"), in a
# directory of their own; VNCServer's Messages, which it reads from
# VNCServer's ResourceFS files.
DOBJ     := $(WORK)/od
DSOURCES := module net rfb display encode deflate des input pool
DOBJECTS := $(DOBJ)/VNCDisplayHdr.o $(addprefix $(DOBJ)/,$(addsuffix .o,$(DSOURCES)))

$(DOBJ)/VNCDisplayHdr.s $(DOBJ)/VNCDisplayHdr.h &: cmhg/VNCDisplayHdr VersionNum | tools libraries
	@mkdir -p $(DOBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(DOBJ)/VNCDisplayHdr.s -d $(DOBJ)/VNCDisplayHdr.h cmhg/VNCDisplayHdr

$(DOBJ)/VNCDisplayHdr.o: $(DOBJ)/VNCDisplayHdr.s
	$(AS) -o $@ $<

$(DOBJ)/%.o: c/% $(DOBJ)/VNCDisplayHdr.h | libraries headers
	$(CC) $(CFLAGS) -DVNC_DISPLAY -I$(DOBJ) -x c -c -o $@ $<

$(WORK)/VNCDisplay.elf: $(DOBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(DOBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/VNCDisplay: $(WORK)/VNCDisplay.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)
-include $(wildcard $(DOBJ)/*.d)

clean:
	rm -rf $(WORK)
