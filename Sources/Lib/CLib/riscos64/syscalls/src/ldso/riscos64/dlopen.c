/* musl's src/ldso/dlopen.c for RiscOS-64: a static program can dlopen
 * itself.  dlopen(NULL) gives a handle on the program, and dlsym on it (or
 * on RTLD_DEFAULT) looks the name up in the program's own exported symbols
 * (__dlsym.c, here): the .dynsym that ld makes for a static link given
 * -Wl,--export-dynamic, which riscos64.ld keeps (GModule's
 * g_module_open(NULL), and through it GtkBuilder's signal handlers and
 * lazily named types, need it).  Any other name is still refused: there is
 * no loading of libraries into a static program.  libc.so's dynamic loader
 * (ldso/dynlink.c) defines dlopen itself and replaces this weak one. */
#include <dlfcn.h>
#include "dynlink.h"

hidden const char __dl_static_self = 0;

static void *stub_dlopen(const char *file, int mode)
{
	(void)mode;
	if (!file) return (void *)&__dl_static_self;
	__dl_seterr("Dynamic loading not supported");
	return 0;
}

weak_alias(stub_dlopen, dlopen);
