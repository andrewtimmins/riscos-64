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
# What every RiscOS-64 AArch64 makefile shares: base.mk, the cross
# toolchain, and the compiler options for privileged code.  Include it with
# a path relative to the including makefile, for example
#
#   include ../../../Tools/mk/aarch64.mk

include $(dir $(lastword $(MAKEFILE_LIST)))base.mk

# --- the cross toolchain ---------------------------------------------------

CROSS    ?= aarch64-elf-
CC       := $(CROSS)gcc
# C++ from the same toolchain as CC: on PATH if it is there, else beside
# the gcc that PATH finds (a machine may link only gcc into /usr/local/bin,
# 13/12/2026: OpenH264 then failed with "aarch64-elf-g++: No such file").
CXX      := $(or $(shell command -v $(CROSS)g++ 2>/dev/null),$(dir $(realpath $(shell command -v $(CROSS)gcc 2>/dev/null)))$(CROSS)g++)
AS       := $(CROSS)as
LD       := $(CROSS)ld
AR       := $(CROSS)ar
NM       := $(CROSS)nm
LIBGCC   := $(shell $(CC) -print-libgcc-file-name)

# --- privileged code (Doc.Interface.ABI) -----------------------------------
#
# No floating point, X18 reserved, frame chain kept (in leaf functions too,
# so every backtrace is complete), position-independent,
# freestanding.  -fno-builtin and -fno-tree-loop-distribute-patterns stop
# GCC turning a library's own loops into calls to memset and memcpy.
# -mno-outline-atomics keeps atomic operations inline, as exclusive loads
# and stores, rather than calls into libgcc.  -mstrict-align because
# privileged code may run with the MMU off, when
# every access is to Device memory and an unaligned one faults.  -g puts
# debugging information in the ELF files only (never in an image), so
# addr2line can name the line an exception report points at.

# -MMD -MP: each object gets a .d file of the headers it includes, which
# every makefile reads back (DEPENDENCIES below), so a changed header
# rebuilds everything that uses it.

PRIVILEGED_CFLAGS := -MMD -MP \
    -std=c11 -O2 -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes \
    -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns \
    -fPIE -fvisibility=hidden -mgeneral-regs-only -ffixed-x18 \
    -fno-omit-frame-pointer -mno-omit-leaf-frame-pointer \
    -fno-asynchronous-unwind-tables \
    -fno-stack-protector -mno-outline-atomics -mstrict-align -g

# --- privileged code that claims the FP/SIMD unit (Doc.Plans.KernelSIMD) --
#
# Only the files holding vector code, and only ever called inside an
# OS_SIMD claim (KernelLib h.simd), are built with these, through a
# target-specific CFLAGS in the module's makefile; everything else stays
# -mgeneral-regs-only, so the compiler cannot put SIMD where no claim is.
# CRYPTO_CFLAGS adds the Cryptography Extension (AES, PMULL, SHA1, SHA2),
# which the Pi 3's BCM2837 lacks: such code must also test
# _kernel_simd_features first.  Without -mstrict-align: a claim is made
# only with the MMU on, where Normal memory takes unaligned vector accesses,
# and with it GCC splits every vld1q into sixteen byte loads (measured: NEON
# rows half the speed of plain C, 25/11/2026).

SIMD_CFLAGS   := $(filter-out -mgeneral-regs-only -mstrict-align,$(PRIVILEGED_CFLAGS))
CRYPTO_CFLAGS := $(SIMD_CFLAGS) -march=armv8-a+crypto

# --- programs (Doc.Interface.ABI, "Applications") ------------------------
#
# A program is linked to run at &8000 by program.ld, as an executable, not
# position-independent, with pages of 4 KB (ld's default for AArch64 is
# 64 KB).  The libraries are built as privileged code, position-
# independent, which links into a program as it is.

PROGRAM_LD      := $(dir $(lastword $(MAKEFILE_LIST)))program.ld
PROGRAM_LDFLAGS := -static -z max-page-size=4096 -z common-page-size=4096 \
                   --no-dynamic-linker -z norelro

# Include in each makefile after its objects are known:
#   -include $(DEPENDENCIES)
DEPENDENCIES = $(wildcard $(OBJ)/*.d)
