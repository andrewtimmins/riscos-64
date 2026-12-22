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
# OnlineAccounts' plain-C half on this computer (c.oauth, c.providers and
# CloudFS's c.json).  gmake run.

CLOUD   := ../../CloudFS
PLAIN   := ../c/oauth ../c/providers $(CLOUD)/c/json
CFLAGS  := -std=c11 -O1 -g -Wall -Wextra -Werror -Wshadow -Iwork/inc -fsanitize=address,undefined

.PHONY: all run clean
all: work/hosttest

work/inc/oa.h: ../h/oa $(CLOUD)/h/cloud
	@mkdir -p work/inc
	ln -sf ../../../h/oa work/inc/oa.h
	ln -sf ../../../../CloudFS/h/cloud work/inc/cloud.h

work/hosttest: c/hosttest $(PLAIN) ../h/oa work/inc/oa.h
	cc $(CFLAGS) -D_GNU_SOURCE -x c -o $@ c/hosttest $(PLAIN)

run: work/hosttest
	./work/hosttest

clean:
	rm -rf work
