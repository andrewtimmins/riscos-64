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
# llama.cpp and ggml (MIT, upstream/LICENSE) for AIEngine (Doc.Plans.AI 3):
# the CPU backend only, static, on the SDK's C and C++ (Sources.Lib.CLib).
#
#   gmake          work/v80/libllama.a     ARMv8.0 with NEON: every board
#                  work/v82/libllama.a     ARMv8.2 with dot product and
#                                          FP16 (Cortex-A76: the Pi 5)
#   gmake clean
#
# ggml's worker threads are OS_Thread and its locks OS_Futex
# (riscos64/ggml-threads.h, forced into ggml-cpu.c); nothing else in the
# library makes a thread on the paths AIEngine uses.

include ../../../Tools/mk/aarch64.mk
include ../../../Tools/mk/sdk.mk

WORK     := work
U        := upstream
VARIANTS := v80 v82
ARCH_v80 := -march=armv8-a
ARCH_v82 := -march=armv8.2-a+dotprod+fp16

BASE_C   := $(U)/ggml/src/ggml.c $(U)/ggml/src/ggml-alloc.c $(U)/ggml/src/ggml-quants.c
BASE_CXX := $(addprefix $(U)/ggml/src/,ggml.cpp ggml-backend.cpp ggml-backend-meta.cpp ggml-opt.cpp \
            ggml-threading.cpp gguf.cpp ggml-backend-reg.cpp ggml-backend-dl.cpp)
CPU_C    := $(U)/ggml/src/ggml-cpu/ggml-cpu.c $(U)/ggml/src/ggml-cpu/quants.c $(U)/ggml/src/ggml-cpu/arch/arm/quants.c
CPU_CXX  := $(addprefix $(U)/ggml/src/ggml-cpu/,ggml-cpu.cpp repack.cpp hbm.cpp traits.cpp binary-ops.cpp \
            unary-ops.cpp vec.cpp ops.cpp llamafile/sgemm.cpp arch/arm/repack.cpp tiled/tiled.cpp \
            tiled/tiled-kernel.cpp)
LLAMA_CXX := $(filter-out $(U)/src/llama-quant.cpp,$(wildcard $(U)/src/*.cpp)) $(wildcard $(U)/src/models/*.cpp)

DEFS     := $(SDK_FLAGS) -D_GNU_SOURCE -D__riscos64__ -D_XOPEN_SOURCE=600 -DNDEBUG \
            -DGGML_SCHED_MAX_COPIES=4 -DGGML_USE_CPU -DGGML_USE_CPU_REPACK -DGGML_USE_LLAMAFILE
INC      := -Iriscos64 -I$(U)/ggml/include -I$(U)/ggml/src -I$(U)/ggml/src/ggml-cpu -I$(U)/include -I$(U)/src
WARN     := -w
CFLAGS_L   = $(DEFS) $(INC) -O3 -std=gnu11 $(WARN)
CXXFLAGS_L = $(DEFS) $(INC) -O3 -std=gnu++17 $(WARN)

.PHONY: all clean

all: $(foreach v,$(VARIANTS),$(WORK)/$(v)/libllama.a)

clean:
	rm -rf $(WORK)

# One rule set per variant: the CPU backend's files take the variant's
# -march; ggml's base and llama's own take ARMv8.0 in both.
define variant
$(1)_OBJ := $$(patsubst $(U)/%.c,$(WORK)/$(1)/%.c.o,$$(BASE_C) $$(CPU_C)) \
            $$(patsubst $(U)/%.cpp,$(WORK)/$(1)/%.cpp.o,$$(BASE_CXX) $$(CPU_CXX) $$(LLAMA_CXX))

$(WORK)/$(1)/ggml/src/ggml-cpu/%.c.o: $(U)/ggml/src/ggml-cpu/%.c riscos64/ggml-threads.h | $$(SDK_LIBS)
	@mkdir -p $$(dir $$@)
	$$(CC) $$(CFLAGS_L) $$(ARCH_$(1)) -include ggml-threads.h -c -o $$@ $$<

$(WORK)/$(1)/ggml/src/ggml-cpu/%.cpp.o: $(U)/ggml/src/ggml-cpu/%.cpp | $$(SDK_LIBS)
	@mkdir -p $$(dir $$@)
	$$(CXX) $$(CXXFLAGS_L) $$(ARCH_$(1)) -c -o $$@ $$<

$(WORK)/$(1)/%.c.o: $(U)/%.c | $$(SDK_LIBS)
	@mkdir -p $$(dir $$@)
	$$(CC) $$(CFLAGS_L) $$(ARCH_v80) -c -o $$@ $$<

$(WORK)/$(1)/%.cpp.o: $(U)/%.cpp | $$(SDK_LIBS)
	@mkdir -p $$(dir $$@)
	$$(CXX) $$(CXXFLAGS_L) $$(ARCH_v80) -c -o $$@ $$<

$(WORK)/$(1)/libllama.a: $$($(1)_OBJ)
	rm -f $$@
	$$(AR) rcs $$@ $$^
endef

$(foreach v,$(VARIANTS),$(eval $(call variant,$(v))))
