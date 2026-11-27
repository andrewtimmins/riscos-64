/* t_dltls: initial-exec TLS in a library loaded by dlopen, through the
 * loader's static TLS surplus (ldso/dynlink.c, static_tls_claim), as
 * glibc allows and Debian's libraries expect (VLC's plug-ins and
 * libgomp).  Three threads are running when libt_tlsplug.so, and with it
 * libt_tlsdep.so, is loaded; each, the main thread and one made after the
 * dlopen must see the initial values and keep their own copies.  Then
 * libt_tlsbig.so, 64 KB of it, which must be refused with the clear
 * message unless GLIBC_TUNABLES=glibc.rtld.optional_static_tls gave room
 * (argv[2] "big": expect it to load).  argv[1] is the output file; the
 * libraries are beside it. */
#define _GNU_SOURCE
#include "../posix/common.h"
#include <dlfcn.h>
#include <pthread.h>

#define THREADS 3

static pthread_barrier_t loaded, checked, verified;
static int (*check)(int), (*verify)(int);
static void *(*where)(void);
static void *wheres[THREADS + 2];
static int (*big)(void);

static void *early(void *arg)
{
	int tag = (int)(long)arg, bad;
	pthread_barrier_wait(&loaded);
	bad = check(tag) << 8;
	wheres[tag] = where();
	pthread_barrier_wait(&checked);
	bad |= verify(tag);
	pthread_barrier_wait(&verified);
	return (void *)(long)bad;
}

static void *late(void *arg)
{
	int tag = (int)(long)arg, bad = check(tag) << 8;
	bad |= verify(tag);
	wheres[tag] = where();
	return (void *)(long)bad;
}

static void *big_thread(void *arg)
{
	(void)arg;
	return (void *)(long)big();
}

int main(int argc, char **argv)
{
	char path[700];
	pthread_t t[THREADS + 1];
	void *h, *r;
	int i, j, bad, expect_big = argc > 2 && !strcmp(argv[2], "big");

	test_start(argc, argv);
	pthread_barrier_init(&loaded, NULL, THREADS + 1);
	pthread_barrier_init(&checked, NULL, THREADS + 1);
	pthread_barrier_init(&verified, NULL, THREADS + 1);
	for (i = 1; i <= THREADS; i++)
		CHECK(pthread_create(&t[i], NULL, early, (void *)(long)i) == 0);

	snprintf(path, sizeof path, "%s/libt_tlsplug.so", test_dir);
	h = dlopen(path, RTLD_NOW);
	if (!h) printf("dlopen: %s\n", dlerror());
	CHECK(h != NULL);
	if (!h) return test_end("t_dltls");
	check = (int (*)(int))dlsym(h, "plug_check");
	verify = (int (*)(int))dlsym(h, "plug_verify");
	where = (void *(*)(void))dlsym(h, "plug_where");
	CHECK(check && verify && where);
	printf("dlopen with %d threads running: done\n", THREADS);

	pthread_barrier_wait(&loaded);
	bad = check(0) << 8;
	wheres[0] = where();
	pthread_barrier_wait(&checked);
	bad |= verify(0);
	pthread_barrier_wait(&verified);
	if (bad) printf("thread 0: %#x\n", bad);
	CHECK(bad == 0);
	for (i = 1; i <= THREADS; i++) {
		CHECK(pthread_join(t[i], &r) == 0);
		if (r) printf("thread %d: %#lx\n", i, (long)r);
		CHECK(r == NULL);
	}
	printf("initial values and own copies in the threads of before: done\n");

	CHECK(pthread_create(&t[0], NULL, late, (void *)(long)(THREADS + 1)) == 0);
	CHECK(pthread_join(t[0], &r) == 0);
	if (r) printf("thread %d: %#lx\n", THREADS + 1, (long)r);
	CHECK(r == NULL);
	printf("a thread made after: done\n");

	for (i = 0; i < THREADS + 2; i++)
		for (j = 0; j < i; j++)
			CHECK(wheres[i] != wheres[j]);
	printf("every thread its own copy: done\n");

	snprintf(path, sizeof path, "%s/libt_tlsbig.so", test_dir);
	h = dlopen(path, RTLD_NOW);
	if (expect_big) {
		if (!h) printf("dlopen big: %s\n", dlerror());
		CHECK(h != NULL);
		if (h) {
			big = (int (*)(void))dlsym(h, "big_first");
			CHECK(big && big() == 5);
			CHECK(pthread_create(&t[0], NULL, big_thread, NULL) == 0);
			CHECK(pthread_join(t[0], &r) == 0);
			CHECK((long)r == 5);
		}
		printf("64 KB with the surplus made larger: done\n");
	} else {
		const char *e = h ? "" : dlerror();
		CHECK(h == NULL);
		CHECK(e && strstr(e, "static TLS"));
		printf("64 KB refused: %s\n", e && strstr(e, "static TLS") ? "done" : "wrongly");
		if (e && !strstr(e, "static TLS")) printf("dlopen big: %s\n", e);
	}
	return test_end("t_dltls");
}
