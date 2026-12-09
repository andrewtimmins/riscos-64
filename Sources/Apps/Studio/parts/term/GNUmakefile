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
# !Studio's terminal and build parts (ReadMe): a library the program
# links, native and static on the SDK.
#
#   gmake          work/libstudioterm.a and work/inc/term.h
#   gmake test     the same C on the host (plain gcc, with the address and
#                  undefined-behaviour sanitisers): the screen, the
#                  sessions' protocol, the Problems model, throwback

include ../../../../../Tools/mk/aarch64.mk
include ../../../../../Tools/mk/sdk.mk

WORK     := work
OBJ      := $(WORK)/o
PORTABLE := vt session problems throwback build
SOURCES  := $(PORTABLE) riscos
OBJECTS  := $(addprefix $(OBJ)/,$(addsuffix .o,$(SOURCES)))
HOSTCC   ?= gcc

.PHONY: all test clean
.SECONDARY:

all: $(WORK)/libstudioterm.a

$(WORK)/inc/term.h: h/term h/internal
	@mkdir -p $(WORK)/inc
	@ln -sf ../../h/term $(WORK)/inc/term.h
	@ln -sf ../../h/internal $(WORK)/inc/internal.h

$(OBJ)/%.o: c/% h/term h/internal $(SDK_LIBS) | $(WORK)/inc/term.h
	@mkdir -p $(OBJ)
	$(CC) $(SDK_CFLAGS) -I$(WORK)/inc -x c -c -o $@ $<

$(WORK)/libstudioterm.a: $(OBJECTS)
	@rm -f $@
	$(AR) rcs $@ $(OBJECTS)

$(WORK)/termtest: test/termtest.c test/blocks.h $(addprefix c/,$(PORTABLE)) | $(WORK)/inc/term.h
	$(HOSTCC) -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow -DTERM_HOST \
	  -fsanitize=address,undefined -fno-sanitize-recover=undefined \
	  -I$(WORK)/inc -Itest -o $@ test/termtest.c $(addprefix -x c ,$(addprefix c/,$(PORTABLE)))

test: $(WORK)/termtest
	$(WORK)/termtest

clean:
	rm -rf $(WORK)
