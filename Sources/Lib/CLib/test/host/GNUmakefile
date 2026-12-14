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

# Host tests of CLib's own files, built with the host's compiler and the
# OS's calls stood in for: gmake runs them.
#   getenvtest   riscos64/syscalls/src/env/riscos64/getenv.c
#   namestest    riscos64/c/filenames and filetypes, riscos64/syscalls/src/riscos/
#                sys_names.c and sys_types.c (/home and the other root links,
#                names ending ",xxx")
#   cpustest     riscos64/syscalls/src/internal/pthread_cpus.h
#   obstacktest  riscos64/syscalls/ldso/riscos64/glibc_obstack.c
#   argptest     riscos64/syscalls/ldso/riscos64/glibc_argp.c (against the host glibc)
#   ftstest      riscos64/syscalls/ldso/riscos64/glibc_fts.c
#   enttest      riscos64/syscalls/ldso/riscos64/glibc_ent.c (against the host glibc)
#   regextest    riscos64/syscalls/ldso/riscos64/glibc_regex.c (against the host glibc)
#   resolvtest   riscos64/syscalls/ldso/riscos64/glibc_resolv.c (name checks against the host glibc)
#   sweeptest    riscos64/syscalls/ldso/riscos64/glibc_sweep.c, glibc_mathx.c, glibc_gai.c (against the host glibc)
#   idnatest     riscos64/syscalls/src/riscos/net_idna.c (getaddrinfo's AI_IDN, AI_CANONIDN)
# The glibc_* tests need a glibc host (their comparisons are with its own).

CC     ?= cc
CFLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Werror -Iinc

.PHONY: all clean
GLIBC_TESTS := obstacktest argptest ftstest enttest regextest resolvtest sweeptest
LDSO := ../../riscos64/syscalls/ldso/riscos64

all: work/getenvtest work/namestest work/cpustest work/idnatest $(GLIBC_TESTS:%=work/%)
	./work/getenvtest
	./work/idnatest
	./work/namestest
	./work/cpustest
	set -e; for t in $(GLIBC_TESTS); do ./work/$$t >work/$$t.log || { cat work/$$t.log; exit 1; }; tail -1 work/$$t.log; done

work/getenvtest: getenvtest.c ../../riscos64/syscalls/src/env/riscos64/getenv.c inc/lock.h
	@mkdir -p work
	$(CC) $(CFLAGS) -o $@ getenvtest.c

NAMES := ../../riscos64/c/filenames ../../riscos64/c/filetypes ../../riscos64/h/filenames \
         ../../riscos64/syscalls/src/riscos/sys_names.c ../../riscos64/syscalls/src/riscos/sys_types.c
work/namestest: namestest.c $(NAMES) $(wildcard inc/names/*) ../../riscos64/h/filetypes
	@mkdir -p work
	$(CC) $(CFLAGS) -Iinc/names -x c -o $@ namestest.c

work/idnatest: idnatest.c ../../riscos64/syscalls/src/riscos/net_idna.c
	@mkdir -p work
	$(CC) $(CFLAGS) -o $@ idnatest.c

work/cpustest: cpustest.c ../../riscos64/syscalls/src/internal/pthread_cpus.h
	@mkdir -p work
	$(CC) $(CFLAGS) -o $@ cpustest.c

work/obstacktest: obstacktest.c $(LDSO)/glibc_obstack.c
work/ftstest: ftstest.c $(LDSO)/glibc_fts.c
work/argptest: argptest.c $(LDSO)/glibc_argp.c
work/enttest: enttest.c $(LDSO)/glibc_ent.c
work/regextest: regextest.c $(LDSO)/glibc_regex.c
work/resolvtest: resolvtest.c $(LDSO)/glibc_resolv.c inc/src/network/lookup.h
work/sweeptest: sweeptest.c $(LDSO)/glibc_sweep.c $(LDSO)/glibc_mathx.c $(LDSO)/glibc_gai.c
$(GLIBC_TESTS:%=work/%):
	@mkdir -p work
	$(CC) $(CFLAGS) -Iinc/a/b -o $@ $< -lresolv -lm

clean:
	rm -rf work
