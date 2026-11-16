// A signal handler's restorer: OS_Signal 7 (Return), which is Linux's
// rt_sigreturn.  It never returns, so it has no X bit.

.global __restore
.hidden __restore
.type __restore,%function
__restore:
.global __restore_rt
.hidden __restore_rt
.type __restore_rt,%function
__restore_rt:
	mov x0, #7
	mov x10, #0x84          // OS_Signal
	svc #0
