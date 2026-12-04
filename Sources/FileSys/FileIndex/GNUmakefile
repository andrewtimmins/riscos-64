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
# FileIndex (Doc.Plans.FileSearch): the module, on KernelLib, carrying
# three programs on CLib (Tools.mk.sdk/mk) in ResourceFS: the Search
# task, the Indexer it runs, and locate, which !Unix's bin takes.
#
#   gmake          work/FileIndex (the module), work/locate
#   gmake test     the host test of the index and the search
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o

CFLAGS   := $(PRIVILEGED_CFLAGS) -Ih -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean test FORCE
.SECONDARY:

all: $(WORK)/FileIndex $(WORK)/locate,e1f

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FileIndexHdr.s $(OBJ)/FileIndexHdr.h &: cmhg/FileIndexHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FileIndexHdr.s -d $(OBJ)/FileIndexHdr.h cmhg/FileIndexHdr

$(OBJ)/FileIndexHdr.o: $(OBJ)/FileIndexHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% h/fileindex $(OBJ)/FileIndexHdr.h | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(CFLAGS) -x c -c -o $@ $<

# The programs, on CLib.  h.fileindex is plain C and is shared; the
# kernel side's headers are not given them.
$(OBJ)/sdkinc/fileindex.h: h/fileindex
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@

$(OBJ)/sdkinc/searchpanel.h: h/searchpanel
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@

$(OBJ)/sdk/%.o: c/% $(OBJ)/sdkinc/fileindex.h $(OBJ)/sdkinc/searchpanel.h $(SDK_LIBC)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/sdkinc -x c -c -o $@ $<

$(WORK)/IndexerProg: $(OBJ)/sdk/indexer.o $(OBJ)/sdk/search.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/indexer.o $(OBJ)/sdk/search.o

$(WORK)/SearchProg: $(OBJ)/sdk/searchtask.o $(OBJ)/sdk/searchpanel.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/searchtask.o $(OBJ)/sdk/searchpanel.o

$(WORK)/locateProg: $(OBJ)/sdk/locate.o $(SDK_LIBC)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/locate.o

$(WORK)/%,e1f: $(WORK)/%Prog
	$(CROSS)strip -o $@ $<

RES_NAME  := FileIndex
RES_FILES :=
RES_EXTRA := $(WORK)/Indexer,e1f Resources.FileIndex.Indexer \
             $(WORK)/Search,e1f Resources.FileIndex.Search
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

MODULE_OBJS := $(OBJ)/FileIndexHdr.o $(OBJ)/module.o $(OBJ)/search.o $(OBJ)/resources.s.o

$(WORK)/FileIndex.elf: $(MODULE_OBJS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(MODULE_OBJS) \
	      $(LIBRARIES) $(LIBGCC)

$(WORK)/FileIndex: $(WORK)/FileIndex.elf | tools
	$(BIN)/modlink -o $@ $<

# The host test: the format, the search, the parse.
$(WORK)/hosttest: test/hosttest.c c/search h/fileindex
	@mkdir -p $(WORK)/hostinc
	cp h/fileindex $(WORK)/hostinc/fileindex.h
	cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/hostinc -o $@ \
	   test/hosttest.c -x c c/search

test: $(WORK)/hosttest
	$(WORK)/hosttest

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
