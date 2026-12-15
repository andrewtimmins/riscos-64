/* sys/ioccom.h for RiscOS-64: drm.h and xf86drm.h take their non-Linux
 * branch here (the compiler does not define __linux__ and there are no
 * Linux kernel headers), which names the BSD header for the ioctl number
 * macros.  musl's <sys/ioctl.h> has _IO, _IOR, _IOW, _IOWR and _IOC; the
 * BSD direction names are given as the unshifted values its _IOC takes. */
#ifndef RISCOS64_SYS_IOCCOM_H
#define RISCOS64_SYS_IOCCOM_H
#include <sys/ioctl.h>
#ifndef IOC_VOID
#define IOC_VOID  _IOC_NONE
#define IOC_OUT   _IOC_READ
#define IOC_IN    _IOC_WRITE
#define IOC_INOUT (_IOC_READ | _IOC_WRITE)
#endif
#endif
