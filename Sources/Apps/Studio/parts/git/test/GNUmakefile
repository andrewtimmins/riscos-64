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
# git for !Studio (c.git, c.gitparse, c.gitpath, c.gitexec, h.git) checked
# on this computer:
#
#   gmake test     work/gittest replay: the requests answered from git's
#                  output as recorded/ has it; then, if this computer has
#                  git, the same requests put to it (live)
#   gmake record   recorded/ made again from this computer's git

HOSTCC  ?= cc
WORK    := work
CFLAGS  := -std=c11 -D_DEFAULT_SOURCE -D_GNU_SOURCE -O1 -g -Wall -Wextra -Werror -pthread \
           -Istub -I$(WORK)/inc $(EXTRA)
SOURCES := ../c/git ../c/gitparse ../c/gitpath ../c/gitexec

.PHONY: all test live record clean

all: $(WORK)/gittest

test: $(WORK)/gittest
	./$(WORK)/gittest replay recorded
	@if command -v git > /dev/null; then $(MAKE) --no-print-directory live; else echo "no git here: live test left out"; fi

live: $(WORK)/gittest
	./scenario $(WORK)/live
	./$(WORK)/gittest live $(WORK)/live

record: $(WORK)/gittest
	./scenario $(WORK)/record
	rm -f recorded/*
	git --version > recorded/git-version
	./$(WORK)/gittest record recorded $(WORK)/record

$(WORK)/gittest: c/gittest.c $(SOURCES) ../h/git stub/osthread.h GNUmakefile
	@mkdir -p $(WORK)/inc
	ln -sf $(abspath ../h/git) $(WORK)/inc/git.h
	$(HOSTCC) $(CFLAGS) -o $@ c/gittest.c $(addprefix -x c ,$(SOURCES))

clean:
	rm -rf $(WORK)
