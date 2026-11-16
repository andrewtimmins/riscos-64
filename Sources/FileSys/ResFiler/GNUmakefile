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
# The Resource Filer: a program built on CLib (Tools.mk.sdk/mk) carried
# by a module of its own, on KernelLib, which is the Filer's arrangement
# and for the same reason (Desktop.Filer).
#
#   gmake          build work/ResFiler (the module) and work/ResFilerTask
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/ResFiler

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/ResFilerHdr.s $(OBJ)/ResFilerHdr.h &: cmhg/ResFilerHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/ResFilerHdr.s -d $(OBJ)/ResFilerHdr.h cmhg/ResFilerHdr

$(OBJ)/ResFilerHdr.o: $(OBJ)/ResFilerHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/ResFilerHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib (Tools.mk.sdk/mk).
$(OBJ)/sdk/%.o: c/% $(OBJ)/ResFilerHdr.h $(SDK_LIBC) | headers
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -I$(OBJ) -x c -c -o $@ $<

# The task: an ELF program at &8000, entered at the C library's _start.
TASK_OBJS := $(OBJ)/sdk/resfiler.o

$(WORK)/ResFilerTask: $(TASK_OBJS) $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(TASK_OBJS)

# Without its debugging information, and typed &E1F by its name, which is
# what makes *Run run it (Tools.resgen).
$(WORK)/ResFiler,e1f: $(WORK)/ResFilerTask
	$(CROSS)strip -o $@ $<

RES_NAME  := ResFiler
RES_FILES :=
RES_EXTRA := $(WORK)/ResFiler,e1f Resources.ResFiler.ResFiler \
             Resources/UK/Messages Resources.ResFiler.Messages
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/ResFiler.elf: $(OBJ)/ResFilerHdr.o $(OBJ)/module.o $(OBJ)/resources.s.o \
                      $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ \
	      $(OBJ)/ResFilerHdr.o $(OBJ)/module.o \
	      $(OBJ)/resources.s.o $(LIBRARIES) $(LIBGCC)

$(WORK)/ResFiler: $(WORK)/ResFiler.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
