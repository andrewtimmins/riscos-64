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
# AI (Doc.Plans.AI): the module (ROM) and the programs of
# !Boot.Resources.!AI (the card).
#
#   gmake          work/AI, the module
#   gmake engine   work/AIEngine (ARMv8.0), work/AIEngine82 (ARMv8.2 with
#                  the dot product: the module starts it where the CPU has
#                  it), work/AIRun (runs a tool as the asking user),
#                  work/aibench (the speed and tool test, step 1)
#   gmake test     the JSON reader and the tool checks on this computer
#   gmake clean

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

TOOLS    := ../../../Tools
BIN      := $(TOOLS)/work/bin
KERNELLIB := ../../Lib/KernelLib
LLAMA    := ../../Lib/llama
WORK     := work
OBJ      := $(WORK)/o
SOURCES  := module tools text aijson
OBJECTS  := $(OBJ)/AIHdr.o $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES))) $(OBJ)/resources.s.o

CFLAGS   := $(PRIVILEGED_CFLAGS) -DAIJ_NO_FLOAT -I$(OBJ) -I$(WORK)/inc -I$(KERNELLIB)/$(WORK)/inc
LIBRARIES := $(KERNELLIB)/$(WORK)/libkernellib.a

# The programs are built on the tree's SDK (Tools/mk/sdk.mk: -B names it),
# not one a "gmake install" left in the toolchain, which a machine built
# from BUILDING.md does not have (and which was older than the tree's).
SDKCC    := $(CC) $(SDK_FLAGS)
SDKCXX   := $(CXX) $(SDK_FLAGS)
UCFLAGS  := -O2 -std=gnu11 -Wall -Wextra -I$(WORK)/inc
UCXXFLAGS := -O2 -std=gnu++17 -Wall -Wno-deprecated-declarations -Wno-unused-result \
             -I$(LLAMA)/upstream/include -I$(LLAMA)/upstream/ggml/include -I$(WORK)/inc

.PHONY: all engine headers libraries tools test clean sdkports FORCE

all: $(WORK)/AI

headers: | $(SDK_LIBS)
	@mkdir -p $(WORK)/inc
	@cp -p h/aijson $(WORK)/inc/aijson.h
	@cp -p h/aiswi $(WORK)/inc/aiswi.h
	@cp -p h/aimod $(WORK)/inc/aimod.h

libraries: $(LIBRARIES)

$(LIBRARIES): FORCE
	@$(MAKE) -s -C $(patsubst %/$(WORK)/,%,$(dir $@))

tools:
	@$(MAKE) -s -C $(TOOLS)

FORCE:

$(OBJ)/AIHdr.s $(OBJ)/AIHdr.h &: cmhg/AIHdr VersionNum | tools libraries
	@mkdir -p $(OBJ)
	$(BIN)/cmhg -I $(KERNELLIB)/$(WORK)/inc -o $(OBJ)/AIHdr.s -d $(OBJ)/AIHdr.h cmhg/AIHdr

$(OBJ)/AIHdr.o: $(OBJ)/AIHdr.s
	$(AS) -o $@ $<

$(OBJ)/%.o: c/% $(OBJ)/AIHdr.h h/aimod h/aiswi h/aijson | libraries headers
	$(CC) $(CFLAGS) -x c -c -o $@ $<

RES_NAME  := AI
RES_FILES := Messages System Route
RES_EXTRA :=
include $(TOOLS)/mk/resources.mk

$(WORK)/AI.elf: $(OBJECTS) $(TOOLS)/mk/module.ld $(LIBRARIES)
	$(LD) -pie --no-dynamic-linker -T $(TOOLS)/mk/module.ld -o $@ $(OBJECTS) $(LIBRARIES) $(LIBGCC)

$(WORK)/AI: $(WORK)/AI.elf | tools
	$(BIN)/modlink -o $@ $<

# --- the programs ---------------------------------------------------------------

engine: $(WORK)/AIEngine $(WORK)/AIEngine82 $(WORK)/AIRun $(WORK)/AIFetch $(WORK)/AIServe $(WORK)/aibench $(WORK)/aiask

# AIFetch's libraries, into the tree's SDK as the Filer puts zlib there.
sdkports: | $(SDK_LIBS)
	@$(MAKE) -s -C ../../Lib/zlib install
	@$(MAKE) -s -C ../../Lib/openssl install
	@$(MAKE) -s -C ../../Lib/curl install

$(WORK)/AIFetch: Engine/aifetch.c | headers sdkports
	$(SDKCC) $(UCFLAGS) -Wno-unused-result -o $@ $< -lcurl -lssl -lcrypto -lz

$(WORK)/AIServe: Engine/aiserve.c $(WORK)/u/aijson.o h/aiswi | headers
	$(SDKCC) $(UCFLAGS) -D_GNU_SOURCE -Wno-format-truncation -o $@ $< $(WORK)/u/aijson.o

$(WORK)/aiask: test/aiask.c h/aiswi | headers
	$(SDKCC) $(UCFLAGS) -Wno-unused-result -o $@ $<

$(LLAMA)/$(WORK)/v80/libllama.a $(LLAMA)/$(WORK)/v82/libllama.a: FORCE
	@$(MAKE) -s -C $(LLAMA) $(WORK)/$(notdir $(patsubst %/,%,$(dir $@)))/libllama.a

$(WORK)/u/aijson.o: c/aijson h/aijson | headers
	@mkdir -p $(WORK)/u
	$(SDKCC) $(UCFLAGS) -x c -c -o $@ $<

$(WORK)/AIEngine: Engine/aiengine.cxx $(WORK)/u/aijson.o $(LLAMA)/$(WORK)/v80/libllama.a h/aiswi | headers
	$(SDKCXX) $(UCXXFLAGS) -o $@ $< $(WORK)/u/aijson.o $(LLAMA)/$(WORK)/v80/libllama.a

$(WORK)/AIEngine82: Engine/aiengine.cxx $(WORK)/u/aijson.o $(LLAMA)/$(WORK)/v82/libllama.a h/aiswi | headers
	$(SDKCXX) $(UCXXFLAGS) -o $@ $< $(WORK)/u/aijson.o $(LLAMA)/$(WORK)/v82/libllama.a

# The desktop tools (Engine.aidesk) press keys and click as the keyboard
# and mouse do, with RemoteDebug's c.keypress (one copy of that, shared).
KEYPRESS := ../../Programmer/RemoteDebug
$(WORK)/inc/keypress.h: $(KEYPRESS)/h/keypress | headers
	@cp -p $< $@

# AITool on its own, its output on the screen: for trying a tool by hand
# (the AI module runs tools through AIRun, which has the same code).
$(WORK)/AITool: Engine/aitool.c Engine/aidesk.c $(KEYPRESS)/c/keypress $(WORK)/inc/keypress.h | headers
	$(SDKCC) $(UCFLAGS) -Wno-format-truncation -o $@ Engine/aitool.c Engine/aidesk.c -x c $(KEYPRESS)/c/keypress

$(WORK)/AIRun: Engine/airun.c Engine/aitool.c Engine/aidesk.c $(KEYPRESS)/c/keypress $(WORK)/inc/keypress.h h/aiswi | headers
	$(SDKCC) $(UCFLAGS) -Wno-format-truncation -DAITOOL_IN_AIRUN -o $@ Engine/airun.c Engine/aitool.c Engine/aidesk.c -x c $(KEYPRESS)/c/keypress

$(WORK)/aibench: Engine/aibench.cxx $(WORK)/u/aijson.o $(LLAMA)/$(WORK)/v82/libllama.a | headers
	$(SDKCXX) $(UCXXFLAGS) -o $@ $< $(WORK)/u/aijson.o $(LLAMA)/$(WORK)/v82/libllama.a

test: | headers
	@mkdir -p $(WORK)/host
	cc -O1 -g -Wall -Wextra -I$(WORK)/inc -o $(WORK)/host/t_json test/t_json.c -x c c/aijson
	$(WORK)/host/t_json

-include $(wildcard $(OBJ)/*.d)

clean:
	rm -rf $(WORK)
