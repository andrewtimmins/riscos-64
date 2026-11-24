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

/* CLib's glibc_ent.c (riscos64/syscalls/ldso/riscos64) on the host: the
 * reentrant random generator against the host glibc's own (the same
 * sequences from the same seeds and states), the *ent_r copies and their
 * ERANGE retry, gshadow lines read and written, scandirat, and the mount
 * API's ENOSYS. */

#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
/* Ours renamed, so the host's stay for comparison. */
#define random_data t_random_data
#define random_r t_random_r
#define srandom_r t_srandom_r
#define initstate_r t_initstate_r
#define setstate_r t_setstate_r
#define getpwent_r t_getpwent_r
#define getgrent_r t_getgrent_r
#define getprotoent_r t_getprotoent_r
#define gethostent_r t_gethostent_r
#define getnetent_r t_getnetent_r
#define getnetbyname_r t_getnetbyname_r
#define getnetbyaddr_r t_getnetbyaddr_r
#define getservent_r t_getservent_r
#define getttynam t_getttynam
#define sgrp t_sgrp
#define fgetsgent_r t_fgetsgent_r
#define fgetsgent t_fgetsgent
#define getsgnam_r t_getsgnam_r
#define getsgnam t_getsgnam
#define putsgent t_putsgent
#define scandirat t_scandirat
#define _nl_msg_cat_cntr t__nl_msg_cat_cntr
#define fsopen t_fsopen
#define fsmount t_fsmount
#define move_mount t_move_mount
#define fsconfig t_fsconfig
#define fspick t_fspick
#define open_tree t_open_tree
#define mount_setattr t_mount_setattr
#define pidfd_spawn t_pidfd_spawn
#define pidfd_spawnp t_pidfd_spawnp
#define posix_spawnattr_setcgroup_np t_posix_spawnattr_setcgroup_np
#define posix_spawnattr_getcgroup_np t_posix_spawnattr_getcgroup_np
#define posix_spawn_file_actions_addclosefrom_np t_posix_spawn_file_actions_addclosefrom_np
#include "../../riscos64/syscalls/ldso/riscos64/glibc_ent.c"
#undef random_data
#undef random_r
#undef srandom_r
#undef initstate_r
#undef setstate_r
#undef getpwent_r
#undef scandirat

static int failures;
static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	failures += !ok;
}

static int same_sequence(size_t n, unsigned seed)
{
	char sa[256], sb[256];
	struct t_random_data a = { 0 };
	struct random_data b = { 0 };
	int32_t x, y;
	if (t_initstate_r(seed, sa, n, &a) || initstate_r(seed, sb, n, &b))
		return 0;
	for (int i = 0; i < 1000; i++) {
		t_random_r(&a, &x);
		random_r(&b, &y);
		if (x != y)
			return 0;
	}
	t_srandom_r(seed + 1, &a);
	srandom_r(seed + 1, &b);
	for (int i = 0; i < 100; i++) {
		t_random_r(&a, &x);
		random_r(&b, &y);
		if (x != y)
			return 0;
	}
	return !memcmp(sa, sb, n);      /* the type word and state too */
}

static int notdot(const struct dirent *d) { return d->d_name[0] != '.'; }
static int byname(const struct dirent **a, const struct dirent **b) { return strcmp((*a)->d_name, (*b)->d_name); }

int main(void)
{
	static const size_t sizes[] = { 8, 31, 32, 64, 128, 256 };
	int ok = 1;
	for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++)
		ok &= same_sequence(sizes[i], 12345 + i);
	check(ok, "random_r, srandom_r, initstate_r: glibc's sequences, every state size");
	{
		char s1[128], s2[64], h1[128], h2[64];
		struct t_random_data a = { 0 };
		struct random_data b = { 0 };
		int32_t x, y;
		ok = 1;
		t_initstate_r(1, s1, sizeof s1, &a);
		t_initstate_r(2, s2, sizeof s2, &a);
		initstate_r(1, h1, sizeof h1, &b);
		initstate_r(2, h2, sizeof h2, &b);
		t_setstate_r(s1, &a);
		setstate_r(h1, &b);
		for (int i = 0; i < 50; i++) {
			t_random_r(&a, &x);
			random_r(&b, &y);
			ok &= x == y;
		}
		t_setstate_r(s2, &a);
		setstate_r(h2, &b);
		for (int i = 0; i < 50; i++) {
			t_random_r(&a, &x);
			random_r(&b, &y);
			ok &= x == y;
		}
		check(ok, "setstate_r switches states as glibc's does");
	}
	{
		struct passwd pw, *out;
		char small[4], buf[4096];
		int e;
		setpwent();
		e = t_getpwent_r(&pw, small, sizeof small, &out);
		check(e == ERANGE && !out, "getpwent_r: ERANGE for a small buffer");
		e = t_getpwent_r(&pw, buf, sizeof buf, &out);
		setpwent();
		{
			struct passwd *first = getpwent();
			check(e == 0 && out == &pw && first && !strcmp(pw.pw_name, first->pw_name) && pw.pw_uid == first->pw_uid,
			      "getpwent_r: the held record again, copied into the buffer");
		}
		endpwent();
	}
	{
		struct group gr, *out;
		char buf[8192];
		int n = 0;
		setgrent();
		while (!t_getgrent_r(&gr, buf, sizeof buf, &out))
			n++;
		check(n > 0 && !out, "getgrent_r walks to ENOENT");
		endgrent();
	}
	{
		struct hostent h, *ho;
		char buf[64];
		int herr = 0;
		check(t_gethostent_r(&h, buf, sizeof buf, &ho, &herr) == ENOENT && !ho, "gethostent_r: none");
	}
	{
		char line[] = "staff:!:root,adm:alice,bob\n";
		char buf[256], text[256];
		struct t_sgrp sg, *out;
		FILE *f = fmemopen(line, strlen(line), "r");
		check(!t_fgetsgent_r(f, &sg, buf, sizeof buf, &out) && out == &sg && !strcmp(sg.sg_namp, "staff")
		      && !strcmp(sg.sg_passwd, "!") && !strcmp(sg.sg_adm[1], "adm") && !sg.sg_adm[2]
		      && !strcmp(sg.sg_mem[0], "alice") && !strcmp(sg.sg_mem[1], "bob") && !sg.sg_mem[2],
		      "fgetsgent_r parses a gshadow line");
		fclose(f);
		f = fmemopen(text, sizeof text, "w");
		check(!t_putsgent(&sg, f), "putsgent");
		fclose(f);
		check(!strcmp(text, line), "putsgent writes the line back");
	}
	{
		char tmpl[] = "/tmp/enttestXXXXXX", *d = mkdtemp(tmpl), p[300];
		struct dirent **names;
		int dfd, n;
		const char *files[] = { "z", "a", "m", ".hidden" };
		for (int i = 0; i < 4; i++) {
			snprintf(p, sizeof p, "%s/%s", d, files[i]);
			close(open(p, O_CREAT | O_WRONLY, 0644));
		}
		dfd = open("/tmp", O_RDONLY | O_DIRECTORY);
		n = t_scandirat(dfd, d + 5, &names, notdot, byname);
		check(n == 3 && !strcmp(names[0]->d_name, "a") && !strcmp(names[2]->d_name, "z"),
		      "scandirat: relative to a directory, filtered, sorted");
		while (n-- > 0) free(names[n]);
		free(names);
		close(dfd);
		snprintf(p, sizeof p, "rm -rf %s", d);
		if (system(p)) {}
	}
	errno = 0;
	check(t_fsopen("ext4", 0) == -1 && errno == ENOSYS, "fsopen: ENOSYS");
	check(t_pidfd_spawn(0, "/bin/true", 0, 0, 0, 0) == ENOSYS, "pidfd_spawn: ENOSYS as its result");
	{
		posix_spawn_file_actions_t fa;
		posix_spawn_file_actions_init(&fa);
		check(t_posix_spawn_file_actions_addclosefrom_np(&fa, -1) == EBADF, "addclosefrom_np: EBADF below 0");
		check(t_posix_spawn_file_actions_addclosefrom_np(&fa, 3) == 0, "addclosefrom_np from 3");
		posix_spawn_file_actions_destroy(&fa);
	}
	printf("enttest: %d failures\n", failures);
	return failures != 0;
}
