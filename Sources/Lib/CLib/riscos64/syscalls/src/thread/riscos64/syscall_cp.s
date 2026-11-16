// __syscall_cp_asm(&self->cancel, nr, u, v, w, x, y, z)
//                  x0             x1  x2 x3 x4 x5 x6 x7
//
// As AArch64's, with the call made through __riscos_syscall (riscos64
// syscall_arch.h) instead of an SVC.  A cancellation that comes while the
// call waits in the kernel ends the wait with EINTR, and __syscall_cp_c
// acts on it then (src/thread/pthread_cancel.c).

.global __cp_begin
.hidden __cp_begin
.global __cp_end
.hidden __cp_end
.global __cp_cancel
.hidden __cp_cancel
.hidden __cancel
.hidden __riscos_syscall
.global __syscall_cp_asm
.hidden __syscall_cp_asm
.type __syscall_cp_asm,%function
__syscall_cp_asm:
__cp_begin:
	ldr w0,[x0]
	cbnz w0,__cp_cancel
	mov x0,x1
	mov x1,x2
	mov x2,x3
	mov x3,x4
	mov x4,x5
	mov x5,x6
	mov x6,x7
	b __riscos_syscall
__cp_end:
	ret
__cp_cancel:
	b __cancel
