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

/* CLib's fts (riscos64/syscalls/ldso/riscos64/glibc_fts.c) on the host,
 * walking a tree it makes: pre-order and post-order visits, sorting,
 * FTS_SKIP, fts_children, symbolic links physical and logical, cycles,
 * unreadable directories, and the FTSENT fields callers read. */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define fts_open t_fts_open
#define fts_read t_fts_read
#define fts_children t_fts_children
#define fts_set t_fts_set
#define fts_close t_fts_close
#include "../../riscos64/syscalls/ldso/riscos64/glibc_fts.c"

static int failures;
static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}

static int byname(const FTSENT **a, const FTSENT **b) { return strcmp((*a)->fts_name, (*b)->fts_name); }

/* The walk as one line: info letter, path relative to the root. */
static void walk(const char *root, int opts, char *out, size_t n, const char *skip)
{
	char *argv[] = { (char *)root, 0 };
	FTS *f = fts_open(argv, opts, byname);
	FTSENT *e;
	size_t rl = strlen(root);
	out[0] = 0;
	while ((e = fts_read(f))) {
		static const char letters[] = "?DCdRoPEFiNnSsW";
		char item[300];
		snprintf(item, sizeof item, "%c%s%s ", letters[e->fts_info], e->fts_path + rl,
		         e->fts_level == 0 ? "/" : "");
		strncat(out, item, n - strlen(out) - 1);
		if (skip && e->fts_info == FTS_D && !strcmp(e->fts_name, skip))
			fts_set(f, e, FTS_SKIP);
	}
	fts_close(f);
}

int main(void)
{
	char tmpl[] = "/tmp/ftstestXXXXXX", *root = mkdtemp(tmpl), p[512], out[4096];
	FTS *f;
	FTSENT *e, *c;
	char *argv[] = { root, 0 };
	int n, levels_ok = 1, paths_ok = 1;
#define MK(x) (snprintf(p, sizeof p, "%s/%s", root, x), p)
	mkdir(MK("b"), 0755);
	mkdir(MK("a"), 0755);
	mkdir(MK("a/d"), 0755);
	fclose(fopen(MK("a/f2"), "w"));
	fclose(fopen(MK("a/f1"), "w"));
	fclose(fopen(MK("c"), "w"));
	if (symlink("a", MK("ln"))) {}
	if (symlink("nowhere", MK("dead"))) {}
	if (symlink("..", MK("a/d/up"))) {}

	walk(root, FTS_PHYSICAL, out, sizeof out, 0);
	check(!strcmp(out, "D/ D/a D/a/d S/a/d/up P/a/d F/a/f1 F/a/f2 P/a D/b P/b F/c S/dead S/ln P/ "), "physical walk, sorted, pre and post order");
	if (failures) printf("     got: %s\n", out);
	walk(root, FTS_PHYSICAL, out, sizeof out, "a");
	check(!strcmp(out, "D/ D/a P/a D/b P/b F/c S/dead S/ln P/ "), "FTS_SKIP leaves a directory out");
	walk(root, FTS_LOGICAL, out, sizeof out, 0);
	check(strstr(out, "C/a/d/up ") && strstr(out, "s/dead ") && strstr(out, "D/ln ") && strstr(out, "F/ln/f1 "),
	      "logical walk: links followed, a cycle, a dangling link");
	if (!strstr(out, "C/a/d/up ")) printf("     got: %s\n", out);

	f = fts_open(argv, FTS_PHYSICAL | FTS_NOCHDIR, byname);
	c = fts_children(f, 0);
	check(c && !c->fts_link && c->fts_level == 0 && !strcmp(c->fts_path, root), "fts_children before fts_read: the root");
	e = fts_read(f);
	check(e && e->fts_info == FTS_D && S_ISDIR(e->fts_statp->st_mode) && e->fts_accpath == e->fts_path,
	      "root visited, stat'd, accpath is the path");
	c = fts_children(f, 0);
	n = 0;
	for (FTSENT *x = c; x; x = x->fts_link) n++;
	check(n == 5 && !strcmp(c->fts_name, "a") && c->fts_parent == e, "fts_children: five, sorted, parent set");
	while ((e = fts_read(f))) {
		char want[512];
		if (e->fts_level < 0 || e->fts_level > 3) levels_ok = 0;
		if (e->fts_level > 0) {
			snprintf(want, sizeof want, "%s/%s", e->fts_parent->fts_path, e->fts_name);
			if (strcmp(want, e->fts_path) || e->fts_pathlen != strlen(e->fts_path) ||
			    e->fts_namelen != strlen(e->fts_name))
				paths_ok = 0;
		}
	}
	check(levels_ok && paths_ok, "levels, paths, lengths consistent");
	check(fts_close(f) == 0, "fts_close");

	chmod(MK("b"), 0);
	if (access(MK("b"), R_OK) != 0) {
		walk(root, FTS_PHYSICAL, out, sizeof out, 0);
		check(strstr(out, "D/b R/b ") != 0, "unreadable directory: FTS_D then FTS_DNR");
	} else {
		printf("ok   (unreadable directory not tested: running as root)\n");
	}
	chmod(MK("b"), 0755);
	{
		char *none[] = { MK("missing"), 0 };
		f = fts_open(none, FTS_PHYSICAL, 0);
		e = fts_read(f);
		check(e && e->fts_info == FTS_NS && e->fts_errno == ENOENT, "a missing root is FTS_NS with ENOENT");
		check(!fts_read(f), "then the end");
		fts_close(f);
	}
	check(!fts_open(argv, 0x1000, 0) && errno == EINVAL, "unknown options refused");
	snprintf(p, sizeof p, "rm -rf %s", root);
	if (system(p)) {}
	printf("ftstest: %d failures\n", failures);
	return failures != 0;
}
