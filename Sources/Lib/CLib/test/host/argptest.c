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

/* CLib's argp (riscos64/syscalls/ldso/riscos64/glibc_argp.c) against the
 * host glibc's: the same tree of argps and the same command lines through
 * both, the parsers' calls (key, argument, arg_num, next), the result and
 * the index of the first argument left compared. */

#define _GNU_SOURCE
#define argp_parse t_argp_parse
#define argp_help t_argp_help
#define argp_state_help t_argp_state_help
#define argp_usage t_argp_usage
#define argp_error t_argp_error
#define argp_failure t_argp_failure
#define argp_program_version t_argp_program_version
#define argp_program_version_hook t_argp_program_version_hook
#define argp_program_bug_address t_argp_program_bug_address
#define argp_err_exit_status t_argp_err_exit_status
#include "../../riscos64/syscalls/ldso/riscos64/glibc_argp.c"
#undef argp_parse
#undef argp_help
#undef argp_state_help
#undef argp_usage
#undef argp_error
#undef argp_failure
#undef argp_program_version
#undef argp_program_version_hook
#undef argp_program_bug_address
#undef argp_err_exit_status
#include <argp.h>

static char logbuf[4096];
static int reject_args;

static void logf_(const char *fmt, ...)
{
	va_list ap;
	size_t n = strlen(logbuf);
	va_start(ap, fmt);
	vsnprintf(logbuf + n, sizeof logbuf - n, fmt, ap);
	va_end(ap);
}

static int child_parser(int key, char *arg, struct argp_state *st)
{
	switch (key) {
	case 'z': case 1000:
		logf_("[child %d %s in=%s]", key, arg ? arg : "-", st->input ? (char *)st->input : "-");
		return 0;
	case ARGP_KEY_INIT: case ARGP_KEY_END: case ARGP_KEY_SUCCESS: case ARGP_KEY_FINI:
	case ARGP_KEY_NO_ARGS: case ARGP_KEY_ERROR:
		logf_("[child %x]", key);
		return 0;
	}
	return ARGP_ERR_UNKNOWN;
}

static const struct argp_option child_opts[] = {
	{ "zed", 'z', "Z", 0, "child option", 0 },
	{ "child-long", 1000, 0, 0, "long only", 0 },
	{ 0 }
};
static const struct argp child_argp = { child_opts, child_parser, 0, 0, 0, 0, 0 };
static const struct argp_child children[] = { { &child_argp, 0, "Child:", 0 }, { 0 } };

static int take_args;

static int parser(int key, char *arg, struct argp_state *st)
{
	switch (key) {
	case 'v': case 'o': case 'c': case 'l': case 'q': case 2000:
		logf_("[%d %s]", key, arg ? arg : "-");
		return 0;
	case ARGP_KEY_ARG:
		if (reject_args)
			return ARGP_ERR_UNKNOWN;
		logf_("[arg %s num=%u next=%d]", arg, st->arg_num, st->next);
		return 0;
	case ARGP_KEY_ARGS:
		if (!take_args)
			return ARGP_ERR_UNKNOWN;
		logf_("[args from %d: %s]", st->next, st->argv[st->next]);
		return 0;
	case ARGP_KEY_INIT:
		st->child_inputs[0] = "kid";
		logf_("[init]");
		return 0;
	case ARGP_KEY_END: case ARGP_KEY_SUCCESS: case ARGP_KEY_FINI: case ARGP_KEY_NO_ARGS:
	case ARGP_KEY_ERROR:
		logf_("[%x]", key);
		return 0;
	}
	return ARGP_ERR_UNKNOWN;
}

static const struct argp_option opts[] = {
	{ "verbose", 'v', 0, 0, "be verbose", 0 },
	{ "loud", 0, 0, OPTION_ALIAS, 0, 0 },
	{ "output", 'o', "FILE", 0, "write to FILE", 0 },
	{ "colour", 'c', "WHEN", OPTION_ARG_OPTIONAL, "colour", 0 },
	{ "level", 'l', "N", 0, "level", 1 },
	{ 0, 'q', 0, OPTION_ALIAS, 0, 0 },
	{ "lever", 2000, 0, 0, "lever", 0 },
	{ 0 }
};
static const struct argp top = { opts, parser, "FILE...", "Pre doc.\vPost doc.", children, 0, 0 };

static int failed;

static void one(const char *line, unsigned flags)
{
	char *a1[32], *a2[32], buf1[512], buf2[512], log1[4096];
	int n = 0, i1 = -1, i2 = -1, r1, r2;
	char *s;
	snprintf(buf1, sizeof buf1, "prog %s", line);
	snprintf(buf2, sizeof buf2, "prog %s", line);
	for (s = strtok(buf1, " "); s; s = strtok(0, " "))
		a1[n++] = s;
	a1[n] = 0;
	n = 0;
	for (s = strtok(buf2, " "); s; s = strtok(0, " "))
		a2[n++] = s;
	a2[n] = 0;
	logbuf[0] = 0;
	r1 = t_argp_parse((const struct g_argp *)&top, n, a1, flags | ARGP_NO_EXIT | ARGP_NO_ERRS, &i1, 0);
	strcpy(log1, logbuf);
	logbuf[0] = 0;
	r2 = argp_parse(&top, n, a2, flags | ARGP_NO_EXIT | ARGP_NO_ERRS, &i2, 0);
	if (r1 != r2 || i1 != i2 || strcmp(log1, logbuf)) {
		printf("DIFFER: %s (flags %x)\n  ours:  %d %d %s\n  glibc: %d %d %s\n", line, flags, r1, i1, log1,
		       r2, i2, logbuf);
		failed = 1;
	} else
		printf("same: %s\n", line);
}

int main(void)
{
	static const char *lines[] = {
		"-v -o out file1 --level=3 file2 -- -x",
		"-vo out",
		"-oout a b",
		"--output out --out=foo --lev 2",
		"-c -c5 --colour --colour=red x",
		"--loud -q",
		"-z zz --zed=y --child-long",
		"--lever",
		"-x",
		"--nosuch",
		"-o",
		"--verbose=1",
		"a -- b -v",
		"",
		"a b c",
	};
	size_t i;
	for (i = 0; i < sizeof lines / sizeof *lines; i++)
		one(lines[i], 0);
	for (i = 0; i < sizeof lines / sizeof *lines; i++)
		one(lines[i], ARGP_IN_ORDER);
	reject_args = 1;
	one("-v a -o x b", 0);
	one("-v a -o x b", ARGP_IN_ORDER);
	take_args = 1;
	one("-v a b c", 0);
	reject_args = 0;
	take_args = 0;
	printf("help (ours):\n");
	t_argp_help((const struct g_argp *)&top, stdout, ARGP_HELP_STD_HELP & ~ARGP_HELP_EXIT_OK, "prog");
	printf("%s\n", failed ? "argptest: FAILED" : "argptest: all the same as glibc's");
	return failed;
}
