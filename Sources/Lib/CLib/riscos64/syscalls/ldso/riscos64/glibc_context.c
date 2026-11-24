/* glibc's front door: getcontext, setcontext, makecontext, swapcontext
 * (ucontext.h), in glibc's AArch64 ucontext_t, which is the kernel's
 * signal frame layout and musl's (signals-are-linux-shaped).  Firefox's
 * crash reporter describes a thread with getcontext; MLT (Shotcut) and
 * Krita run coroutines on makecontext and swapcontext (Doc.Plans.
 * DebianApps-Compat 3).
 *
 * Saved: x19-x29 (callee-saved), x30 as the return address and as the
 * PC, the stack pointer, the signal mask, and an FP/SIMD record
 * (fpsimd_context: FPSR, FPCR and q0-q31) in __reserved, followed by the
 * zero record that ends the list, as the kernel and glibc write it.  x18
 * is the CPU's (Doc.Interface.ABI, "Registers"): never read or written
 * here; its slot is stored as zero.  Restored by setcontext: x0-x7 (a
 * makecontext's arguments), x19-x30, the FP record if present, the stack
 * pointer, the mask, then a branch to the PC.  Written from glibc's
 * manual and the published layout; nothing of glibc's code.  In libc.so
 * only (ldso/riscos64). */

#define _GNU_SOURCE
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

_Static_assert(offsetof(ucontext_t, uc_link) == 8, "ucontext_t layout");
_Static_assert(offsetof(ucontext_t, uc_stack) == 16, "ucontext_t layout");
_Static_assert(offsetof(ucontext_t, uc_sigmask) == 40, "ucontext_t layout");
_Static_assert(offsetof(ucontext_t, uc_mcontext) == 176, "ucontext_t layout");
_Static_assert(offsetof(mcontext_t, regs) == 8, "mcontext_t layout");
_Static_assert(offsetof(mcontext_t, sp) == 256, "mcontext_t layout");
_Static_assert(offsetof(mcontext_t, pc) == 264, "mcontext_t layout");
_Static_assert(offsetof(mcontext_t, __reserved) == 288, "mcontext_t layout");
_Static_assert(sizeof(ucontext_t) == 4560, "ucontext_t layout");

/* Offsets in ucontext_t, for the assembler below. */
#define UC_SIGMASK  40
#define UC_REGS     184             /* 176 + 8: regs[0] */
#define UC_SP       432             /* 176 + 256 */
#define UC_PC       440             /* 176 + 264 */
#define UC_PSTATE   448
#define UC_FP       464             /* 176 + 288: __reserved */
#define FPSIMD_MAGIC 0x46508001
#define FPSIMD_SIZE  528            /* header 8, fpsr 4, fpcr 4, 32 x 16 */

#define S_(x) #x
#define S(x) S_(x)

/* The part common to getcontext and swapcontext: x0 the ucontext_t; the
 * callee-saved registers, the stack, x30 as PC, and the FP record. x1
 * and x2 are used. */
#define SAVE \
	"	str	xzr, [x0, #" S(UC_REGS) "]\n"            /* resumes with 0 */ \
	"	str	xzr, [x0, #" S(UC_REGS) " + 18*8]\n"     /* x18: not ours */ \
	"	stp	x19, x20, [x0, #" S(UC_REGS) " + 19*8]\n" \
	"	stp	x21, x22, [x0, #" S(UC_REGS) " + 21*8]\n" \
	"	stp	x23, x24, [x0, #" S(UC_REGS) " + 23*8]\n" \
	"	stp	x25, x26, [x0, #" S(UC_REGS) " + 25*8]\n" \
	"	stp	x27, x28, [x0, #" S(UC_REGS) " + 27*8]\n" \
	"	stp	x29, x30, [x0, #" S(UC_REGS) " + 29*8]\n" \
	"	mov	x1, sp\n" \
	"	stp	x1, x30, [x0, #" S(UC_SP) "]\n" \
	"	str	xzr, [x0, #" S(UC_PSTATE) "]\n" \
	"	str	xzr, [x0, #176]\n"                       /* fault_address */ \
	"	add	x1, x0, #" S(UC_FP) "\n" \
	"	movz	w2, #0x8001\n" \
	"	movk	w2, #0x4650, lsl #16\n" \
	"	str	w2, [x1]\n" \
	"	mov	w2, #" S(FPSIMD_SIZE) "\n" \
	"	str	w2, [x1, #4]\n" \
	"	mrs	x2, fpsr\n" \
	"	str	w2, [x1, #8]\n" \
	"	mrs	x2, fpcr\n" \
	"	str	w2, [x1, #12]\n" \
	"	add	x1, x1, #16\n" \
	"	stp	q0, q1, [x1, #0]\n" \
	"	stp	q2, q3, [x1, #32]\n" \
	"	stp	q4, q5, [x1, #64]\n" \
	"	stp	q6, q7, [x1, #96]\n" \
	"	stp	q8, q9, [x1, #128]\n" \
	"	stp	q10, q11, [x1, #160]\n" \
	"	stp	q12, q13, [x1, #192]\n" \
	"	stp	q14, q15, [x1, #224]\n" \
	"	stp	q16, q17, [x1, #256]\n" \
	"	stp	q18, q19, [x1, #288]\n" \
	"	stp	q20, q21, [x1, #320]\n" \
	"	stp	q22, q23, [x1, #352]\n" \
	"	stp	q24, q25, [x1, #384]\n" \
	"	stp	q26, q27, [x1, #416]\n" \
	"	stp	q28, q29, [x1, #448]\n" \
	"	stp	q30, q31, [x1, #480]\n" \
	"	add	x1, x1, #512\n" \
	"	stp	xzr, xzr, [x1]\n"                       /* the end record */

int glibc_context_fields(ucontext_t *u);
int glibc_context_fields(ucontext_t *u)
{
	u->uc_flags = 0;
	u->uc_link = 0;
	u->uc_stack.ss_sp = 0;
	u->uc_stack.ss_flags = 0;
	u->uc_stack.ss_size = 0;
	return pthread_sigmask(SIG_BLOCK, 0, &u->uc_sigmask) ? -1 : 0;
}

__asm__(
	".text\n"
	".global getcontext\n"
	".type getcontext, %function\n"
	".p2align 2\n"
	"getcontext:\n"
	SAVE
	"	b	glibc_context_fields\n"
	".size getcontext, . - getcontext\n");

/* glibc_context_resume: x0 the ucontext_t, its mask already set. */
__asm__(
	".text\n"
	".type glibc_context_resume, %function\n"
	".p2align 2\n"
	"glibc_context_resume:\n"
	"	add	x1, x0, #" S(UC_FP) "\n"
	"	ldr	w2, [x1]\n"
	"	movz	w3, #0x8001\n"
	"	movk	w3, #0x4650, lsl #16\n"
	"	cmp	w2, w3\n"
	"	b.ne	1f\n"
	"	ldr	w2, [x1, #8]\n"
	"	msr	fpsr, x2\n"
	"	ldr	w2, [x1, #12]\n"
	"	msr	fpcr, x2\n"
	"	add	x1, x1, #16\n"
	"	ldp	q0, q1, [x1, #0]\n"
	"	ldp	q2, q3, [x1, #32]\n"
	"	ldp	q4, q5, [x1, #64]\n"
	"	ldp	q6, q7, [x1, #96]\n"
	"	ldp	q8, q9, [x1, #128]\n"
	"	ldp	q10, q11, [x1, #160]\n"
	"	ldp	q12, q13, [x1, #192]\n"
	"	ldp	q14, q15, [x1, #224]\n"
	"	ldp	q16, q17, [x1, #256]\n"
	"	ldp	q18, q19, [x1, #288]\n"
	"	ldp	q20, q21, [x1, #320]\n"
	"	ldp	q22, q23, [x1, #352]\n"
	"	ldp	q24, q25, [x1, #384]\n"
	"	ldp	q26, q27, [x1, #416]\n"
	"	ldp	q28, q29, [x1, #448]\n"
	"	ldp	q30, q31, [x1, #480]\n"
	"1:\n"
	"	ldp	x19, x20, [x0, #" S(UC_REGS) " + 19*8]\n"
	"	ldp	x21, x22, [x0, #" S(UC_REGS) " + 21*8]\n"
	"	ldp	x23, x24, [x0, #" S(UC_REGS) " + 23*8]\n"
	"	ldp	x25, x26, [x0, #" S(UC_REGS) " + 25*8]\n"
	"	ldp	x27, x28, [x0, #" S(UC_REGS) " + 27*8]\n"
	"	ldp	x29, x30, [x0, #" S(UC_REGS) " + 29*8]\n"
	"	ldp	x16, x17, [x0, #" S(UC_SP) "]\n"   /* sp, pc */
	"	mov	sp, x16\n"
	"	ldp	x2, x3, [x0, #" S(UC_REGS) " + 2*8]\n"
	"	ldp	x4, x5, [x0, #" S(UC_REGS) " + 4*8]\n"
	"	ldp	x6, x7, [x0, #" S(UC_REGS) " + 6*8]\n"
	"	ldp	x0, x1, [x0, #" S(UC_REGS) "]\n"
	"	br	x17\n"
	".size glibc_context_resume, . - glibc_context_resume\n");

/* setcontext: the mask, then the registers; returns only on error. */
__asm__(
	".text\n"
	".global setcontext\n"
	".type setcontext, %function\n"
	".p2align 2\n"
	"setcontext:\n"
	"	stp	x29, x30, [sp, #-32]!\n"
	"	mov	x29, sp\n"
	"	str	x0, [sp, #16]\n"
	"	add	x1, x0, #" S(UC_SIGMASK) "\n"
	"	mov	x2, #0\n"
	"	mov	x0, #" S(SIG_SETMASK) "\n"
	"	bl	pthread_sigmask\n"
	"	cbnz	w0, 1f\n"
	"	ldr	x0, [sp, #16]\n"
	"	add	sp, sp, #32\n"
	"	b	glibc_context_resume\n"
	"1:	mov	w0, #-1\n"
	"	ldp	x29, x30, [sp], #32\n"
	"	ret\n"
	".size setcontext, . - setcontext\n");

/* swapcontext(oucp, ucp): this context into oucp (resuming it returns
 * 0 from here), the mask exchanged, then ucp resumed. */
__asm__(
	".text\n"
	".global swapcontext\n"
	".type swapcontext, %function\n"
	".p2align 2\n"
	"swapcontext:\n"
	"	mov	x3, x1\n"
	SAVE
	"	stp	x29, x30, [sp, #-32]!\n"
	"	mov	x29, sp\n"
	"	stp	x0, x3, [sp, #16]\n"
	"	add	x2, x0, #" S(UC_SIGMASK) "\n"
	"	add	x1, x3, #" S(UC_SIGMASK) "\n"
	"	mov	x0, #" S(SIG_SETMASK) "\n"
	"	bl	pthread_sigmask\n"
	"	cbnz	w0, 1f\n"
	"	ldr	x0, [sp, #24]\n"
	"	add	sp, sp, #32\n"
	"	b	glibc_context_resume\n"
	"1:	mov	w0, #-1\n"
	"	ldp	x29, x30, [sp], #32\n"
	"	ret\n"
	".size swapcontext, . - swapcontext\n");

/* Where a makecontext function returns to: x19 holds uc_link; resume it,
 * or end the thread's process with exit(0) when there is none (glibc's
 * behaviour). */
__asm__(
	".text\n"
	".type glibc_context_start, %function\n"
	".p2align 2\n"
	"glibc_context_start:\n"
	"	mov	x0, x19\n"
	"	cbz	x0, 1f\n"
	"	bl	setcontext\n"
	"1:	mov	w0, #0\n"
	"	bl	exit\n"
	"	brk	#1000\n"
	".size glibc_context_start, . - glibc_context_start\n");

void glibc_context_start(void);

/* makecontext: func runs on uc_stack with up to eight integer arguments
 * in x0-x7 and the rest on its stack, as the procedure call standard
 * passes them; when it returns, uc_link is resumed. */
void makecontext(ucontext_t *u, void (*func)(void), int argc, ...)
{
	uintptr_t top = ((uintptr_t)u->uc_stack.ss_sp + u->uc_stack.ss_size) & ~(uintptr_t)15;
	int onstack = argc > 8 ? argc - 8 : 0;
	uint64_t *sp = (uint64_t *)(top - (((size_t)onstack * 8 + 15) & ~(size_t)15));
	va_list ap;
	va_start(ap, argc);
	for (int i = 0; i < argc; i++) {
		uint64_t a = va_arg(ap, uint64_t);
		if (i < 8)
			u->uc_mcontext.regs[i] = a;
		else
			sp[i - 8] = a;
	}
	va_end(ap);
	u->uc_mcontext.regs[19] = (uint64_t)u->uc_link;
	u->uc_mcontext.regs[29] = 0;          /* the end of the frame chain */
	u->uc_mcontext.regs[30] = (uint64_t)glibc_context_start;
	u->uc_mcontext.sp = (uint64_t)sp;
	u->uc_mcontext.pc = (uint64_t)func;
}
