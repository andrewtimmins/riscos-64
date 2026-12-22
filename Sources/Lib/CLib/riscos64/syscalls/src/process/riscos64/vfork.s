// pid_t vfork(void)
//
// OS_Process 11 (Fork) with R1 bit 0: the child runs in this task's
// memory, on this stack, until it execs or ends, and this thread waits
// until then (Kernel c.fork), as Linux's vfork.  Nothing is kept on the
// stack across the SWI: the child returns from here first and its calls
// write where this frame would be, and the parent's registers come back
// from its own exception frame.  SWIs take their number in X10 and keep
// X11 and above (Doc.Interface.ABI, "SWIs").

.global vfork
.type   vfork,%function
vfork:
	mov x0, #11             // OS_Process 11: Fork
	mov x1, #1              // R1 bit 0: vfork, the caller's memory
	mov x2, #0              // R2 0: the caller's stack
	movz x10, #0x0081       // XOS_Process, &20081
	movk x10, #0x2, lsl #16
	svc #0
	b.vs 1f
	ret                     // the child's id, or 0 in the child
1:	stp x29, x30, [sp, #-16]!   // refused: no child, the stack is ours
	mov x29, sp
	bl __riscos_error       // the error block as -errno
	ldp x29, x30, [sp], #16
	b __syscall_ret
