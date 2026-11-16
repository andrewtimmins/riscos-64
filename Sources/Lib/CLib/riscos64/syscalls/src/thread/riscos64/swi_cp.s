// __riscos_swi_cp(number, r, cancel): a SWI made by a cancellation point.
//
// As __riscos_swi (src/riscos/swi.c), R0 to R9 in and out of r and the
// flags returned, with musl's check of the thread's cancel flag first.
// From __riscos_cp_begin up to and including the SVC is the window that
// cancel_handler (src/thread/riscos64/pthread_cancel.c) treats as
// AArch64's __cp_begin to __cp_end: a cancellation arriving there, before
// the SWI has done anything, or while it waits and will be called again
// (SA_RESTART), goes to __riscos_cp_cancel.  Once the SWI has returned,
// the call's effect stands.  SWIs keep X11 (Doc.Interface.ABI, "SWIs").
//
// __riscos_cp_cancel is AArch64's __cp_cancel for this window.  There,
// __cp_cancel is a tail call of __cancel, which returns -ECANCELED to
// __syscall_cp_c when the thread masks cancellation (pthread_cond_wait
// runs with PTHREAD_CANCEL_MASKED, and acts on ECANCELED itself).  Here
// the SVC is a call deeper, in __riscos_call, so a tail call would hand
// -ECANCELED to __riscos_call as the flags: with V set, it was read as an
// error from the SWI, the futex wait gave EIO, and pthread_cond_wait
// waited again, no longer cancellable, for ever (libstdc++'s
// 30_threads/condition_variable/members/103382.cc, 12/11/2026).  So
// __cancel is called, and if it comes back, -ECANCELED goes in r[0] and
// RISCOS_CANCELLED (riscos.h) is returned, which __riscos_call gives
// back as the call's result.

.global __riscos_cp_begin
.hidden __riscos_cp_begin
.global __riscos_cp_end
.hidden __riscos_cp_end
.global __riscos_cp_cancel
.hidden __riscos_cp_cancel
.hidden __cancel
.global __riscos_swi_cp
.hidden __riscos_swi_cp
.type __riscos_swi_cp,%function
__riscos_swi_cp:
	mov x10, x0
	mov x11, x1
__riscos_cp_begin:
	ldr w9, [x2]
	cbnz w9, __riscos_cp_cancel
	ldp x0, x1, [x11]
	ldp x2, x3, [x11, #16]
	ldp x4, x5, [x11, #32]
	ldp x6, x7, [x11, #48]
	ldp x8, x9, [x11, #64]
	svc #0
__riscos_cp_end:
	stp x0, x1, [x11]
	stp x2, x3, [x11, #16]
	stp x4, x5, [x11, #32]
	stp x6, x7, [x11, #48]
	stp x8, x9, [x11, #64]
	mrs x0, nzcv
	ret
__riscos_cp_cancel:
	stp x29, x30, [sp, #-32]!
	mov x29, sp
	str x11, [sp, #16]
	bl __cancel
	ldr x11, [sp, #16]
	ldp x29, x30, [sp], #32
	str x0, [x11]
	mov x0, #1              // RISCOS_CANCELLED
	ret
.size __riscos_swi_cp, . - __riscos_swi_cp
