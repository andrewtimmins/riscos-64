/* Issuing a SWI, and its error as Linux's -errno.
 *
 * A SWI is SVC #0 with its number in X10 and R0 to R9 in X0 to X9; it
 * returns NZCV, V meaning X0 points to an error block
 * (Doc.Interface.ABI, "SWIs"); as CLib's c.swi. */

#include <errno.h>
#include "riscos.h"

hidden unsigned long __riscos_swi(unsigned long number, long r[10])
{
	register long          x0 __asm__("x0") = r[0];
	register long          x1 __asm__("x1") = r[1];
	register long          x2 __asm__("x2") = r[2];
	register long          x3 __asm__("x3") = r[3];
	register long          x4 __asm__("x4") = r[4];
	register long          x5 __asm__("x5") = r[5];
	register long          x6 __asm__("x6") = r[6];
	register long          x7 __asm__("x7") = r[7];
	register long          x8 __asm__("x8") = r[8];
	register long          x9 __asm__("x9") = r[9];
	register unsigned long x10 __asm__("x10") = number;
	unsigned long          flags;

	__asm__ volatile("svc     #0\n\t"
	                 "mrs     %[flags], nzcv"
	                 : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4),
	                   "+r"(x5), "+r"(x6), "+r"(x7), "+r"(x8), "+r"(x9),
	                   [flags] "=&r"(flags)
	                 : "r"(x10)
	                 : "memory", "cc");

	r[0] = x0; r[1] = x1; r[2] = x2; r[3] = x3; r[4] = x4;
	r[5] = x5; r[6] = x6; r[7] = x7; r[8] = x8; r[9] = x9;
	return flags;
}

hidden long __riscos_call(unsigned long number, long r[10])
{
	volatile int *cancel = 0;
	unsigned long flags;

	/* Before the first thread's TLS is set up (the calls __init_tls
	 * makes) there is no cancellation point, and TPIDR_EL0 is not yet
	 * the library's to read through. */
	if (__riscos_tls_ready) cancel = *__riscos_cp_slot();
	flags = cancel ? __riscos_swi_cp(number | XOS_Bit, r, cancel)
	               : __riscos_swi(number | XOS_Bit, r);
	if (flags == RISCOS_CANCELLED)
		return r[0];            /* -ECANCELED: musl's ECANCELED path */
	if (flags & RISCOS_V)
		return __riscos_error((const void *)r[0]);
	return 0;
}

/* The Internet module's errors are DCI4's block, &20E00, plus 4.4BSD's
 * errno (Networking.Internet c.socket inet_error), whose numbers past 34
 * are not Linux's. */
#define DCI4_ERRORS 0x20E00u

static int from_bsd(unsigned bsd)
{
	static const unsigned char linux_of[] = {
		[11] = EDEADLK,
		[35] = EAGAIN, [36] = EINPROGRESS, [37] = EALREADY, [38] = ENOTSOCK,
		[39] = EDESTADDRREQ, [40] = EMSGSIZE, [41] = EPROTOTYPE,
		[42] = ENOPROTOOPT, [43] = EPROTONOSUPPORT, [44] = ESOCKTNOSUPPORT,
		[45] = EOPNOTSUPP, [46] = EPFNOSUPPORT, [47] = EAFNOSUPPORT,
		[48] = EADDRINUSE, [49] = EADDRNOTAVAIL, [50] = ENETDOWN,
		[51] = ENETUNREACH, [52] = ENETRESET, [53] = ECONNABORTED,
		[54] = ECONNRESET, [55] = ENOBUFS, [56] = EISCONN, [57] = ENOTCONN,
		[58] = ESHUTDOWN, [59] = ETOOMANYREFS, [60] = ETIMEDOUT,
		[61] = ECONNREFUSED, [62] = ELOOP, [63] = ENAMETOOLONG,
		[64] = EHOSTDOWN, [65] = EHOSTUNREACH,
	};
	if (bsd < sizeof linux_of && linux_of[bsd] != 0)
		return linux_of[bsd];
	return bsd != 0 && bsd <= 34 ? (int)bsd : EIO;
}

hidden long __riscos_error(const void *error)
{
	unsigned number = error != NULL ? *(const unsigned *)error : 0;
	int      value;

	if (number >= DCI4_ERRORS && number < DCI4_ERRORS + 0x80)
		return -from_bsd(number - DCI4_ERRORS);
	/* The V3D module's: Linux's errno itself (V3D c.module v3d_error). */
	if (number > RISCOS_V3D_SOURCE && number < RISCOS_V3D_SOURCE + 0x80)
		return -(long)(number - RISCOS_V3D_SOURCE);
	/* The Panfrost module's: the same. */
	if (number > RISCOS_PANFROST_SOURCE && number < RISCOS_PANFROST_SOURCE + 0x80)
		return -(long)(number - RISCOS_PANFROST_SOURCE);
	/* The VideoDecode module's: the same. */
	if (number > RISCOS_VDEC_SOURCE && number < RISCOS_VDEC_SOURCE + 0x80)
		return -(long)(number - RISCOS_VDEC_SOURCE);
	/* The Joystick module's evdev: from &43F42 (&43F41 is BadJoy). */
	if (number > RISCOS_JOYSTICK_SOURCE + 1 && number < RISCOS_JOYSTICK_SOURCE + 0x40)
		return -(long)(number - RISCOS_JOYSTICK_SOURCE);
	/* The Camera module's: the same. */
	if (number > RISCOS_CAMERA_SOURCE && number < RISCOS_CAMERA_SOURCE + 0x40)
		return -(long)(number - RISCOS_CAMERA_SOURCE);
	/* The VideoEncode module's: the same. */
	if (number > RISCOS_VENC_SOURCE && number < RISCOS_VENC_SOURCE + 0x80)
		return -(long)(number - RISCOS_VENC_SOURCE);
	value = __riscos_errno_of_error(number);
	return -(value != 0 ? value : EIO);
}
