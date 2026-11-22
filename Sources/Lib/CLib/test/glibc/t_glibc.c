/* t_glibc: a program built as Debian builds one (glibc's headers, -O2,
 * _FORTIFY_SOURCE=3, _GNU_SOURCE, glibc's Scrt1.o and libc_nonshared.a,
 * interpreter /lib/ld-linux-aarch64.so.1, NEEDED libc.so.6), to run on
 * CLib's glibc front door (Doc.Plans.LinuxBinaries 2).  Built by
 * test/glibc/mkglibctest from an unpacked Debian libc6-dev, which is
 * never in the tree.  Each check prints "ok" or "FAIL"; the exit status
 * is the number of failures. */

#define _GNU_SOURCE
#include <errno.h>
#include <gnu/libc-version.h>
#include <pthread.h>
#include <regex.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/single_threaded.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <time.h>
#include <unistd.h>

static int failures;

static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	if (!ok) failures++;
}

/* glibc's static recursive initialiser sets __kind at offset 16. */
static pthread_mutex_t rec = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;

static int deep(int n)
{
	volatile char pad[1024];
	pad[0] = (char)n;
	return n ? deep(n - 1) + pad[0] - (char)n : 0;
}

static void *thread_main(void *arg)
{
	(void)arg;
	/* 2 MB of stack: glibc's default thread has 8 MB. */
	return (void *)(long)(deep(2000) == 0);
}

struct guarded_rusage { struct rusage r; unsigned char guard[64]; };
struct guarded_param { struct sched_param p; unsigned char guard[64]; };
struct guarded_sysinfo { struct sysinfo s; unsigned char guard[64]; };

static int guard_intact(const unsigned char *g, size_t n)
{
	for (size_t i = 0; i < n; i++) if (g[i] != 0xA5) return 0;
	return 1;
}

int main(int argc, char **argv)
{
	char buf[64], *end;
	(void)argc;

	check(!strcmp(gnu_get_libc_version(), "2.41"), "gnu_get_libc_version");
	check(__libc_single_threaded != 0, "__libc_single_threaded before a thread");

	/* Fortify: __snprintf_chk, __strcpy_chk, __memcpy_chk, __printf_chk. */
	snprintf(buf, sizeof buf, "%s-%d", "fortify", 3);
	check(!strcmp(buf, "fortify-3"), "__snprintf_chk");
	strcpy(buf, argv[0] ? "x" : "y");
	check(buf[0] == 'x', "__strcpy_chk");

	/* C23 names: strtol and sscanf go to __isoc23_*. */
	check(strtol("0b101", &end, 0) == 5 && !*end, "__isoc23_strtol 0b101");
	check(strtoul("-0B1", 0, 2) == (unsigned long)-1, "__isoc23_strtoul -0B1");
	{
		int a = 0, b = 0;
		check(sscanf("12 34", "%d %d", &a, &b) == 2 && a == 12 && b == 34, "__isoc23_sscanf");
	}

	/* GNU strerror_r and basename. */
	check(strerror_r(ENOENT, buf, sizeof buf) != 0 && strstr(strerror_r(ENOENT, buf, sizeof buf), "No such") != 0,
	      "GNU strerror_r returns the message");
	check(!strcmp(basename("/usr/lib/"), "") && !strcmp(basename("a/b"), "b"), "GNU basename");

	/* glibc's layouts. */
	check(pthread_mutex_lock(&rec) == 0 && pthread_mutex_lock(&rec) == 0 &&
	      pthread_mutex_unlock(&rec) == 0 && pthread_mutex_unlock(&rec) == 0,
	      "PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP is recursive");
	{
		regex_t re;
		regmatch_t m[3];
		int ok = !regcomp(&re, "(a+)(b+)", REG_EXTENDED) && re.re_nsub == 2 &&
		         !regexec(&re, "xaabbb", 3, m, 0) && m[1].rm_so == 1 && m[1].rm_eo == 3 &&
		         m[2].rm_so == 3 && m[2].rm_eo == 6;
		regfree(&re);
		check(ok, "regex_t re_nsub and regmatch_t");
	}
	{
		struct guarded_rusage g;
		memset(&g, 0xA5, sizeof g);
		check(!getrusage(RUSAGE_SELF, &g.r) && guard_intact(g.guard, sizeof g.guard), "getrusage writes 144 bytes");
	}
	{
		struct guarded_param g;
		int policy;
		memset(&g, 0xA5, sizeof g);
		check(!pthread_getschedparam(pthread_self(), &policy, &g.p) && guard_intact(g.guard, sizeof g.guard),
		      "pthread_getschedparam writes 4 bytes");
	}
	{
		struct guarded_sysinfo g;
		memset(&g, 0xA5, sizeof g);
		check(!sysinfo(&g.s) && guard_intact(g.guard, sizeof g.guard), "sysinfo writes 112 bytes");
	}

	/* Large-file names. */
	{
		struct stat64 st;
		FILE *f = fopen64(argv[0], "r");
		int c = f ? getc_unlocked(f) : EOF;     /* inlined: reads _IO_read_ptr */
		check(f && c == 0x7f && !stat64(argv[0], &st) && st.st_size > 0, "fopen64, stat64, inline getc_unlocked");
		if (f) fclose(f);
	}

	/* Threads: the default stack, __libc_single_threaded, clockwait. */
	{
		pthread_t t;
		void *r = 0;
		check(!pthread_create(&t, 0, thread_main, 0) && !pthread_join(t, &r) && r, "8 MB default thread stack");
		check(__libc_single_threaded == 0, "__libc_single_threaded after a thread");
	}
	{
		pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
		pthread_cond_t c = PTHREAD_COND_INITIALIZER;
		struct timespec ts;
		clock_gettime(CLOCK_MONOTONIC, &ts);
		ts.tv_nsec += 20000000;
		if (ts.tv_nsec >= 1000000000) { ts.tv_nsec -= 1000000000; ts.tv_sec++; }
		pthread_mutex_lock(&m);
		check(pthread_cond_clockwait(&c, &m, CLOCK_MONOTONIC, &ts) == ETIMEDOUT, "pthread_cond_clockwait times out");
		pthread_mutex_unlock(&m);
	}

	putc_unlocked('\n', stdout);                     /* inlined: takes __overflow */
	printf("%d failures\n", failures);
	return failures;
}
