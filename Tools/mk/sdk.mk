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
# each depending on $(SDK_LIBC), which builds the SDK if it needs it (and
# is newer only when it was rebuilt, so a program is not relinked for
# nothing).

SDK_ROOT    := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))../../Sources/Lib/CLib)
SDK_DIR     := $(SDK_ROOT)/work/sdk
SDK_FLAGS   := -B$(SDK_DIR)/ -specs=riscos64.specs
# -Wno-format-truncation: a program's snprintf into a Wimp block's fixed
# field (a 12-byte menu title, an error's text) is meant to truncate;
# KernelLib's -fno-builtin kept GCC from looking, and here it does.
SDK_CFLAGS  := $(SDK_FLAGS) -MMD -MP -std=c11 -O2 -g -Wall -Wextra -Werror -Wshadow \
               -Wstrict-prototypes -Wno-format-truncation
SDK_LDFLAGS := $(SDK_FLAGS)
SDK_LIBC    := $(SDK_DIR)/riscos64/lib/libc.a

# Its rules do not take the including makefile's default goal.
sdk_goal := $(.DEFAULT_GOAL)

.PHONY: sdk-built
sdk-built:
	@$(MAKE) -s -C $(SDK_ROOT) sdk

$(SDK_LIBC): | sdk-built ;

.DEFAULT_GOAL := $(sdk_goal)
