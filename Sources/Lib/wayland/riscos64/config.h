/* config.h: what wayland 1.23.1's meson writes for RiscOS-64's SDK
 * (Sources.Lib.wayland GNUmakefile; CLib, musl and our system calls).
 * mremap is not one of ours, so wl_shm's pools are remapped by
 * wl_os_mremap_maymove (upstream's own emulation). */

#define PACKAGE "wayland"
#define PACKAGE_VERSION "1.23.1"
#define HAVE_SYS_PRCTL_H 1
#undef HAVE_SYS_PROCCTL_H
#undef HAVE_SYS_UCRED_H
#define HAVE_ACCEPT4 1
#define HAVE_MKOSTEMP 1
#undef HAVE_POSIX_FALLOCATE
#define HAVE_PRCTL 1
#define HAVE_MEMFD_CREATE 1
#undef HAVE_MREMAP
#define HAVE_STRNDUP 1
#define HAVE_XUCRED_CR_PID 0
#define HAVE_BROKEN_MSG_CMSG_CLOEXEC 0
