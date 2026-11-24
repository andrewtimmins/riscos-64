/* t_glibc2: the glibc names added 24/11/2026 (tglibc2), in a program
 * built as Debian builds one (test/glibc/mkglibctest; glibc's own
 * headers and macros), to run on CLib's glibc front door on the board:
 * coroutines on makecontext and swapcontext (callee-saved and FP
 * registers kept), obstacks through obstack.h's macros, an fts64 walk,
 * the reentrant resolver, GNU regex, random_r, getpwent_r, the mount
 * API's ENOSYS, preadv64v2.  Each check prints "ok" or "FAIL"; the exit
 * status is the number of failures. */

#define _GNU_SOURCE
#define _LARGEFILE64_SOURCE
#include <stdlib.h>
#include <arpa/nameser.h>
#include <errno.h>
#include <fcntl.h>
#include <fts.h>
#include <netinet/in.h>
#include <obstack.h>
#include <pwd.h>
#include <regex.h>
#include <resolv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <unistd.h>

static int failures;

static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	if (!ok) failures++;
}

/* --- contexts: a generator handing values back and forth. */
static ucontext_t main_uc, gen_uc, done_uc;
static volatile long handed;
static volatile int finished;

static void generator(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j)
{
	/* Ten arguments: eight in registers, two on the new stack. */
	long sum = a + b + c + d + e + f + g + h + i + j;
	double x = 1.5;
	for (int k = 0; k < 5; k++) {
		handed = sum + k;
		x *= 2;
		swapcontext(&gen_uc, &main_uc);
	}
	handed = (long)x;               /* 48 if FP state survived */
}

static void on_done(void)
{
	finished = 1;
	setcontext(&main_uc);
}

#define obstack_chunk_alloc malloc
#define obstack_chunk_free free

int main(void)
{
	/* contexts */
	{
		static char stack[64 * 1024], stack2[16 * 1024];
		volatile double kept = 3.25;        /* in a callee-saved FP register, likely */
		volatile int got[5], n = 0, ok = 1;
		check(getcontext(&gen_uc) == 0, "getcontext");
		getcontext(&done_uc);
		done_uc.uc_stack.ss_sp = stack2;
		done_uc.uc_stack.ss_size = sizeof stack2;
		done_uc.uc_link = 0;
		makecontext(&done_uc, on_done, 0);
		gen_uc.uc_stack.ss_sp = stack;
		gen_uc.uc_stack.ss_size = sizeof stack;
		gen_uc.uc_link = &done_uc;
		makecontext(&gen_uc, (void (*)(void))generator, 10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10);
		while (!finished && n < 10) {
			swapcontext(&main_uc, &gen_uc);
			if (n < 5) got[n] = handed;
			n++;
		}
		for (int k = 0; k < 5; k++)
			ok &= got[k] == 55 + k;
		check(ok, "makecontext with ten arguments, swapcontext back and forth");
		check(finished && n == 6 && handed == 48, "the function's return resumed uc_link (on_done), FP state kept");
		check(kept == 3.25, "the caller's variables survived");
	}
	/* obstacks */
	{
		struct obstack ob;
		char *a, *s;
		int ok = 1;
		obstack_init(&ob);
		a = obstack_alloc(&ob, 100);
		memset(a, 'x', 100);
		for (int i = 0; i < 2000; i++)
			obstack_printf(&ob, "%d,", i % 10);
		obstack_1grow(&ob, 0);
		s = obstack_finish(&ob);
		for (int i = 0; i < 2000 && ok; i++)
			ok = s[2 * i] == '0' + i % 10 && s[2 * i + 1] == ',';
		check(ok && strlen(s) == 4000, "obstack_printf and obstack_finish: a 4000-byte object");
		check(obstack_memory_used(&ob) > 4000 && a[99] == 'x', "obstack_memory_used; earlier object intact");
		obstack_free(&ob, a);
		check(obstack_object_size(&ob) == 0 && obstack_base(&ob) == a, "obstack_free back to the first object");
		obstack_free(&ob, NULL);
	}
	/* fts64 */
	{
		char *argv[] = { "/tmp/t_glibc2", NULL };
		FTS *f;
		FTSENT *e;
		int files = 0, dirs = 0, post = 0;
		mkdir("/tmp/t_glibc2", 0755);
		mkdir("/tmp/t_glibc2/sub", 0755);
		close(open("/tmp/t_glibc2/one", O_CREAT | O_WRONLY, 0644));
		close(open("/tmp/t_glibc2/sub/two", O_CREAT | O_WRONLY, 0644));
		f = fts_open(argv, FTS_PHYSICAL, NULL);
		while (f && (e = fts_read(f))) {
			files += e->fts_info == FTS_F;
			dirs += e->fts_info == FTS_D;
			post += e->fts_info == FTS_DP;
		}
		check(f && files == 2 && dirs == 2 && post == 2 && fts_close(f) == 0, "fts walk: two files, two directories");
		unlink("/tmp/t_glibc2/sub/two");
		unlink("/tmp/t_glibc2/one");
		rmdir("/tmp/t_glibc2/sub");
		rmdir("/tmp/t_glibc2");
	}
	/* the reentrant resolver, on the network */
	{
		struct __res_state st;
		unsigned char ans[1024];
		int r;
		memset(&st, 0, sizeof st);
		check(res_ninit(&st) == 0 && st.nscount >= 1, "res_ninit: a name server from resolv.conf");
		r = res_nsearch(&st, "deb.debian.org", C_IN, T_A, ans, sizeof ans);
		check(r > 12, "res_nsearch: an A record from the network");
		r = res_nmkquery(&st, QUERY, "debian.org", C_IN, T_MX, NULL, 0, NULL, ans, sizeof ans);
		check(r > 12 && (r = res_nsend(&st, ans, r, ans, sizeof ans)) > 12, "res_nmkquery and res_nsend: an MX query");
		check(res_hnok("www.example.org") && !res_hnok("bad_name.org"), "res_hnok");
		res_nclose(&st);
	}
	/* GNU regex */
	{
		struct re_pattern_buffer b;
		struct re_registers regs;
		const char *err;
		memset(&b, 0, sizeof b);
		memset(&regs, 0, sizeof regs);
		re_syntax_options = RE_SYNTAX_POSIX_EXTENDED;
		err = re_compile_pattern("([a-z]+)=([0-9]+)", 17, &b);
		check(!err && b.re_nsub == 2, "re_compile_pattern: two groups");
		check(re_search(&b, "set xy=42;", 10, 0, 10, &regs) == 4 && regs.start[2] == 7 && regs.end[2] == 9,
		      "re_search with registers");
		check(re_match(&b, "xy=42", 5, 0, NULL) == 5 && re_match(&b, " xy=42", 6, 0, NULL) == -1, "re_match");
	}
	/* random_r, getpwent_r, mount API, preadv64v2 */
	{
		char state[128];
		struct random_data rd;
		int32_t v1, v2;
		memset(&rd, 0, sizeof rd);
		check(initstate_r(7, state, sizeof state, &rd) == 0 && random_r(&rd, &v1) == 0 && random_r(&rd, &v2) == 0
		      && v1 != v2 && v1 >= 0, "initstate_r and random_r");
	}
	{
		struct passwd pw, *out = NULL;
		char buf[1024];
		int e;
		setpwent();
		e = getpwent_r(&pw, buf, sizeof buf, &out);
		endpwent();
		check((e == 0 && out == &pw && pw.pw_name) || (e == ENOENT && !out), "getpwent_r");
	}
	errno = 0;
	check(fsopen("tmpfs", 0) == -1 && errno == ENOSYS, "fsopen: ENOSYS");
	{
		char b[8];
		struct iovec v = { b, sizeof b };
		int fd = open("/dev/null", O_RDONLY);
		check(fd >= 0 && preadv64v2(fd, &v, 1, -1, 0) == 0, "preadv64v2");
		close(fd);
	}
	printf("t_glibc2: %d failures\n", failures);
	return failures;
}
