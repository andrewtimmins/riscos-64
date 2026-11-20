/* musl's src/ldso/dlclose.c for RiscOS-64: closing a static program's
 * handle on itself (dlopen.c in src/ldso/riscos64) succeeds; anything
 * else is musl's (libc.so's loader checks the handle). */
#include <dlfcn.h>
#include "dynlink.h"

extern hidden const char __dl_static_self;

int dlclose(void *p)
{
	if (p == (void *)&__dl_static_self) return 0;
	return __dl_invalid_handle(p);
}
