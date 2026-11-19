/* t_plugin: a shared object for t_dlopen to load (Doc.Plans.UnixEnv 1.3,
 * step T1): data of each thread's own (__thread, dynamic TLS for an object
 * loaded by dlopen), a constructor, a pointer the loader relocates and
 * then makes read-only (RELRO), and a call back into libc.so. */
#include <stdio.h>
#include <string.h>

int plugin_constructed;
static __thread int counter = 5;
static const char text[] = "relocated";
const char *const plugin_pointer = text;     /* in .data.rel.ro: RELRO */

__attribute__((constructor)) static void construct(void)
{
	plugin_constructed = 42;
}

int plugin_add(int n)
{
	counter += n;
	return counter;
}

int *plugin_counter(void)
{
	return &counter;
}

int plugin_format(char *out, size_t size, int n)
{
	return snprintf(out, size, "plugin %d %s", n, plugin_pointer);
}

/* The address of the pointer, for a write that must fault. */
const char *const *plugin_pointer_address(void)
{
	return &plugin_pointer;
}

int plugin_length(const char *s)
{
	return (int)strlen(s);
}
