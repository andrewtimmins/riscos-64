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
# FontManager, RISC OS's outline fonts: a module, built as any module is
# (cmhg, the C library, GNU ld with Tools.mk.module/ld, then modlink).
#
#   gmake          build work/FontManager
#   gmake clean

include ../../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := font cache outlines raster encoding paint blend listfonts fontpath scan fields bitmap
OBJECTS  := $(OBJ)/FontHdr.o $(OBJ)/resources.s.o \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))

CFLAGS   := $(PRIVILEGED_CFLAGS) -I. -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/FontManager

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/FontHdr.s $(OBJ)/FontHdr.h &: cmhg/FontHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/FontHdr.s -d $(OBJ)/FontHdr.h cmhg/FontHdr

$(OBJ)/FontHdr.o: $(OBJ)/FontHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/FontHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := Fonts
RES_FILES :=
RES_EXTRA := Resources/UK/Fonts/Base0 Resources.Fonts.Base0 \
             Resources/UK/Fonts/Latin1 Resources.Fonts.Latin1 \
             Resources/UK/Fonts/Messages1 Resources.Fonts.Messages1 \
             Resources/UK/Fonts/Homerton/Medium/IntMetric0,ff6 Resources.Fonts.Homerton.Medium.IntMetric0 \
             Resources/UK/Fonts/Homerton/Medium/Outlines0,ff6 Resources.Fonts.Homerton.Medium.Outlines0 \
             Resources/UK/Fonts/Homerton/Medium/Oblique/IntMetric0,ff6 Resources.Fonts.Homerton.Medium.Oblique.IntMetric0 \
             Resources/UK/Fonts/Homerton/Medium/Oblique/Outlines0 Resources.Fonts.Homerton.Medium.Oblique.Outlines0 \
             Resources/UK/Fonts/Homerton/Bold/IntMetric0,ff6 Resources.Fonts.Homerton.Bold.IntMetric0 \
             Resources/UK/Fonts/Homerton/Bold/Outlines0,ff6 Resources.Fonts.Homerton.Bold.Outlines0 \
             Resources/UK/Fonts/Homerton/Bold/Oblique/IntMetric0,ff6 Resources.Fonts.Homerton.Bold.Oblique.IntMetric0 \
             Resources/UK/Fonts/Homerton/Bold/Oblique/Outlines0 Resources.Fonts.Homerton.Bold.Oblique.Outlines0 \
             Resources/UK/Fonts/Corpus/Medium/IntMetric0,ff6 Resources.Fonts.Corpus.Medium.IntMetric0 \
             Resources/UK/Fonts/Corpus/Medium/Outlines0,ff6 Resources.Fonts.Corpus.Medium.Outlines0 \
             Resources/UK/Fonts/Corpus/Medium/Oblique/IntMetric0,ff6 Resources.Fonts.Corpus.Medium.Oblique.IntMetric0 \
             Resources/UK/Fonts/Corpus/Medium/Oblique/Outlines0 Resources.Fonts.Corpus.Medium.Oblique.Outlines0 \
             Resources/UK/Fonts/Corpus/Bold/IntMetric0,ff6 Resources.Fonts.Corpus.Bold.IntMetric0 \
             Resources/UK/Fonts/Corpus/Bold/Outlines0,ff6 Resources.Fonts.Corpus.Bold.Outlines0 \
             Resources/UK/Fonts/Corpus/Bold/Oblique/IntMetric0,ff6 Resources.Fonts.Corpus.Bold.Oblique.IntMetric0 \
             Resources/UK/Fonts/Corpus/Bold/Oblique/Outlines0 Resources.Fonts.Corpus.Bold.Oblique.Outlines0 \
             Resources/UK/Fonts/Encodings/Cyrillic Resources.Fonts.Encodings.Cyrillic \
             Resources/UK/Fonts/Encodings/Greek Resources.Fonts.Encodings.Greek \
             Resources/UK/Fonts/Encodings/Hebrew Resources.Fonts.Encodings.Hebrew \
             Resources/UK/Fonts/Encodings/Latin1 Resources.Fonts.Encodings.Latin1 \
             Resources/UK/Fonts/Encodings/Latin10 Resources.Fonts.Encodings.Latin10 \
             Resources/UK/Fonts/Encodings/Latin2 Resources.Fonts.Encodings.Latin2 \
             Resources/UK/Fonts/Encodings/Latin3 Resources.Fonts.Encodings.Latin3 \
             Resources/UK/Fonts/Encodings/Latin4 Resources.Fonts.Encodings.Latin4 \
             Resources/UK/Fonts/Encodings/Latin5 Resources.Fonts.Encodings.Latin5 \
             Resources/UK/Fonts/Encodings/Latin6 Resources.Fonts.Encodings.Latin6 \
             Resources/UK/Fonts/Encodings/Latin7 Resources.Fonts.Encodings.Latin7 \
             Resources/UK/Fonts/Encodings/Latin8 Resources.Fonts.Encodings.Latin8 \
             Resources/UK/Fonts/Encodings/Latin9 Resources.Fonts.Encodings.Latin9 \
             Resources/UK/Fonts/Encodings/UTF8Full Resources.Fonts.Encodings.UTF8Full \
             Resources/UK/Fonts/Encodings/Welsh Resources.Fonts.Encodings.Welsh \
             Resources/UK/Fonts/Encodings/_Base0 Resources.Fonts.Encodings.Base0 \
             Resources/UK/Fonts/Encodings/_Default Resources.Fonts.Encodings.Default \
             Resources/UK/Fonts/Sidney/Encoding Resources.Fonts.Sidney.Encoding \
             Resources/UK/Fonts/Sidney/IntMetrics,ff6 Resources.Fonts.Sidney.IntMetrics \
             Resources/UK/Fonts/Sidney/Outlines,ff6 Resources.Fonts.Sidney.Outlines \
             Resources/UK/Fonts/Selwyn/Encoding Resources.Fonts.Selwyn.Encoding \
             Resources/UK/Fonts/Selwyn/IntMetrics,ff6 Resources.Fonts.Selwyn.IntMetrics \
             Resources/UK/Fonts/Selwyn/Outlines,ff6 Resources.Fonts.Selwyn.Outlines \
             Resources/UK/Fonts/Trinity/Medium/IntMetric0,ff6 Resources.Fonts.Trinity.Medium.IntMetric0 \
             Resources/UK/Fonts/Trinity/Medium/Outlines0,ff6 Resources.Fonts.Trinity.Medium.Outlines0 \
             Resources/UK/Fonts/Trinity/Medium/Italic/IntMetric0,ff6 Resources.Fonts.Trinity.Medium.Italic.IntMetric0 \
             Resources/UK/Fonts/Trinity/Medium/Italic/Outlines0,ff6 Resources.Fonts.Trinity.Medium.Italic.Outlines0 \
             Resources/UK/Fonts/Trinity/Bold/IntMetric0,ff6 Resources.Fonts.Trinity.Bold.IntMetric0 \
             Resources/UK/Fonts/Trinity/Bold/Outlines0,ff6 Resources.Fonts.Trinity.Bold.Outlines0 \
             Resources/UK/Fonts/Trinity/Bold/Italic/IntMetric0,ff6 Resources.Fonts.Trinity.Bold.Italic.IntMetric0 \
             Resources/UK/Fonts/Trinity/Bold/Italic/Outlines0,ff6 Resources.Fonts.Trinity.Bold.Italic.Outlines0
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/FontManager.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/FontManager: $(WORK)/FontManager.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
