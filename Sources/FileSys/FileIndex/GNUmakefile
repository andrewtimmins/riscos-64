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

# Configure's Find index (its words for each page), shared with the
# desktop search's Settings group.
CONFIGURE := ../../SystemRes/DesktopBoot/Configure

$(OBJ)/sdkinc/%.h: h/%
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@

$(OBJ)/sdkinc/pagewords.h: $(CONFIGURE)/h/pagewords
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@

# KernelLib's h.alphabet, header only.
$(OBJ)/sdkinc/alphabet.h: $(KERNELLIB)/h/alphabet
	@mkdir -p $(OBJ)/sdkinc
	cp $< $@

SDK_HEADERS := $(OBJ)/sdkinc/alphabet.h $(OBJ)/sdkinc/fileindex.h $(OBJ)/sdkinc/searchpanel.h $(OBJ)/sdkinc/calc.h \
               $(OBJ)/sdkinc/recent.h $(OBJ)/sdkinc/pagewords.h $(OBJ)/sdkinc/searchwins.h

$(OBJ)/sdk/%.o: c/% $(SDK_HEADERS) $(SDK_LIBS)
	@mkdir -p $(OBJ)/sdk
	$(CC) $(SDK_CFLAGS) -I$(OBJ)/sdkinc -x c -c -o $@ $<

$(WORK)/IndexerProg: $(OBJ)/sdk/indexer.o $(OBJ)/sdk/search.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/indexer.o $(OBJ)/sdk/search.o

SEARCH_OBJS := $(OBJ)/sdk/searchtask.o $(OBJ)/sdk/searchpanel.o $(OBJ)/sdk/calc.o \
               $(OBJ)/sdk/recent.o $(OBJ)/sdk/preview.o $(OBJ)/sdk/emoji.o $(OBJ)/sdk/emojidata.o \
               $(OBJ)/sdk/cliphist.o

$(WORK)/SearchProg: $(SEARCH_OBJS) $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(SEARCH_OBJS) -lm

$(WORK)/locateProg: $(OBJ)/sdk/locate.o $(SDK_LIBS)
	$(CC) $(SDK_LDFLAGS) -o $@ $(OBJ)/sdk/locate.o

$(WORK)/%,e1f: $(WORK)/%Prog
	$(CROSS)strip -o $@ $<

# The emoji picker's pictures, Noto Color Emoji's (SIL Open Font Licence
# 1.1, the build machine's fonts-noto-color-emoji) drawn as sprites by
# mkemoji, with the licence beside them.
EMOJI_FONT := /usr/share/fonts/truetype/noto/NotoColorEmoji.ttf
EMOJI_COPYRIGHT := /usr/share/doc/fonts-noto-color-emoji/copyright

$(WORK)/Emoji,ff9: mkemoji $(EMOJI_FONT)
	@mkdir -p $(WORK)
	python3 mkemoji sprites $@

$(WORK)/EmojiLicence,fff: $(EMOJI_COPYRIGHT)
	@mkdir -p $(WORK)
	{ echo "The emoji picker's pictures are drawn from Noto Color Emoji,"; \
	  echo "Copyright 2013-2017 Google Inc., Arjen Nienhuis."; echo; \
	  sed -n '/This Font Software is licensed/,$$p' $< | sed 's/^ //; s/^\.$$//'; } > $@

RES_NAME  := FileIndex
RES_FILES :=
RES_EXTRA := $(WORK)/Indexer,e1f Resources.FileIndex.Indexer \
             $(WORK)/Search,e1f Resources.FileIndex.Search \
             $(WORK)/Emoji,ff9 Resources.FileIndex.Emoji \
             $(WORK)/EmojiLicence,fff Resources.FileIndex.EmojiLicence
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

$(WORK)/calctest: test/calctest.c c/calc h/calc
	@mkdir -p $(WORK)/hostinc
	cp h/calc $(WORK)/hostinc/calc.h
	cc -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/hostinc -o $@ \
	   test/calctest.c -x c c/calc -lm

test: $(WORK)/hosttest $(WORK)/calctest
	$(WORK)/hosttest
	$(WORK)/calctest

-include $(wildcard $(OBJ)/*.d $(OBJ)/sdk/*.d)

clean:
	rm -rf $(WORK)
