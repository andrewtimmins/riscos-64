// __riscos_thread_end(volatile int *cleartid, long value)
// __riscos_unmap_end(void *base, size_t size, volatile int *cleartid, long value)
//
// The end of a thread, as Linux's kernel ends one cloned with
// CLONE_CHILD_CLEARTID: the word is cleared and whatever waits on it woken
// (OS_Futex 1, shared and private, which OS_Futex keys apart while Linux's
// wake reaches both), then the
// thread ends (OS_Thread 1).  Once the word is clear a joiner may unmap
// this thread's stack, so from there only registers are used.  SWIs take
// their number in X10 and keep X11 and above (Doc.Interface.ABI, "SWIs").
// __riscos_unmap_end first releases the thread's own stack (OS_VM 1),
// for a detached thread (musl's __unmapself).

.global __riscos_thread_end
.hidden __riscos_thread_end
.type   __riscos_thread_end,%function
__riscos_thread_end:
	mov x11, x0
	mov x12, x1
	b 1f

.global __riscos_unmap_end
.hidden __riscos_unmap_end
.type   __riscos_unmap_end,%function
__riscos_unmap_end:
	mov x11, x2
	mov x12, x3
	mov x2, x1              // R2 size
	mov x1, x0              // R1 base
	mov x0, #1              // OS_VM 1: Release
	movz x10, #0x0086       // XOS_VM, &20086
	movk x10, #0x2, lsl #16
	svc #0

1:	cbz x11, 2f
	str wzr, [x11]
	mov x0, #0x101          // OS_Futex &101: Wake, shared
	mov x1, x11
	mov x2, #0x7fffffff
	movz x10, #0x0083       // XOS_Futex, &20083
	movk x10, #0x2, lsl #16
	svc #0
	mov x0, #1              // and private: OS_Futex keeps the two apart
	mov x1, x11
	mov x2, #0x7fffffff
	svc #0

2:	mov x0, #1              // OS_Thread 1: Exit
	mov x1, x12
	movz x10, #0x0082       // XOS_Thread, &20082
	movk x10, #0x2, lsl #16
	svc #0
	b 2b
