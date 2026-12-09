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
#   gmake test     the host test of the rasteriser (test/GNUmakefile)
#   gmake clean

include ../../../../../Tools/mk/aarch64.mk

TOOLS    := ../../../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := font context cache outlines raster encoding paint blend blendv painttest listfonts fontpath \
            scan fields bitmap faces sfnt cff type1 woff inflate png colour
# Brotli's decoder (MIT, upstream/brotli, unchanged), for WOFF2 (c.woff).
BROTLI   := $(addprefix upstream/brotli/c/common/,constants context dictionary platform \
              shared_dictionary transform) \
            $(addprefix upstream/brotli/c/dec/,bit_reader decode huffman state)
UOBJECTS := $(addprefix $(OBJ)/u_,$(addsuffix .o,$(notdir $(BROTLI))))
OBJECTS  := $(OBJ)/FontHdr.o $(OBJ)/resources.s.o \
            $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(UOBJECTS)

CFLAGS   := $(PRIVILEGED_CFLAGS) -I. -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc \
            -Iupstream/brotli/include
# Upstream's: unchanged sources, their own warnings not ours to fix.
UCFLAGS  := $(filter-out -Werror -Wall -Wextra -Wshadow -Wstrict-prototypes -std=c11,$(PRIVILEGED_CFLAGS)) \
            -std=gnu11 -w -DBROTLI_BUILD_PORTABLE -Icompat -I$(KERNELLIB)/$(WORK)/inc -Iupstream/brotli/include

# The NEON rows (c.blendv), called only inside an OS_SIMD claim
# (Doc.Plans.KernelSIMD, 4); everything else stays -mgeneral-regs-only.
$(OBJ)/blendv.o: CFLAGS := $(SIMD_CFLAGS) -I. -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc

# Each library is made by its own makefile, every time; the module is
# relinked when one of them has changed.
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools test clean FORCE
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

define brotli_rule
$(OBJ)/u_$(notdir $(1)).o: $(1).c | libraries headers
	@mkdir -p $(OBJ)
	$(CC) $(UCFLAGS) -c -o $$@ $$<
endef
$(foreach f,$(BROTLI),$(eval $(call brotli_rule,$(f))))

RES_NAME  := Fonts
RES_FILES :=
RES_EXTRA := Resources/UK/Fonts/Base0 Resources.Fonts.Base0 \
             Resources/UK/Fonts/Latin1 Resources.Fonts.Latin1 \
             Resources/UK/Fonts/Messages1 Fonts.Messages1 \
             Resources/UK/Fonts/Homerton/Medium/IntMetric0,ff6 Fonts.Homerton.Medium.IntMetric0 \
             Resources/UK/Fonts/Homerton/Medium/Outlines0,ff6 Fonts.Homerton.Medium.Outlines0 \
             Resources/UK/Fonts/Homerton/Medium/Oblique/IntMetric0,ff6 Fonts.Homerton.Medium.Oblique.IntMetric0 \
             Resources/UK/Fonts/Homerton/Medium/Oblique/Outlines0 Fonts.Homerton.Medium.Oblique.Outlines0 \
             Resources/UK/Fonts/Homerton/Bold/IntMetric0,ff6 Fonts.Homerton.Bold.IntMetric0 \
             Resources/UK/Fonts/Homerton/Bold/Outlines0,ff6 Fonts.Homerton.Bold.Outlines0 \
             Resources/UK/Fonts/Homerton/Bold/Oblique/IntMetric0,ff6 Fonts.Homerton.Bold.Oblique.IntMetric0 \
             Resources/UK/Fonts/Homerton/Bold/Oblique/Outlines0 Fonts.Homerton.Bold.Oblique.Outlines0 \
             Resources/UK/Fonts/Corpus/Medium/IntMetric0,ff6 Fonts.Corpus.Medium.IntMetric0 \
             Resources/UK/Fonts/Corpus/Medium/Outlines0,ff6 Fonts.Corpus.Medium.Outlines0 \
             Resources/UK/Fonts/Corpus/Medium/Oblique/IntMetric0,ff6 Fonts.Corpus.Medium.Oblique.IntMetric0 \
             Resources/UK/Fonts/Corpus/Medium/Oblique/Outlines0 Fonts.Corpus.Medium.Oblique.Outlines0 \
             Resources/UK/Fonts/Corpus/Bold/IntMetric0,ff6 Fonts.Corpus.Bold.IntMetric0 \
             Resources/UK/Fonts/Corpus/Bold/Outlines0,ff6 Fonts.Corpus.Bold.Outlines0 \
             Resources/UK/Fonts/Corpus/Bold/Oblique/IntMetric0,ff6 Fonts.Corpus.Bold.Oblique.IntMetric0 \
             Resources/UK/Fonts/Corpus/Bold/Oblique/Outlines0 Fonts.Corpus.Bold.Oblique.Outlines0 \
             Resources/UK/Fonts/Encodings/Cyrillic Fonts.Encodings.Cyrillic \
             Resources/UK/Fonts/Encodings/Greek Fonts.Encodings.Greek \
             Resources/UK/Fonts/Encodings/Hebrew Fonts.Encodings.Hebrew \
             Resources/UK/Fonts/Encodings/Latin1 Fonts.Encodings.Latin1 \
             Resources/UK/Fonts/Encodings/Latin10 Fonts.Encodings.Latin10 \
             Resources/UK/Fonts/Encodings/Latin2 Fonts.Encodings.Latin2 \
             Resources/UK/Fonts/Encodings/Latin3 Fonts.Encodings.Latin3 \
             Resources/UK/Fonts/Encodings/Latin4 Fonts.Encodings.Latin4 \
             Resources/UK/Fonts/Encodings/Latin5 Fonts.Encodings.Latin5 \
             Resources/UK/Fonts/Encodings/Latin6 Fonts.Encodings.Latin6 \
             Resources/UK/Fonts/Encodings/Latin7 Fonts.Encodings.Latin7 \
             Resources/UK/Fonts/Encodings/Latin8 Fonts.Encodings.Latin8 \
             Resources/UK/Fonts/Encodings/Latin9 Fonts.Encodings.Latin9 \
             Resources/UK/Fonts/Encodings/UTF8Full Fonts.Encodings.UTF8Full \
             Resources/UK/Fonts/Encodings/Welsh Fonts.Encodings.Welsh \
             Resources/UK/Fonts/Encodings/_Base0 Fonts.Encodings.Base0 \
             Resources/UK/Fonts/Encodings/_Default Fonts.Encodings.Default \
             Resources/UK/Fonts/Sidney/Encoding Fonts.Sidney.Encoding \
             Resources/UK/Fonts/Sidney/IntMetrics,ff6 Fonts.Sidney.IntMetrics \
             Resources/UK/Fonts/Sidney/Outlines,ff6 Fonts.Sidney.Outlines \
             Resources/UK/Fonts/Selwyn/Encoding Fonts.Selwyn.Encoding \
             Resources/UK/Fonts/Selwyn/IntMetrics,ff6 Fonts.Selwyn.IntMetrics \
             Resources/UK/Fonts/Selwyn/Outlines,ff6 Fonts.Selwyn.Outlines \
             Resources/UK/Fonts/Trinity/Medium/IntMetric0,ff6 Fonts.Trinity.Medium.IntMetric0 \
             Resources/UK/Fonts/Trinity/Medium/Outlines0,ff6 Fonts.Trinity.Medium.Outlines0 \
             Resources/UK/Fonts/Trinity/Medium/Italic/IntMetric0,ff6 Fonts.Trinity.Medium.Italic.IntMetric0 \
             Resources/UK/Fonts/Trinity/Medium/Italic/Outlines0,ff6 Fonts.Trinity.Medium.Italic.Outlines0 \
             Resources/UK/Fonts/Trinity/Bold/IntMetric0,ff6 Fonts.Trinity.Bold.IntMetric0 \
             Resources/UK/Fonts/Trinity/Bold/Outlines0,ff6 Fonts.Trinity.Bold.Outlines0 \
             Resources/UK/Fonts/Trinity/Bold/Italic/IntMetric0,ff6 Fonts.Trinity.Bold.Italic.IntMetric0 \
             Resources/UK/Fonts/Trinity/Bold/Italic/Outlines0,ff6 Fonts.Trinity.Bold.Italic.Outlines0
include $(TOOLS)/mk/resources.mk

all: $(RES_SOURCES)

$(WORK)/FontManager.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/FontManager: $(WORK)/FontManager.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

test:
	@$(MAKE) -s -C test

clean:
	rm -rf $(WORK)
	@$(MAKE) -s -C test clean
