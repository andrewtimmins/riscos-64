#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ucontext.h>
static void h(int sig, siginfo_t *si, void *ctx)
{
	ucontext_t *uc = ctx;
	char b[512];
	int n = snprintf(b, sizeof b, "SEGV: sig %d addr %p pc %llx lr %llx sp %llx x0 %llx x1 %llx x2 %llx x3 %llx\n",
		sig, si->si_addr, (unsigned long long)uc->uc_mcontext.pc,
		(unsigned long long)uc->uc_mcontext.regs[30], (unsigned long long)uc->uc_mcontext.sp,
		(unsigned long long)uc->uc_mcontext.regs[0], (unsigned long long)uc->uc_mcontext.regs[1],
		(unsigned long long)uc->uc_mcontext.regs[2], (unsigned long long)uc->uc_mcontext.regs[3]);
	write(2, b, n);
	unsigned long long *fp = (unsigned long long *)uc->uc_mcontext.regs[29];
	for (int i = 0; i < 16 && fp; i++) {
		n = snprintf(b, sizeof b, "  frame %d: %llx\n", i, fp[1]);
		write(2, b, n);
		fp = (unsigned long long *)fp[0];
	}
	n = snprintf(b, sizeof b, "main at %p\n", (void *)h);
	write(2, b, n);
	_exit(139);
}
__attribute__((constructor)) static void segv_init(void)
{
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_sigaction = h;
	sa.sa_flags = SA_SIGINFO;
	sigaction(SIGSEGV, &sa, NULL);
	sigaction(SIGBUS, &sa, NULL);
	sigaction(SIGILL, &sa, NULL);
	setvbuf(stdout, NULL, _IONBF, 0);
}
#include <errno.h>
#include <sys/syscall.h>
int mincore(void *addr, size_t len, unsigned char *vec)
{
	if ((unsigned long)addr < 0x8000ul) { errno = ENOMEM; return -1; }
	return syscall(SYS_mincore, addr, len, vec);
}
