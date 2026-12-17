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
# RemoteDebug, the serial line to a board with no one at it (*Receive,
# *Send, *ScreenShot): a module, built as any module is (cmhg, the C
# library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/RemoteDebug
#   gmake hosttest the host test of what PUT works out (hosttest c.puttest)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module zmodem receive send screenshot input keypress net putname lz4 hmac
OBJECTS  := $(OBJ)/RemoteDebugHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools hosttest clean FORCE
.SECONDARY:

all: $(WORK)/RemoteDebug

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/RemoteDebugHdr.s $(OBJ)/RemoteDebugHdr.h &: cmhg/RemoteDebugHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/RemoteDebugHdr.s -d $(OBJ)/RemoteDebugHdr.h cmhg/RemoteDebugHdr

$(OBJ)/RemoteDebugHdr.o: $(OBJ)/RemoteDebugHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/RemoteDebugHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/RemoteDebug.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/RemoteDebug: $(WORK)/RemoteDebug.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

# On the host, with the host's compiler: c.putname alone, which has
# nothing of RISC OS's in it.
hosttest:
	@mkdir -p $(WORK)/host/inc
	@ln -sf $(abspath h/putname) $(WORK)/host/inc/putname.h
	cc -std=c11 -Wall -Wextra -Werror -I$(WORK)/host/inc -o $(WORK)/host/puttest \
	   -x c hosttest/c/puttest -x c c/putname
	$(WORK)/host/puttest
	@mkdir -p $(WORK)/host/lz4
	@ln -sf $(abspath h/lz4) $(WORK)/host/inc/lz4.h
	cc -std=c11 -Wall -Wextra -Werror -I$(WORK)/host/inc -o $(WORK)/host/lz4test \
	   -x c hosttest/c/lz4test -x c c/lz4
	$(WORK)/host/lz4test $(WORK)/host/lz4
	@ln -sf $(abspath h/hmac) $(WORK)/host/inc/hmac.h
	cc -std=c11 -Wall -Wextra -Werror -I$(WORK)/host/inc -o $(WORK)/host/hmactest \
	   -x c hosttest/c/hmactest -x c c/hmac
	$(WORK)/host/hmactest
	@ln -sf $(abspath h/keypress) $(WORK)/host/inc/keypress.h
	cc -std=c11 -Wall -Wextra -Werror -Ihosttest/keypress -I$(WORK)/host/inc -o $(WORK)/host/keypresstest \
	   -x c hosttest/c/keypresstest -x c c/keypress
	$(WORK)/host/keypresstest

clean:
	rm -rf $(WORK)
