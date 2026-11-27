/* libt_tlsdep.so, for t_dltls: thread-local data reached by initial-exec
 * code, its own and t_tlsplug's (as libgomp's is by VLC's plug-ins), so
 * the library is DF_STATIC_TLS and needs the loader's static TLS surplus
 * when it comes in by dlopen. */
#define IE __attribute__((tls_model("initial-exec")))

__thread int dep_value IE = 42;
__thread unsigned char dep_zero[96] IE;

int dep_get(void)
{
	return dep_value;
}
