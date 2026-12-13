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
# OpenH264 2.7.0 (upstream/, Cisco's release, BSD-2-Clause:
# upstream/LICENSE), built for the software H.264 engines (Doc.Plans.
# VideoEngines 4): three archives for modules,
#
#   work/libopenh264common.a   the parts both sides share (codec/common)
#   work/libopenh264dec.a      the decoder (codec/decoder)
#   work/libopenh264enc.a      the encoder and its pre-processing
#                              (codec/encoder, codec/processing)
#
# compiled as C++ without exceptions or RTTI, with the SIMD registers
# (SIMD_CFLAGS, Tools.mk aarch64.mk) and upstream's AArch64 NEON
# assembler: a module calls OpenH264 only inside a claim of the SIMD unit
# (KernelLib h.simd), from a thread of its own.  riscos64/ is ours: the
# few POSIX headers upstream includes (riscos64/inc), its thread layer on
# KernelLib's threads (riscos64/WelsThreadLib.c, in place of upstream's
# common/src/WelsThreadLib.cpp) and the C++ run-time a module lacks
# (riscos64/cxxrt.c: operator new and delete over malloc).
#
#   gmake          the three archives
#   gmake host     the same for the host (no assembler), for host tests:
#                  work-host/
#   gmake clean
#
# upstream/ is the release's codec/ directory less its console programs,
# its build files and the assembler for other machines (x86, 32-bit Arm,
# MIPS, LoongArch); nothing in it is changed.

include ../../../Tools/mk/aarch64.mk

KERNELLIB := ../KernelLib
WORK      := work
UP        := upstream/codec

# CXX: Tools/mk/aarch64.mk's, the same toolchain as CC.

# Each part's own headers only: the decoder's and the encoder's have files
# of the same names (picture.h, parameter_sets.h and others).
INC_COMMON := -I$(UP)/api -I$(UP)/api/wels -I$(UP)/common/inc -I$(UP)/common/arm64
INC_DEC    := $(INC_COMMON) -I$(UP)/decoder/core/inc -I$(UP)/decoder/plus/inc
INC_PROC   := $(INC_COMMON) -I$(UP)/processing/interface -I$(UP)/processing/src/common \
              $(addprefix -I,$(wildcard $(UP)/processing/src/*))
INC_ENC    := $(INC_PROC) -I$(UP)/encoder/core/inc -I$(UP)/encoder/plus/inc

# Upstream's code as it is: the SIMD flags less the tree's own warnings
# (-Werror and the rest are for our code) and less -fno-builtin, which is
# only for the library that implements memcpy itself.
BASE      := $(filter-out -std=c11 -Werror -Wshadow -Wstrict-prototypes -Wall -Wextra \
               -fno-builtin -fno-tree-loop-distribute-patterns,$(SIMD_CFLAGS))
DEFINES   := -DHAVE_NEON_AARCH64 -DRISCOS64
CXXFLAGS  = $(BASE) -std=gnu++11 -fno-exceptions -fno-rtti -fno-threadsafe-statics \
             -fno-use-cxa-atexit -fno-math-errno -w $(DEFINES) \
             -Iriscos64/inc -I$(KERNELLIB)/$(WORK)/inc -include riscos64/inc/riscos64h264.h $(INC)
ASFLAGS   = $(BASE) $(DEFINES) -I$(UP)/common/arm64 $(INC)
OURFLAGS  := $(SIMD_CFLAGS) -Iriscos64/inc -I$(KERNELLIB)/$(WORK)/inc $(INC_COMMON)

COMMON_CPP := $(filter-out WelsThreadLib.cpp,$(notdir $(wildcard $(UP)/common/src/*.cpp)))
DEC_CPP    := $(notdir $(wildcard $(UP)/decoder/core/src/*.cpp)) welsDecoderExt.cpp
ENC_CPP    := $(notdir $(wildcard $(UP)/encoder/core/src/*.cpp)) welsEncoderExt.cpp
PROC_CPP   := $(patsubst $(UP)/processing/src/%,%,$(wildcard $(UP)/processing/src/*/*.cpp))
COMMON_S   := $(filter-out arm_arch64_common_macro.S,$(notdir $(wildcard $(UP)/common/arm64/*.S)))
DEC_S      := $(notdir $(wildcard $(UP)/decoder/core/arm64/*.S))
ENC_S      := $(notdir $(wildcard $(UP)/encoder/core/arm64/*.S))
PROC_S     := $(notdir $(wildcard $(UP)/processing/src/arm64/*.S))

.PHONY: all host clean libraries FORCE
.SECONDARY:

all: $(WORK)/libopenh264common.a $(WORK)/libopenh264dec.a $(WORK)/libopenh264enc.a

libraries:
	@$(MAKE) -s -C $(KERNELLIB)

ifneq ($(HOSTBUILD),1)

COMMON_O := $(addprefix $(WORK)/common/,$(COMMON_CPP:.cpp=.o) $(COMMON_S:.S=.o)) \
            $(WORK)/common/WelsThreadLib.o $(WORK)/common/cxxrt.o
DEC_O    := $(addprefix $(WORK)/dec/,$(DEC_CPP:.cpp=.o) $(DEC_S:.S=.o))
ENC_O    := $(addprefix $(WORK)/enc/,$(ENC_CPP:.cpp=.o) $(ENC_S:.S=.o)) \
            $(addprefix $(WORK)/proc/,$(notdir $(PROC_CPP:.cpp=.o)) $(PROC_S:.S=.o))

$(WORK)/common/%: INC = $(INC_COMMON)
$(WORK)/dec/%: INC = $(INC_DEC)
$(WORK)/enc/%: INC = $(INC_ENC)
$(WORK)/proc/%: INC = $(INC_PROC)

$(WORK)/common/%.o: $(UP)/common/src/%.cpp | libraries
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<
$(WORK)/common/%.o: $(UP)/common/arm64/%.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<
$(WORK)/common/WelsThreadLib.o: riscos64/WelsThreadLib.c | libraries
	@mkdir -p $(dir $@)
	$(CC) $(OURFLAGS) -x c -c -o $@ $<
$(WORK)/common/cxxrt.o: riscos64/cxxrt.c | libraries
	@mkdir -p $(dir $@)
	$(CC) $(OURFLAGS) -x c -c -o $@ $<

$(WORK)/dec/%.o: $(UP)/decoder/core/src/%.cpp | libraries
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<
$(WORK)/dec/welsDecoderExt.o: $(UP)/decoder/plus/src/welsDecoderExt.cpp | libraries
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<
$(WORK)/dec/%.o: $(UP)/decoder/core/arm64/%.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

$(WORK)/enc/%.o: $(UP)/encoder/core/src/%.cpp | libraries
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<
$(WORK)/enc/welsEncoderExt.o: $(UP)/encoder/plus/src/welsEncoderExt.cpp | libraries
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<
$(WORK)/enc/%.o: $(UP)/encoder/core/arm64/%.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

define PROC_RULE
$(WORK)/proc/$(notdir $(1:.cpp=.o)): $(UP)/processing/src/$(1) | libraries
	@mkdir -p $$(dir $$@)
	$$(CXX) $$(CXXFLAGS) -c -o $$@ $$<
endef
$(foreach f,$(PROC_CPP),$(eval $(call PROC_RULE,$(f))))
$(WORK)/proc/%.o: $(UP)/processing/src/arm64/%.S
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c -o $@ $<

$(WORK)/libopenh264common.a: $(COMMON_O)
	rm -f $@
	$(AR) rcs $@ $^
$(WORK)/libopenh264dec.a: $(DEC_O)
	rm -f $@
	$(AR) rcs $@ $^
$(WORK)/libopenh264enc.a: $(ENC_O)
	rm -f $@
	$(AR) rcs $@ $^

-include $(wildcard $(WORK)/*/*.d)

endif

# The host's: upstream's own C++ code as it is, its thread layer on
# pthreads, no assembler; for the engines' host tests.
host:
	@$(MAKE) -s HOSTBUILD=1 host-libs

HOSTWORK := work-host
HOSTCXX  = g++ -O2 -g -std=gnu++11 -fno-exceptions -fno-rtti -w $(INC) -fPIC
HOST_COMMON := $(addprefix $(HOSTWORK)/common/,$(COMMON_CPP:.cpp=.o) WelsThreadLib.o)
HOST_DEC    := $(addprefix $(HOSTWORK)/dec/,$(DEC_CPP:.cpp=.o))
HOST_ENC    := $(addprefix $(HOSTWORK)/enc/,$(ENC_CPP:.cpp=.o)) \
               $(addprefix $(HOSTWORK)/proc/,$(notdir $(PROC_CPP:.cpp=.o)))

.PHONY: host-libs
host-libs: $(HOSTWORK)/libopenh264common.a $(HOSTWORK)/libopenh264dec.a $(HOSTWORK)/libopenh264enc.a

ifeq ($(HOSTBUILD),1)
$(HOSTWORK)/common/%: INC = $(INC_COMMON)
$(HOSTWORK)/dec/%: INC = $(INC_DEC)
$(HOSTWORK)/enc/%: INC = $(INC_ENC)
$(HOSTWORK)/proc/%: INC = $(INC_PROC)
$(HOSTWORK)/common/WelsThreadLib.o: $(UP)/common/src/WelsThreadLib.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -c -o $@ $<
$(HOSTWORK)/common/%.o: $(UP)/common/src/%.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -c -o $@ $<
$(HOSTWORK)/dec/%.o: $(UP)/decoder/core/src/%.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -c -o $@ $<
$(HOSTWORK)/dec/welsDecoderExt.o: $(UP)/decoder/plus/src/welsDecoderExt.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -c -o $@ $<
$(HOSTWORK)/enc/%.o: $(UP)/encoder/core/src/%.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -c -o $@ $<
$(HOSTWORK)/enc/welsEncoderExt.o: $(UP)/encoder/plus/src/welsEncoderExt.cpp
	@mkdir -p $(dir $@)
	$(HOSTCXX) -c -o $@ $<
define HOST_PROC_RULE
$(HOSTWORK)/proc/$(notdir $(1:.cpp=.o)): $(UP)/processing/src/$(1)
	@mkdir -p $$(dir $$@)
	$$(HOSTCXX) -c -o $$@ $$<
endef
$(foreach f,$(PROC_CPP),$(eval $(call HOST_PROC_RULE,$(f))))
$(HOSTWORK)/libopenh264common.a: $(HOST_COMMON)
	rm -f $@
	ar rcs $@ $^
$(HOSTWORK)/libopenh264dec.a: $(HOST_DEC)
	rm -f $@
	ar rcs $@ $^
$(HOSTWORK)/libopenh264enc.a: $(HOST_ENC)
	rm -f $@
	ar rcs $@ $^
endif

clean:
	rm -rf $(WORK) $(HOSTWORK)
