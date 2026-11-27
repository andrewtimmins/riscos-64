/* RiscOS-64: musl's system calls are calls of a function, not SVCs.
 *
 * On Linux each __syscallN is an SVC with the call's number in X8.  On
 * RiscOS-64 an SVC is a SWI, with the SWI's number in X10
 * (Doc.Interface.ABI, "SWIs"), and there is no Linux system-call table in
 * the kernel.  So every call goes to __riscos_syscall (src/riscos), which
 * does what Linux would with the kernel's own SWIs (OS_Descriptor,
 * OS_Path, OS_VM, OS_Thread, OS_Futex, OS_Signal, OS_Clock, OS_Process)
 * and the Internet module's, and answers -ENOSYS for what it does not
 * do.  The numbers stay Linux's AArch64 ones (bits/syscall.h), so the
 * rest of musl is unchanged.  Its answer is Linux's: the result, or
 * -errno. */

#define __SYSCALL_LL_E(x) (x)
#define __SYSCALL_LL_O(x) (x)

hidden long __riscos_syscall(long, long, long, long, long, long, long);

static inline long __syscall0(long n)
{
	return __riscos_syscall(n, 0, 0, 0, 0, 0, 0);
}

static inline long __syscall1(long n, long a)
{
	return __riscos_syscall(n, a, 0, 0, 0, 0, 0);
}

static inline long __syscall2(long n, long a, long b)
{
	return __riscos_syscall(n, a, b, 0, 0, 0, 0);
}

static inline long __syscall3(long n, long a, long b, long c)
{
	return __riscos_syscall(n, a, b, c, 0, 0, 0);
}

static inline long __syscall4(long n, long a, long b, long c, long d)
{
	return __riscos_syscall(n, a, b, c, d, 0, 0);
}

static inline long __syscall5(long n, long a, long b, long c, long d, long e)
{
	return __riscos_syscall(n, a, b, c, d, e, 0);
}

static inline long __syscall6(long n, long a, long b, long c, long d, long e, long f)
{
	return __riscos_syscall(n, a, b, c, d, e, f);
}

/* No vDSO: clock_gettime reads the clock page (OS_Clock 9) in src/riscos
 * sys_time.c, or makes OS_Clock 0 through the call above. */

#define IPC_64 0
