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
# Translator: 32-bit ARM programs run as tasks.  A module, built as any
# module is, carrying the 32-bit SharedCLibrary and its test programs
# (test.ReadMe says where each came from).
#
#   gmake          build work/Translator
#   gmake clean

include ../../../Tools/mk/aarch64.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB     := ../../Lib/KernelLib
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module arm vfp vfpswi fpa jitgen jit ahead bridge alphabet heapman heap area mod32 mod26 host sound fsthunk loader selftest
OBJECTS  := $(OBJ)/TranslatorHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) \
            $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -I$(WORK)/inc -I$(OBJ) -I$(KERNELLIB)/$(WORK)/inc

LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

.PHONY: all headers libraries tools clean FORCE
.SECONDARY:

all: $(WORK)/Translator

headers:
	$(call link_headers,$(WORK)/inc)

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

RES_NAME  := Translator
RES_FILES :=
RES_EXTRA := test/CLib,ffa Resources.Translator.Modules.32bit.CLib \
             test/BASIC,ffa Resources.Translator.Modules.32bit.BASIC \
             test/CLib26,ffa Resources.Translator.Modules.26bit.CLib \
             test/BASIC64,ffa Resources.Translator.Modules.32bit.BASIC64 \
             test/Toolbox/FPEmulator,ffa Resources.Translator.Modules.32bit.FPEmulator \
             Resources/UK/FPEmulator/Messages Resources.FPEmulator.Messages \
             test/Toolbox/FilterMgr,ffa Resources.Translator.Modules.32bit.FilterMgr \
             test/Toolbox/Picker,ffa Resources.Translator.Modules.32bit.Picker \
             test/Toolbox/Toolbox,ffa Resources.Translator.Modules.32bit.Toolbox \
             test/Toolbox/Window,ffa Resources.Translator.Modules.32bit.Window \
             test/Toolbox/Menu,ffa Resources.Translator.Modules.32bit.Menu \
             test/Toolbox/Iconbar,ffa Resources.Translator.Modules.32bit.Iconbar \
             test/Toolbox/ColourDbox,ffa Resources.Translator.Modules.32bit.ColourDbox \
             test/Toolbox/ColourMenu,ffa Resources.Translator.Modules.32bit.ColourMenu \
             test/Toolbox/DCS_Quit,ffa Resources.Translator.Modules.32bit.DCS_Quit \
             test/Toolbox/FileInfo,ffa Resources.Translator.Modules.32bit.FileInfo \
             test/Toolbox/FontDbox,ffa Resources.Translator.Modules.32bit.FontDbox \
             test/Toolbox/FontMenu,ffa Resources.Translator.Modules.32bit.FontMenu \
             test/Toolbox/PrintDbox,ffa Resources.Translator.Modules.32bit.PrintDbox \
             test/Toolbox/ProgInfo,ffa Resources.Translator.Modules.32bit.ProgInfo \
             test/Toolbox/SaveAs,ffa Resources.Translator.Modules.32bit.SaveAs \
             test/Toolbox/Scale,ffa Resources.Translator.Modules.32bit.Scale \
             test/Toolbox/TextGadget,ffa Resources.Translator.Modules.32bit.TextGadget \
             test/Toolbox/ToolAction,ffa Resources.Translator.Modules.32bit.ToolAction \
             Resources/UK/BASIC/Messages Resources.BASIC.Messages \
             test/BASICVFPData,ffd Resources.BASIC.VFPData \
             test/BASIC/Test,ffb Resources.Translator.Test.BASICTest \
             test/BASIC/WimpTest,ffb Resources.Translator.Test.BASICWimp \
             test/BASIC/QuitTask,ffb Resources.Translator.Test.QuitTask \
             test/BASIC/Loop,ffb Resources.Translator.Test.BASICLoop \
             Resources/UK/CLib/Messages Resources.CLib.Messages \
             Resources/UK/RISC_OSLib/Messages Resources.RISC_OSLib.Messages \
             test/ARMTest,ff8 Resources.Translator.Test.ARMTest \
             test/VFPTest,ff8 Resources.Translator.Test.VFPTest \
             test/FPATest,ffd Resources.Translator.Test.FPATest \
             test/HelloC,ff8 Resources.Translator.Test.HelloC \
             test/WimpTest,ff8 Resources.Translator.Test.WimpTest \
             test/EnvTest,ff8 Resources.Translator.Test.EnvTest \
             test/Hello26,ff8 Resources.Translator.Test.Hello26 \
             test/Spin,ff8 Resources.Translator.Test.Spin \
             test/SpinLock,ff8 Resources.Translator.Test.SpinLock \
             test/SpinMod,ffa Resources.Translator.Test.SpinMod \
             test/WimpSpin,ff8 Resources.Translator.Test.WimpSpin \
             test/BASIC/Loop,ffb Resources.Translator.Test.Loop \
             test/Edit/!Boot,feb Resources.Translator.Test.!Edit.!Boot \
             test/Edit/!Help Resources.Translator.Test.!Edit.!Help \
             test/Edit/!Run,feb Resources.Translator.Test.!Edit.!Run \
             test/Edit/!RunImage,ff8 Resources.Translator.Test.!Edit.!RunImage \
             test/Edit/!Sprites,ff9 Resources.Translator.Test.!Edit.!Sprites \
             test/Edit/!Sprites22,ff9 Resources.Translator.Test.!Edit.!Sprites22 \
             test/Edit/Messages Resources.Translator.Test.!Edit.Messages \
             test/Edit/Templates,fec Resources.Translator.Test.!Edit.Templates
include $(TOOLS)/mk/resources.mk

$(OBJ)/TranslatorHdr.s $(OBJ)/TranslatorHdr.h &: cmhg/TranslatorHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/TranslatorHdr.s -d $(OBJ)/TranslatorHdr.h \
	  cmhg/TranslatorHdr

$(OBJ)/TranslatorHdr.o: $(OBJ)/TranslatorHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/TranslatorHdr.h | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

$(WORK)/Translator.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) \
	      $(LIBGCC)

$(WORK)/Translator: $(WORK)/Translator.elf | tools
	$(BIN)/modlink -o $@ $<

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
