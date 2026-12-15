/* asm/ioctl.h for libdrm's drm.h in its Linux branch (recipes/mpv, which
 * builds with __linux__ defined): _IO, _IOR, _IOW and _IOWR are CLib's
 * (musl's sys/ioctl.h), the same encoding libdrm itself was built with
 * (recipes/libdrm, files/sys/ioccom.h).  drm.h's Linux branch makes
 * drm_handle_t an unsigned int, where libdrm was built with the BSD
 * branch's unsigned long: mpv calls nothing that takes one (the legacy
 * map calls).  Written for RiscOS-64. */
#ifndef RISCOS64_ASM_IOCTL_H
#define RISCOS64_ASM_IOCTL_H
#include <sys/ioctl.h>
#endif
