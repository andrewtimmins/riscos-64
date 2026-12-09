/* kernel.h for the tests on this computer (test/ReadMe). */
#ifndef HOST_KERNEL_H
#define HOST_KERNEL_H
typedef struct {
	int errnum;
	char errmess[252];
} _kernel_oserror;
#ifdef __cplusplus
extern "C" {
#endif
_kernel_oserror *_kernel_last_oserror(void);
#ifdef __cplusplus
}
#endif
#endif
