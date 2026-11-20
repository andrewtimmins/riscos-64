/* dlself: a static program linked with -Wl,--export-dynamic looks its own
 * symbols up, as GModule's g_module_open(NULL) and GtkBuilder's signal
 * connection do: dlopen(NULL) gives a handle, dlsym on it and on
 * RTLD_DEFAULT finds the program's functions and data and CLib's, an
 * unknown name and another library are refused with a dlerror message,
 * and dlclose on the handle succeeds. */
#define _GNU_SOURCE
#include "common.h"
#include <dlfcn.h>

int t_dlself_counter = 41;

int t_dlself_handler(int x)
{
	return x + t_dlself_counter;
}

int main(int argc, char **argv)
{
	void *self, *p;
	int (*fn)(int);
	const char *e;

	test_start(argc, argv);
	self = dlopen(NULL, RTLD_LAZY | RTLD_GLOBAL);
	CHECK(self != NULL);
	fn = (int (*)(int))dlsym(self, "t_dlself_handler");
	CHECK(fn == t_dlself_handler);
	CHECK(fn && fn(1) == 42);
	printf("dlopen(NULL), dlsym: a function of the program, called\n");
	p = dlsym(self, "t_dlself_counter");
	CHECK(p == (void *)&t_dlself_counter);
	p = dlsym(RTLD_DEFAULT, "printf");
	CHECK(p == (void *)printf);
	printf("its data and CLib's printf, by the handle and RTLD_DEFAULT\n");
	dlerror();
	CHECK(dlsym(self, "t_dlself_no_such_symbol") == NULL);
	e = dlerror();
	CHECK(e && strstr(e, "t_dlself_no_such_symbol"));
	CHECK(dlerror() == NULL);
	CHECK(dlopen("libnosuch.so", RTLD_NOW) == NULL);
	CHECK(dlerror() != NULL);
	printf("an unknown name and another library: refused, with dlerror\n");
	CHECK(dlclose(self) == 0);
	printf("dlclose: 0\n");
	return test_end("t_dlself");
}
