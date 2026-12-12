/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* crash.c: linked into the board test programs (glgears, cscap): a
 * SIGSEGV, SIGBUS or SIGILL prints the fault address, pc, lr and the
 * frame-pointer chain to stderr (map them with addr2line on the unstripped
 * program); and mincore answers ENOMEM below application space, as CLib
 * does from 832c77ad3, for programs linked with an older CLib. */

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
