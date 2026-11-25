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

/* CLib's glibc_sweep.c, glibc_mathx.c and glibc_gai.c (riscos64/syscalls/
 * ldso/riscos64) on the host, against the host glibc's own where it has
 * them: glob_pattern_p, gnu_dev_*, sgetspent, ns_name_ntop,
 * ns_msg_getflag, the fstab walk and getaddrinfo_a; the half-revolution
 * functions (newer than the host's glibc) against sin, cos and tan of
 * pi x, with C23's exact values and signs at the integers and halves. */

#define _GNU_SOURCE
#include <arpa/nameser.h>
#include <complex.h>
#include <dlfcn.h>
#include <errno.h>
#include <fstab.h>
#include <glob.h>
#include <math.h>
#include <netdb.h>
#include <resolv.h>
#include <shadow.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysmacros.h>
#include <unistd.h>

/* Ours renamed, so the host's stay for comparison. */
#define setfsent t_setfsent
#define endfsent t_endfsent
#define getfsent t_getfsent
#define getfsspec t_getfsspec
#define getfsfile t_getfsfile
#define fstab t_fstab
#define glob_pattern_p t_glob_pattern_p
#define dlmopen t_dlmopen
#define gnu_dev_major t_gnu_dev_major
#define gnu_dev_minor t_gnu_dev_minor
#define gnu_dev_makedev t_gnu_dev_makedev
#define getutmp t_getutmp
#define getutmpx t_getutmpx
#define sgetspent t_sgetspent
#undef ns_msg_getflag
#define ns_msg_getflag t_ns_msg_getflag
#define ns_name_ntop t_ns_name_ntop
#define mtrace t_mtrace
#define muntrace t_muntrace
#define innetgr t_innetgr
#define rcmd t_rcmd
#define __nss_configure_lookup t___nss_configure_lookup
#define register_printf_specifier t_register_printf_specifier
#define posix_spawn_file_actions_addtcsetpgrp_np t_addtcsetpgrp_np
#define __curbrk t___curbrk
#define _mcount t__mcount
#include "../../riscos64/syscalls/ldso/riscos64/glibc_sweep.c"
/* The host's names back, for the comparisons. */
#undef setfsent
#undef endfsent
#undef getfsent
#undef getfsspec
#undef getfsfile
#undef fstab
#undef glob_pattern_p
#undef gnu_dev_major
#undef gnu_dev_minor
#undef gnu_dev_makedev
#undef sgetspent
#undef ns_msg_getflag
#undef ns_name_ntop

#define sinpi t_sinpi
#define cospi t_cospi
#define tanpi t_tanpi
#define atanpi t_atanpi
#define asinpi t_asinpi
#define acospi t_acospi
#define atan2pi t_atan2pi
#define sinpif t_sinpif
#define cospif t_cospif
#define tanpif t_tanpif
#define atanpif t_atanpif
#define asinpif t_asinpif
#define acospif t_acospif
#define atan2pif t_atan2pif
#define clog10 t_clog10
#define clog10f t_clog10f
#define clog10l t_clog10l
#define j0l t_j0l
#define j1l t_j1l
#define y0l t_y0l
#define y1l t_y1l
#define scalbl t_scalbl
#include "../../riscos64/syscalls/ldso/riscos64/glibc_mathx.c"

#define getaddrinfo_a t_getaddrinfo_a
#define gai_error t_gai_error
#define gai_cancel t_gai_cancel
#define gai_suspend t_gai_suspend
#include "../../riscos64/syscalls/ldso/riscos64/glibc_gai.c"
#undef getaddrinfo_a
#undef gai_error

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
	printf(__VA_ARGS__); printf("\n"); } } while (0)

static int same(double a, double b)
{
	if (isnan(a) || isnan(b))
		return isnan(a) && isnan(b);
	return a == b && signbit(a) == signbit(b);
}

static void test_mathx(void)
{
	/* C23's exact cases. */
	CHECK(same(t_sinpi(0.0), 0.0) && same(t_sinpi(-0.0), -0.0), "sinpi(+-0)");
	CHECK(same(t_sinpi(3.0), 0.0) && same(t_sinpi(-3.0), -0.0), "sinpi(+-3)");
	CHECK(t_sinpi(0.5) == 1.0 && t_sinpi(1.5) == -1.0 && t_sinpi(-0.5) == -1.0, "sinpi halves");
	CHECK(t_sinpi(1.0 / 6) == 0.5 || fabs(t_sinpi(1.0 / 6) - 0.5) < 1e-15, "sinpi(1/6)");
	CHECK(same(t_sinpi(1e300), 0.0) && same(t_sinpi(-1e300), -0.0), "sinpi huge");
	CHECK(isnan(t_sinpi(INFINITY)) && isnan(t_sinpi(NAN)), "sinpi inf, nan");
	CHECK(t_cospi(0.0) == 1.0 && t_cospi(1.0) == -1.0 && t_cospi(-2.0) == 1.0, "cospi integers");
	CHECK(same(t_cospi(0.5), 0.0) && same(t_cospi(-1.5), 0.0) && same(t_cospi(2.5), 0.0), "cospi halves +0");
	CHECK(t_cospi(1.0 / 3) == 0.5 || fabs(t_cospi(1.0 / 3) - 0.5) < 1e-15, "cospi(1/3)");
	CHECK(same(t_tanpi(2.0), 0.0) && same(t_tanpi(1.0), -0.0) && same(t_tanpi(-1.0), 0.0) &&
	      same(t_tanpi(-2.0), -0.0), "tanpi integers' signs");
	CHECK(t_tanpi(0.5) == INFINITY && t_tanpi(1.5) == -INFINITY && t_tanpi(-0.5) == -INFINITY &&
	      t_tanpi(-1.5) == INFINITY, "tanpi poles");
	CHECK(t_tanpi(0.25) == 1.0 && t_tanpi(-0.25) == -1.0 && t_tanpi(0.75) == -1.0, "tanpi quarters");
	/* Against the plain functions, over a sweep of arguments. */
	double worst = 0;
	for (double x = -7.3; x < 7.3; x += 0.0137) {
		double e1 = fabs(t_sinpi(x) - sin(M_PI * x));
		double e2 = fabs(t_cospi(x) - cos(M_PI * x));
		if (e1 > worst) worst = e1;
		if (e2 > worst) worst = e2;
		double t = tan(M_PI * x);
		if (fabs(t) < 10) {
			double e3 = fabs(t_tanpi(x) - t) / (1 + fabs(t));
			if (e3 > worst) worst = e3;
		}
	}
	CHECK(worst < 1e-13, "sinpi/cospi/tanpi against sin/cos/tan(pi x): worst %g", worst);
	CHECK(fabs(t_atanpi(1.0) - 0.25) < 1e-16 && fabs(t_asinpi(1.0) - 0.5) < 1e-16 &&
	      fabs(t_acospi(-1.0) - 1.0) < 1e-16 && fabs(t_atan2pi(1.0, -1.0) - 0.75) < 1e-16, "the inverse ones");
	CHECK(fabsf(t_sinpif(0.5f) - 1.0f) == 0 && fabsf(t_cospif(1.0f) + 1.0f) == 0, "float forms");
	double complex z = t_clog10(100.0 + 0.0 * I);
	CHECK(fabs(creal(z) - 2.0) < 1e-15 && cimag(z) == 0.0, "clog10(100)");
	z = t_clog10(-1.0 + 0.0 * I);
	CHECK(fabs(creal(z)) < 1e-15 && fabs(cimag(z) - M_PI / M_LN10) < 1e-15, "clog10(-1)");
	CHECK(fabsl(t_j0l(1.5L) - j0(1.5)) < 1e-15L && fabsl(t_y1l(2.0L) - y1(2.0)) < 1e-15L, "Bessel long double");
	CHECK(t_scalbl(3.0L, 4.0L) == 48.0L && t_scalbl(48.0L, -4.0L) == 3.0L, "scalbl");
	CHECK(isnan((double)t_scalbl(1.0L, 0.5L)) && isinf((double)t_scalbl(1.0L, INFINITY)) &&
	      t_scalbl(1.0L, -INFINITY) == 0.0L, "scalbl non-integers and infinities");
}

static void test_sweep(void)
{
	static const char *pats[] = { "abc", "a*c", "a?c", "a[bc]", "a[bc", "a\\*c", "a]b", "\\[x]", "x\\", "", 0 };
	for (int i = 0; pats[i]; i++)
		for (int q = 0; q < 2; q++)
			CHECK(!!t_glob_pattern_p(pats[i], q) == !!glob_pattern_p(pats[i], q),
			      "glob_pattern_p(\"%s\", %d): ours %d, glibc %d", pats[i], q,
			      t_glob_pattern_p(pats[i], q), glob_pattern_p(pats[i], q));

	static const unsigned long long devs[] = { 0, 0x801, 0xfff00ff, 0x123456789abcdefull, ~0ull };
	for (int i = 0; i < 5; i++) {
		CHECK(t_gnu_dev_major(devs[i]) == gnu_dev_major(devs[i]), "major of %llx", devs[i]);
		CHECK(t_gnu_dev_minor(devs[i]) == gnu_dev_minor(devs[i]), "minor of %llx", devs[i]);
	}
	CHECK(t_gnu_dev_makedev(0x12345, 0x6789a) == gnu_dev_makedev(0x12345, 0x6789a), "makedev");

	static const char *lines[] = { "andy:$6$salt$hash:19000:0:99999:7:::", "root:*:18000::::::",
	                               "u:x:1:2:3:4:5:6:7\n", 0 };
	for (int i = 0; lines[i]; i++) {
		struct spwd a = *t_sgetspent(lines[i]);
		struct spwd *b = sgetspent(lines[i]);
		CHECK(b && !strcmp(a.sp_namp, b->sp_namp) && !strcmp(a.sp_pwdp, b->sp_pwdp) &&
		      a.sp_lstchg == b->sp_lstchg && a.sp_min == b->sp_min && a.sp_max == b->sp_max &&
		      a.sp_warn == b->sp_warn && a.sp_inact == b->sp_inact && a.sp_expire == b->sp_expire &&
		      a.sp_flag == b->sp_flag, "sgetspent(\"%s\")", lines[i]);
	}

	static const unsigned char n1[] = "\3www\7example\3com", root[] = "", n3[] = "\4a.b;\2\1\377";
	const unsigned char *names[] = { n1, root, n3 };
	for (int i = 0; i < 3; i++) {
		char a[256], b[256];
		int ra = t_ns_name_ntop(names[i], a, sizeof a), rb = ns_name_ntop(names[i], b, sizeof b);
		CHECK(ra == rb && !strcmp(a, b), "ns_name_ntop %d: ours %d \"%s\", glibc %d \"%s\"", i, ra, a, rb, b);
	}
	char tiny[4];
	CHECK(t_ns_name_ntop(n1, tiny, sizeof tiny) == -1 && errno == EMSGSIZE, "ns_name_ntop too small");

	unsigned char msg[12] = { 0x12, 0x34, 0x85, 0xa3, 0, 0, 0, 0, 0, 0, 0, 0 };
	ns_msg h;
	CHECK(ns_initparse(msg, sizeof msg, &h) == 0, "ns_initparse");
	for (int f = 0; f < 10; f++)
		CHECK(t_ns_msg_getflag(h, f) == ns_msg_getflag(h, f), "ns_msg_getflag %d", f);

	/* The fstab walk against glibc's over the host's /etc/fstab. */
	if (setfsent() && t_setfsent()) {
		struct fstab *b;
		int n = 0;
		while ((b = getfsent())) {
			struct t_fstab *a = t_getfsent();
			CHECK(a && !strcmp(a->fs_spec, b->fs_spec) && !strcmp(a->fs_file, b->fs_file) &&
			      !strcmp(a->fs_vfstype, b->fs_vfstype) && !strcmp(a->fs_type, b->fs_type) &&
			      a->fs_freq == b->fs_freq && a->fs_passno == b->fs_passno, "fstab entry %d", n);
			if (!a)
				break;
			n++;
		}
		CHECK(!t_getfsent(), "fstab: ours has more entries");
		endfsent();
		t_endfsent();
		printf("fstab: %d entries agree\n", n);
	}
	CHECK(t_dlmopen(-1, 0, RTLD_NOW) != 0, "dlmopen of the program");
	CHECK(t_innetgr("g", "h", "u", "d") == 0 && t_rcmd(0, 0, 0, 0, 0, 0) == -1 && errno == ENOSYS, "innetgr, rcmd");
	CHECK(t_register_printf_specifier('W', 0, 0) == -1, "register_printf_specifier");
}

static volatile sig_atomic_t notified;
static void on_done(union sigval v) { notified = v.sival_int; }

static void test_gai(void)
{
	struct addrinfo hint = { .ai_flags = AI_NUMERICHOST | AI_NUMERICSERV, .ai_family = AF_INET,
	                         .ai_socktype = SOCK_STREAM };
	struct gaicb a = { .ar_name = "127.0.0.1", .ar_service = "80", .ar_request = &hint };
	struct gaicb b = { .ar_name = "not an address", .ar_service = "80", .ar_request = &hint };
	struct gaicb *list[] = { &a, &b };
	CHECK(t_getaddrinfo_a(GAI_WAIT, list, 2, 0) == 0, "GAI_WAIT");
	CHECK(t_gai_error(&a) == 0 && a.ar_result && a.ar_result->ai_family == AF_INET, "GAI_WAIT result");
	struct addrinfo *r;
	int want = getaddrinfo(b.ar_name, b.ar_service, &hint, &r);
	CHECK(t_gai_error(&b) == want && want != 0, "GAI_WAIT failure: ours %d, getaddrinfo %d", t_gai_error(&b), want);
	CHECK(t_gai_cancel(&a) == EAI_ALLDONE, "gai_cancel of a finished one");
	freeaddrinfo(a.ar_result);

	struct sigevent ev = { .sigev_notify = SIGEV_THREAD, .sigev_notify_function = on_done,
	                       .sigev_value.sival_int = 42 };
	CHECK(t_getaddrinfo_a(GAI_NOWAIT, list, 2, &ev) == 0, "GAI_NOWAIT");
	const struct gaicb *wait1[] = { &a };
	struct timespec ts = { 5, 0 };
	CHECK(t_gai_suspend(wait1, 1, &ts) == 0, "gai_suspend");
	CHECK(t_gai_error(&a) == 0, "GAI_NOWAIT result");
	for (int i = 0; i < 500 && notified != 42; i++)
		usleep(10000);
	CHECK(notified == 42, "SIGEV_THREAD notification");
	const struct gaicb *none[] = { 0 };
	CHECK(t_gai_suspend(none, 1, &ts) == EAI_ALLDONE, "gai_suspend of nothing");
	freeaddrinfo(a.ar_result);

	/* Agreement with the host glibc's own. */
	struct gaicb c = { .ar_name = "127.0.0.1", .ar_service = "80", .ar_request = &hint };
	struct gaicb *lc[] = { &c };
	CHECK(getaddrinfo_a(GAI_WAIT, lc, 1, 0) == 0 && gai_error(&c) == 0, "glibc's own");
	freeaddrinfo(c.ar_result);
}

int main(void)
{
	test_mathx();
	test_sweep();
	test_gai();
	printf("sweeptest: %d checks, %d failed\n", checks, fails);
	return fails != 0;
}
