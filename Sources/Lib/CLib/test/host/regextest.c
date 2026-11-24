/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* CLib's GNU regex interface (riscos64/syscalls/ldso/riscos64/
 * glibc_regex.c) on the host, against the host glibc's own: the same
 * results from re_compile_pattern, re_match and re_search, with
 * registers, for basic and extended syntax. */

#define _GNU_SOURCE
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define re_syntax_options t_re_syntax_options
#define re_set_syntax t_re_set_syntax
#define re_compile_pattern t_re_compile_pattern
#define re_compile_fastmap t_re_compile_fastmap
#define re_set_registers t_re_set_registers
#define re_match t_re_match
#define re_search t_re_search
#define re_match_2 t_re_match_2
#define re_search_2 t_re_search_2
#define re_comp t_re_comp
#define re_exec t_re_exec
#include "../../riscos64/syscalls/ldso/riscos64/glibc_regex.c"
#undef re_syntax_options
#undef re_compile_pattern
#undef re_match
#undef re_search

static int failures;
static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}

static void same(unsigned long syntax, const char *pat, const char *s, int start, int range)
{
	struct glibc_re_buffer a;
	struct re_pattern_buffer b;
	struct glibc_re_registers ra = { 0, 0, 0 };
	struct re_registers rb = { 0, 0, 0 };
	const char *ea, *eb;
	int ma, mb, sa, sb, ok;
	char what[200];
	memset(&a, 0, sizeof a);
	memset(&b, 0, sizeof b);
	t_re_syntax_options = syntax;
	re_syntax_options = syntax;
	ea = t_re_compile_pattern(pat, strlen(pat), &a);
	eb = re_compile_pattern(pat, strlen(pat), &b);
	ok = !ea == !eb;
	if (!ea && !eb) {
		ok &= a.re_nsub == b.re_nsub;
		sa = t_re_search(&a, s, strlen(s), start, range, &ra);
		sb = re_search(&b, s, strlen(s), start, range, &rb);
		ok &= sa == sb;
		for (size_t i = 0; sa >= 0 && i <= a.re_nsub; i++)
			ok &= ra.start[i] == rb.start[i] && ra.end[i] == rb.end[i];
		ma = t_re_match(&a, s, strlen(s), start, 0);
		mb = re_match(&b, s, strlen(s), start, 0);
		ok &= ma == mb;
		if (!ok)
			printf("     search %d/%d match %d/%d\n", sa, sb, ma, mb);
		regfree((regex_t *)&b);
		free(rb.start); free(rb.end); free(ra.start); free(ra.end);
		regfree(a.buffer);
		free(a.buffer);
	}
	snprintf(what, sizeof what, "%s /%s/ in \"%s\" from %d range %d", syntax & RE_NO_BK_PARENS ? "ERE" : "BRE",
	         pat, s, start, range);
	check(ok, what);
}

int main(void)
{
	same(RE_SYNTAX_POSIX_EXTENDED, "(a+)(b|c)", "xxaaacyy", 0, 8);
	same(RE_SYNTAX_POSIX_EXTENDED, "(a+)(b|c)", "xxaaacyy", 3, 5);
	same(RE_SYNTAX_POSIX_EXTENDED, "^ab", "ab\nab", 1, 4);
	same(RE_SYNTAX_POSIX_EXTENDED, "[0-9]+\\.[0-9]+", "v 12.5 or 3.25", 0, 14);
	same(RE_SYNTAX_POSIX_EXTENDED, "z", "abc", 0, 3);
	same(RE_SYNTAX_POSIX_EXTENDED, "b", "abcb", 3, -3);
	same(RE_SYNTAX_POSIX_EXTENDED, "(", "abc", 0, 3);
	same(RE_SYNTAX_POSIX_BASIC, "\\(ab*\\)c", "zabbbc", 0, 6);
	same(RE_SYNTAX_POSIX_BASIC, "a\\{2\\}", "caaa", 0, 4);
	same(RE_SYNTAX_POSIX_EXTENDED | RE_ICASE, "hello", "say HeLLo", 0, 9);
	check(t_re_set_syntax(5) == (RE_SYNTAX_POSIX_EXTENDED | RE_ICASE) && t_re_syntax_options == 5, "re_set_syntax");
	t_re_syntax_options = RE_SYNTAX_POSIX_EXTENDED;
	check(!t_re_comp("fo+") && t_re_exec("a foo") == 1 && t_re_exec("bar") == 0, "re_comp and re_exec");
	printf("regextest: %d failures\n", failures);
	return failures != 0;
}
