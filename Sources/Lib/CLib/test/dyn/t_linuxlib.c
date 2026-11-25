/* libt_linuxlib.so: a Linux-built library for t_linuxsvc (linked with a
 * GNU build-id): its own raw getpid, after dlopen. */
long linuxlib_getpid(void);
long linuxlib_getpid(void)
{
	register long x8 __asm__("x8") = 172;
	register long x0 __asm__("x0") = 0;
	__asm__ volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory");
	return x0;
}
