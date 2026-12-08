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
# !Studio's line diff (c.diff, h.diff) checked on this computer:
#
#   gmake test     work/difftest: the cases, and 50,000 lines in a second

HOSTCC ?= cc
WORK   := work
CFLAGS := -std=c11 -D_DEFAULT_SOURCE -O2 -g -Wall -Wextra -Werror -I$(WORK)/inc $(EXTRA)

.PHONY: all test clean

all: $(WORK)/difftest

test: $(WORK)/difftest
	./$(WORK)/difftest $(WORK)

$(WORK)/difftest: c/difftest.c ../c/diff ../h/diff GNUmakefile
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/diff) $(WORK)/inc/diff.h
	$(HOSTCC) $(CFLAGS) -o $@ c/difftest.c -x c ../c/diff

clean:
	rm -rf $(WORK)
