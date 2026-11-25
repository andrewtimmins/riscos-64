// __riscos_linux_dispatch: where LinuxSubsystem sends a Linux system call
// made by Linux-built code in a native task (src/riscos/linuxcode.c), at
// EL0, with X0 and SP the block it saved the program's registers in (X0
// to X30, SP, PC, PSTATE: 34 words).  The program's floating point and
// SIMD registers are saved below it, since the C code may use them, and
// put back before OS_Subsystem 7 (Resume) carries the program on with the
// block's registers, X0 the answer.  As LinuxSubsystem's helper's
// helper_dispatch (Sources.Linux.LinuxSubsystem helper s.start).

.global __riscos_linux_dispatch
.hidden __riscos_linux_dispatch
.type __riscos_linux_dispatch,%function
__riscos_linux_dispatch:
	sub     sp, sp, #528
	stp     q0, q1, [sp, #16]
	stp     q2, q3, [sp, #48]
	stp     q4, q5, [sp, #80]
	stp     q6, q7, [sp, #112]
	stp     q8, q9, [sp, #144]
	stp     q10, q11, [sp, #176]
	stp     q12, q13, [sp, #208]
	stp     q14, q15, [sp, #240]
	stp     q16, q17, [sp, #272]
	stp     q18, q19, [sp, #304]
	stp     q20, q21, [sp, #336]
	stp     q22, q23, [sp, #368]
	stp     q24, q25, [sp, #400]
	stp     q26, q27, [sp, #432]
	stp     q28, q29, [sp, #464]
	stp     q30, q31, [sp, #496]
	mrs     x1, fpsr
	mrs     x2, fpcr
	stp     x1, x2, [sp]
	mov     x19, x0
	mov     x29, xzr                // a backtrace ends here
	mov     x30, xzr
	bl      __riscos_linux_syscall
	ldp     x1, x2, [sp]
	msr     fpsr, x1
	msr     fpcr, x2
	ldp     q0, q1, [sp, #16]
	ldp     q2, q3, [sp, #48]
	ldp     q4, q5, [sp, #80]
	ldp     q6, q7, [sp, #112]
	ldp     q8, q9, [sp, #144]
	ldp     q10, q11, [sp, #176]
	ldp     q12, q13, [sp, #208]
	ldp     q14, q15, [sp, #240]
	ldp     q16, q17, [sp, #272]
	ldp     q18, q19, [sp, #304]
	ldp     q20, q21, [sp, #336]
	ldp     q22, q23, [sp, #368]
	ldp     q24, q25, [sp, #400]
	ldp     q26, q27, [sp, #432]
	ldp     q28, q29, [sp, #464]
	ldp     q30, q31, [sp, #496]
	mov     x1, x19
	mov     x0, #7                  // Resume
	mov     x10, #0x8F              // XOS_Subsystem
	movk    x10, #0x2, lsl #16
	svc     #0
	brk     #0x4C03                 // Resume refused the block
.size __riscos_linux_dispatch, . - __riscos_linux_dispatch
