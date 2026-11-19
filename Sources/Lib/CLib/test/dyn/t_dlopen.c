/* t_dlopen: dynamic linking on RiscOS-64 (Doc.Plans.UnixEnv 1, steps L1
 * and T1).  Built with riscos64-dynamic.specs, so it is itself a dynamic
 * program, started in /lib/ld-musl-aarch64.so.1 (libc.so).  It checks:
 * that it was (AT_BASE, and printf in libc.so); dlopen of a plug-in by
 * path, its constructor, dlsym, its __thread data in this thread and a
 * new one; a call back into libc.so; RELRO: the loader made the
 * plug-in's relocated pointer read-only, so a write to it faults; fork
 * after dlopen; dlopen of what is not there, and dlsym of a name not
 * there; and a program of its own library, found through
 * LD_LIBRARY_PATH (t_dynlib).  argv[1] is the output file; the plug-in
 * and t_dynlib are beside it. */
#define _GNU_SOURCE
#include "../posix/common.h"
#include <dlfcn.h>
#include <errno.h>
#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <sys/auxv.h>
#include <sys/wait.h>

extern char **environ;

static int (*add)(int);
static int *(*counter)(void);

static void *thread(void *arg)
{
	(void)arg;
	/* A new thread's copy starts from the initial value. */
	return (void *)(long)(add(1) == 6 && *counter() == 6);
}

static int count_objects(struct dl_phdr_info *info, size_t size, void *data)
{
	(void)info; (void)size;
	(*(int *)data)++;
	return 0;
}

int main(int argc, char **argv)
{
	char path[700], dir[512], line[64];
	void *h, *again;
	Dl_info about;
	pthread_t t;
	void *ok = NULL;
	int (*format)(char *, size_t, int);
	const char *const *(*pointer_address)(void);
	int *constructed, status, objects = 0;
	pid_t child;

	test_start(argc, argv);
	snprintf(dir, sizeof dir, "%s", test_dir);

	/* Itself dynamic: entered in the interpreter, and printf is libc.so's. */
	CHECK(getauxval(AT_BASE) != 0);
	CHECK(dladdr((void *)printf, &about) != 0 && about.dli_fbase == (void *)getauxval(AT_BASE));
	printf("dynamic: done\n");

	snprintf(path, sizeof path, "%s/libt_plugin.so", dir);
	h = dlopen(path, RTLD_NOW);
	if (!h) printf("dlopen: %s\n", dlerror());
	CHECK(h != NULL);
	if (!h) return test_end("t_dlopen");
	constructed = dlsym(h, "plugin_constructed");
	CHECK(constructed != NULL && *constructed == 42);
	add = (int (*)(int))dlsym(h, "plugin_add");
	counter = (int *(*)(void))dlsym(h, "plugin_counter");
	format = (int (*)(char *, size_t, int))dlsym(h, "plugin_format");
	pointer_address = (const char *const *(*)(void))dlsym(h, "plugin_pointer_address");
	CHECK(add && counter && format && pointer_address);
	if (!add || !counter || !format || !pointer_address) return test_end("t_dlopen");
	printf("dlopen: done\n");

	/* Dynamic TLS: this thread's, then a new thread's from the start. */
	CHECK(add(10) == 15 && *counter() == 15);
	CHECK(pthread_create(&t, NULL, thread, NULL) == 0 && pthread_join(t, &ok) == 0 && ok);
	CHECK(*counter() == 15);
	printf("tls: done\n");

	/* Back into libc.so, through a pointer the loader relocated. */
	CHECK(format(line, sizeof line, 3) > 0 && strcmp(line, "plugin 3 relocated") == 0);
	CHECK(dladdr((void *)add, &about) != 0 && strstr(about.dli_fname, "libt_plugin.so") != NULL);
	dl_iterate_phdr(count_objects, &objects);
	CHECK(objects >= 3);                   /* the program, libc.so, the plug-in */
	printf("symbols: done\n");

	/* RELRO: the relocated pointer is read-only once loaded, so a write
	 * in a child faults (SIGSEGV), and the child after a fork still has
	 * the plug-in, its constructor's work and its own copy of the data. */
	child = fork();
	if (child == 0) {
		*(const char **)pointer_address() = "written";
		_exit(0);
	}
	CHECK(child > 0 && waitpid(child, &status, 0) == child && WIFSIGNALED(status) &&
	      WTERMSIG(status) == SIGSEGV);
	child = fork();
	if (child == 0) _exit(add(1) == 16 && *constructed == 42 ? 0 : 1);
	CHECK(child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) &&
	      WEXITSTATUS(status) == 0);
	CHECK(*counter() == 15);
	printf("fork: done\n");

	/* Loaded once: a second dlopen is the same handle. */
	again = dlopen(path, RTLD_NOW);
	CHECK(again == h);
	CHECK(dlclose(again) == 0);
	/* What is not there. */
	snprintf(path, sizeof path, "%s/libt_absent.so", dir);
	CHECK(dlopen(path, RTLD_NOW) == NULL && dlerror() != NULL);
	CHECK(dlsym(h, "plugin_absent") == NULL && dlerror() != NULL);
	CHECK(dlclose(h) == 0);
	printf("errors: done\n");

	/* A program with a library of its own, found through LD_LIBRARY_PATH. */
	{
		char program[600], env_path[620];
		char *child_argv[] = { program, NULL };
		char *child_env[] = { env_path, NULL };
		snprintf(program, sizeof program, "%s/t_dynlib", dir);
		snprintf(env_path, sizeof env_path, "LD_LIBRARY_PATH=%s", dir);
		CHECK(posix_spawn(&child, program, NULL, NULL, child_argv, child_env) == 0);
		CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) &&
		      WEXITSTATUS(status) == 0);
	}
	printf("needed: done\n");

	return test_end("t_dlopen");
}
