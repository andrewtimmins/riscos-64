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
# Host build of the FileCore format engine and its tests.  GNU make and
# clang on the Mac (or Linux); not a RISC OS makefile.
#
#   make        build and run every test
#   make build  build only
#   make clean
#
# Sources keep the RISC OS layout, c.name and h.name with no extension.
# The build maps them: each h.name is linked into work/inc as name.h, so
# "#include "blockdev.h"" resolves as it does under Norcroft, and each
# c.name is compiled with -x c.

ROOT     := ../..
WORK     := $(ROOT)/Test/work/host
IMAGES   := $(ROOT)/Test/work/images
INC      := $(WORK)/inc

CC       := clang

# The engine must build with Norcroft too, so hold it to plain C99 and warn
# about anything Norcroft would reject or the house style avoids.
# Sanitizers catch what the assembler got away with: shifts by 32 or more,
# reads past the end of a map, signed overflow.
CFLAGS   := -std=c99 -pedantic -Wall -Wextra -Werror \
            -Wdeclaration-after-statement -Wvla -Wshadow \
            -Wstrict-prototypes \
            -g -O1 -fno-omit-frame-pointer \
            -fsanitize=address,undefined -fno-sanitize-recover=all \
            -MMD -MP -I$(INC)
LDFLAGS  := -fsanitize=address,undefined

# The portable engine: exactly what is built into the RISC OS module too.
ENGINE   := blockdev bcache checks discrec newmap mapedit dir dirwrite engine ops layout maint format oldmap space

# Host-only support.
SUPPORT  := imagedev check

# Test programs, one per engine area.
TESTS    := t_blockdev t_bcache t_map t_read t_mapedit t_write t_layout t_fileops t_maint t_format t_oldmap t_shared

ENGINE_O  := $(addprefix $(WORK)/,$(addsuffix .o,$(ENGINE)))
SUPPORT_O := $(addprefix $(WORK)/,$(addsuffix .o,$(SUPPORT)))
TEST_BIN  := $(addprefix $(WORK)/,$(TESTS))

.PHONY: all build test clean headers
.SECONDARY:

all: test

build: $(TEST_BIN)

test: build
	@set -e; for t in $(TESTS); do \
	  $(WORK)/$$t $(WORK)/$$t.img $(IMAGES); \
	done

# Link every h.name as name.h.  Re-run on every build, so a new header is
# picked up without cleaning.
headers:
	@mkdir -p $(INC)
	@for h in $(ROOT)/h/* h/*; do \
	  ln -sf "$$(cd "$$(dirname "$$h")" && pwd)/$$(basename "$$h")" \
	         "$(INC)/$$(basename "$$h").h"; \
	done

$(WORK)/%.o: $(ROOT)/c/% | headers
	@mkdir -p $(WORK)
	$(CC) $(CFLAGS) -x c -c $< -o $@

$(WORK)/%.o: c/% | headers
	@mkdir -p $(WORK)
	$(CC) $(CFLAGS) -x c -c $< -o $@

$(WORK)/t_%: $(WORK)/t_%.o $(ENGINE_O) $(SUPPORT_O)
	$(CC) $(LDFLAGS) $^ -o $@

clean:
	rm -rf $(WORK)

# Header dependencies, written by -MMD alongside each object.
-include $(wildcard $(WORK)/*.d)
