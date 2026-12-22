// long __riscos_vfork_clone(int (*func)(void *), void *arg, void *stack)
//
// clone(CLONE_VM | CLONE_VFORK): OS_Process 11 (Fork) with R1 bit 0 and
// R2 the child's stack (16-byte aligned).  The child runs func(arg) on
// that stack in this task's memory and ends with what it returns
// (__riscos_clone_exit); this thread waits until it execs or ends (Kernel
// c.fork).  Returns the child's id, or -errno.

.global __riscos_vfork_clone
.hidden __riscos_vfork_clone
.type   __riscos_vfork_clone,%function
__riscos_vfork_clone:
	stp x29, x30, [sp, #-32]!
	mov x29, sp
	stp x19, x20, [sp, #16]
	mov x19, x0             // func and arg, in registers the child gets too
	mov x20, x1
	mov x0, #11             // OS_Process 11: Fork
	mov x1, #1              // R1 bit 0: vfork
	                        // R2: the child's stack, as given
	movz x10, #0x0081       // XOS_Process, &20081
	movk x10, #0x2, lsl #16
	svc #0
	b.vs 2f
	cbz x0, 1f
	ldp x19, x20, [sp, #16] // the parent: the child's id
	ldp x29, x30, [sp], #32
	ret
1:	mov x29, #0             // the child, on its own stack
	mov x30, #0
	mov x0, x20
	blr x19
	b __riscos_clone_exit
2:	bl __riscos_error       // refused: the error block as -errno
	ldp x19, x20, [sp, #16]
	ldp x29, x30, [sp], #32
	ret
