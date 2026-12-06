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
#
# A program built on CLib (Sources.Lib.CLib; Doc.Plans.SDK, 6): musl and
# the RISC OS layer through the one specs file, instead of program.ld and
# KernelLib.  A component's makefile includes this after aarch64.mk and builds
# its program's objects with SDK_CFLAGS and links them with SDK_LDFLAGS,
# each depending on $(SDK_LIBS): what the specs file links into every
# program, libc.a (which brings the crt objects and riscos64.ld with it)
# and libriscos.a.  Each builds the SDK if it needs it and is newer only
# when it was rebuilt, so a change in musl or in our RISC OS layer
# relinks every program and an unchanged SDK relinks none.  SDK_LIBC is
# libc.a alone, for a makefile that names it on a link line of its own.

SDK_ROOT    := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))../../Sources/Lib/CLib)
SDK_DIR     := $(SDK_ROOT)/work/sdk
SDK_FLAGS   := -B$(SDK_DIR)/ -specs=riscos64.specs
# -D_GNU_SOURCE: musl's headers declare only ISO C under -std=c11 unless
# asked, and a program here uses POSIX's names (strnlen, unistd.h) as it
# did on KernelLib, whose headers declared everything; the specs file
# defines it for C++ already.  -fno-builtin, as KernelLib's programs
# were compiled: GCC neither inlines the library's string functions nor
# second-guesses a snprintf or strncpy into a Wimp block's fixed field
# (a 12-byte menu title, an icon's validation string), which is meant to
# truncate and would otherwise fail -Werror.
SDK_CFLAGS  := $(SDK_FLAGS) -MMD -MP -std=c11 -O2 -g -Wall -Wextra -Werror -Wshadow \
               -Wstrict-prototypes -D_GNU_SOURCE -fno-builtin
SDK_LDFLAGS := $(SDK_FLAGS)
SDK_LIBC    := $(SDK_DIR)/riscos64/lib/libc.a
SDK_LIBS    := $(addprefix $(SDK_DIR)/riscos64/lib/,libc.a libriscos.a)

# Its rules do not take the including makefile's default goal.
sdk_goal := $(.DEFAULT_GOAL)

.PHONY: sdk-built
sdk-built:
	@$(MAKE) -s -C $(SDK_ROOT) sdk

$(SDK_LIBS): | sdk-built ;

.DEFAULT_GOAL := $(sdk_goal)
