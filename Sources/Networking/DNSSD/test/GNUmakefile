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
# DNSSD's host test: c.wire and c.core built on this computer and run
# against a simulated link of several machines (c/hosttest;
# Doc.Plans.DNSSD 10).  "gmake test"; "work/dnssd-host -v" shows the log.

HOSTCC ?= cc
WORK   := work
CFLAGS := -std=c11 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I$(WORK)/inc

.PHONY: all test clean

all: test

$(WORK)/inc/.made:
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/core) $(WORK)/inc/core.h
	ln -sf $(abspath ../../../Lib/KernelLib/h/dnssd) $(WORK)/inc/dnssd.h
	touch $@

$(WORK)/dnssd-host: c/hosttest ../c/wire ../c/core ../h/core ../../../Lib/KernelLib/h/dnssd | $(WORK)/inc/.made
	$(HOSTCC) $(CFLAGS) -o $@ -x c c/hosttest -x c ../c/wire -x c ../c/core

test: $(WORK)/dnssd-host
	$(WORK)/dnssd-host

clean:
	rm -rf $(WORK)
