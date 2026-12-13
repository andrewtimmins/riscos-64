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
# FileSwitch, RISC OS's interface to files: a module, built as any module
# is (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/FileSwitch
#   gmake test     the host tests of what a copy carries (c.metaplan), of
#                  links' names (c.linkname) and of the storm rule (c.storm)
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module commands vfscall fserror memory fsdirs fspath filetype fsobject fsutils \
            openfile fscat convert osfile osfind osargs osbytes osgbpb fscontrol variables run \
            bootopt upcall fsmodule natives metaplan fsmeta linkname changes storm
OBJECTS  := $(OBJ)/FileSwitchHdr.o $(OBJ)/resources.s.o $(OBJ)/vectors.s.o $(OBJ)/fsentry.s.o \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/FileSwitch

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FileSwitchHdr.s $(OBJ)/FileSwitchHdr.h &: cmhg/FileSwitchHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FileSwitchHdr.s -d $(OBJ)/FileSwitchHdr.h cmhg/FileSwitchHdr

$(OBJ)/FileSwitchHdr.o: $(OBJ)/FileSwitchHdr.s
	$(AS) -o $@ $<

$(OBJ)/vectors.s.o: s/vectors
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(OBJ)/fsentry.s.o: s/fsentry
	@mkdir -p $(OBJ)
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/FileSwitchHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/FileSwitch.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/FileSwitch: $(WORK)/FileSwitch.elf | tools
	$(BIN)/modlink -o $@ $<

# Its own files, for ResourceFS (Tools.mk.resources/mk).
RES_NAME  := FileSwitch
RES_FILES := Messages
include $(TOOLS)/mk/resources.mk

# The host test: which of an object's description goes where, by what the
# destination holds (c.metaplan, plain C).
$(WORK)/metatest: test/c/metatest c/metaplan h/metaplan
	@mkdir -p $(WORK)/hostinc
	cp h/metaplan $(WORK)/hostinc/metaplan.h
	cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/hostinc -o $@ \
	   -x c test/c/metatest -x c c/metaplan

$(WORK)/linktest: test/c/linktest c/linkname h/linkname
	@mkdir -p $(WORK)/hostinc
	cp h/linkname $(WORK)/hostinc/linkname.h
	cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/hostinc -o $@ \
	   -x c test/c/linktest -x c c/linkname

# The storm rule for changes made outside FileSwitch (c.storm, plain C).
$(WORK)/stormtest: test/c/stormtest c/storm h/storm
	@mkdir -p $(WORK)/hostinc
	cp h/storm $(WORK)/hostinc/storm.h
	cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/hostinc -o $@ \
	   -x c test/c/stormtest -x c c/storm

test: $(WORK)/metatest $(WORK)/linktest $(WORK)/stormtest
	$(WORK)/metatest
	$(WORK)/linktest
	$(WORK)/stormtest

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
