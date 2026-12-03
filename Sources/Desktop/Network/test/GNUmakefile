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
# !Network's host test: Choices:Network.Mounts's disc lines (c.mountsfile),
# read, written and found again by name after the server's address moved.

HOSTCC ?= cc
WORK   := work
CFLAGS := -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -Werror -I$(WORK)/inc

.PHONY: all test clean

all: test

$(WORK)/inc/mountsfile.h:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/mountsfile) $@

$(WORK)/mountstest: c/mountstest ../c/mountsfile ../h/mountsfile | $(WORK)/inc/mountsfile.h
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/mountstest -x c ../c/mountsfile

test: $(WORK)/mountstest
	$(WORK)/mountstest

clean:
	rm -rf $(WORK)
