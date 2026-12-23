/* hwcaptest: AT_HWCAP and AT_HWCAP2 in the auxiliary vector (getauxval)
 * against what the CPU's ID registers say (read through OS_SIMD 3, the
 * kernel's own copy, since EL0 cannot read them).  Prints both words and
 * the feature names, as Linux's /proc/cpuinfo would; one line per check,
 * "ok" or "FAIL"; exit status the number of failures. */
#define _GNU_SOURCE
#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <sys/auxv.h>

static int fails;
#define CHECK(c, what) do { if (c) printf("ok   %s\n", what); \
	else { printf("FAIL %s (errno %d)\n", what, errno); fails++; } } while (0)

static const char *const names[] = {
	"fp", "asimd", "evtstrm", "aes", "pmull", "sha1", "sha2", "crc32", "atomics", "fphp",
	"asimdhp", "cpuid", "asimdrdm", "jscvt", "fcma", "lrcpc", "dcpop", "sha3", "sm3", "sm4",
	"asimddp", "sha512", "sve", "asimdfhm", "dit", "uscat", "ilrcpc", "flagm", "ssbs", "sb",
	"paca", "pacg" };
static const char *const names2[] = {
	"dcpodp", "sve2", "sveaes", "svepmull", "svebitperm", "svesha3", "svesm4", "flagm2",
	"frint", "svei8mm", "svef32mm", "svef64mm", "svebf16", "i8mm", "bf16", "dgh", "rng", "bti" };

static unsigned long swi_simd3(unsigned long *two)
{
	register unsigned long x0 __asm__("x0") = 3, x1 __asm__("x1") = 0;
	register unsigned long x10 __asm__("x10") = 0x90 | 0x20000;   /* XOS_SIMD */
	__asm__ volatile("svc #0" : "+r"(x0), "+r"(x1) : "r"(x10) : "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "memory", "cc");
	*two = x1;
	return x0;
}

/* An EL0 read of an ID register (MRS ID_AA64ISAR0_EL1), which Linux
 * emulates when it sets HWCAP_CPUID: here it is an undefined instruction,
 * SIGILL, which is why cpuid stays clear. */
static sigjmp_buf ill_jump;
static void ill_handler(int sig) { (void)sig; siglongjmp(ill_jump, 1); }

static int id_read_traps(void)
{
	struct sigaction sa = { 0 }, old;
	volatile int trapped = 0;
	unsigned long v;

	sa.sa_handler = ill_handler;
	sigaction(SIGILL, &sa, &old);
	if (sigsetjmp(ill_jump, 1) == 0)
		__asm__ volatile("mrs %0, id_aa64isar0_el1" : "=r"(v));
	else
		trapped = 1;
	sigaction(SIGILL, &old, NULL);
	return trapped;
}

int main(void)
{
	unsigned long h = getauxval(AT_HWCAP), h2 = getauxval(AT_HWCAP2), k2, k;

	printf("AT_HWCAP  &%lX:", h);
	for (unsigned i = 0; i < sizeof names / sizeof *names; i++)
		if (h & (1ul << i)) printf(" %s", names[i]);
	printf("\nAT_HWCAP2 &%lX:", h2);
	for (unsigned i = 0; i < sizeof names2 / sizeof *names2; i++)
		if (h2 & (1ul << i)) printf(" %s", names2[i]);
	printf("\n");
	k = swi_simd3(&k2);
	printf("OS_SIMD 3 &%lX &%lX\n", k, k2);
	CHECK(h != 0, "AT_HWCAP present");
	CHECK((h & 3) == 3, "AT_HWCAP has fp and asimd");
	CHECK(h == k, "AT_HWCAP is the kernel's view (OS_SIMD 3 R0)");
	CHECK(h2 == k2, "AT_HWCAP2 is the kernel's view (OS_SIMD 3 R1)");
	CHECK((h & (1ul << 11)) == 0, "no cpuid (EL0 ID register reads are not emulated)");
	CHECK(id_read_traps(), "an EL0 MRS of ID_AA64ISAR0_EL1 is SIGILL, as cpuid's absence says");
	printf("hwcaptest: %d failed\n", fails);
	return fails;
}
