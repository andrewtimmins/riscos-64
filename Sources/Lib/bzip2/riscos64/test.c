/* Upstream's "make test" (Makefile, test:) without a shell: each of its
 * six runs of bzip2 is upstream's bzip2.c's main in a child with standard
 * input and output on the files the Makefile redirects to, then its six
 * cmp lines.  Run in the directory holding sample1-3.ref and .bz2. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#undef main
#define main bzip2_main
#include "bzip2.c"
#undef main

static int run(const char *flag, const char *in, const char *out)
{
	pid_t child;
	int status;

	fflush(stdout);
	child = fork();

	if (child == 0) {
		char *argv[] = { "bzip2", (char *)flag, NULL };
		int i = open(in, O_RDONLY), o = open(out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (i < 0 || o < 0) _exit(99);
		dup2(i, 0); dup2(o, 1); close(i); close(o);
		_exit(bzip2_main(2, argv));
	}
	if (child < 0 || waitpid(child, &status, 0) != child) return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : 128;
}

static int same(const char *a, const char *b)
{
	FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
	int ca, cb, ok = fa && fb;
	long n = 0;

	while (ok) {
		ca = getc(fa); cb = getc(fb);
		if (ca != cb) { ok = 0; break; }
		if (ca == EOF) break;
		n++;
	}
	if (fa) fclose(fa);
	if (fb) fclose(fb);
	printf("cmp %s %s: %s (%ld bytes)\n", a, b, ok ? "same" : "DIFFER", n);
	return ok;
}

int port_main(int argc, char **argv);
int port_main(int argc, char **argv)
{
	static const struct { const char *flag, *in, *out; } runs[] = {
		{ "-1", "sample1.ref", "sample1.rb2" }, { "-2", "sample2.ref", "sample2.rb2" },
		{ "-3", "sample3.ref", "sample3.rb2" }, { "-d", "sample1.bz2", "sample1.tst" },
		{ "-d", "sample2.bz2", "sample2.tst" }, { "-ds", "sample3.bz2", "sample3.tst" },
	};
	int bad = 0;

	(void)argc; (void)argv;

	for (unsigned i = 0; i < sizeof runs / sizeof runs[0]; i++) {
		int rc = run(runs[i].flag, runs[i].in, runs[i].out);
		printf("bzip2 %s < %s > %s: exit %d\n", runs[i].flag, runs[i].in, runs[i].out, rc);
		bad |= rc != 0;
	}
	bad |= !same("sample1.bz2", "sample1.rb2");
	bad |= !same("sample2.bz2", "sample2.rb2");
	bad |= !same("sample3.bz2", "sample3.rb2");
	bad |= !same("sample1.tst", "sample1.ref");
	bad |= !same("sample2.tst", "sample2.ref");
	bad |= !same("sample3.tst", "sample3.ref");
	return bad;
}
