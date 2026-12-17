/* RiscOS-64's system-call layer for musl: what its files share.
 *
 * Each Linux system call musl makes is done here with the SWIs of the
 * kernel and the Internet module (ReadMe, "The system calls").  One
 * concern per file: syscall.c dispatches, and each sys_*.c does one
 * family.  Every function answers as Linux does: the result, or -errno. */

#ifndef RISCOS_H
#define RISCOS_H

#include <features.h>
#include <stddef.h>
#include <stdint.h>

#include "swinums_os.h"          /* made by Tools.swigen from Sources.Kernel.SWIs */

/* The X bit: an error comes back to the caller instead of going to the
 * error handler (Doc.Interface.ABI, "SWIs"). */
#define XOS_Bit 0x20000ul

/* The flags a SWI returns: V set means R0 points to an error block. */
#define RISCOS_V (1ul << 28)
#define RISCOS_C (1ul << 29)

/* The Internet module's SWIs: its chunk &41200, in the order of its CMHG
 * decoding table (Sources.Networking.Internet cmhg.InetHdr, 5.30's). */
#define Socket_Creat        0x41200
#define Socket_Bind         0x41201
#define Socket_Listen       0x41202
#define Socket_Accept       0x41203
#define Socket_Connect      0x41204
#define Socket_Recv         0x41205
#define Socket_Recvfrom     0x41206
#define Socket_Send         0x41208
#define Socket_Sendto       0x41209
#define Socket_Shutdown     0x4120B
#define Socket_Setsockopt   0x4120C
#define Socket_Getsockopt   0x4120D
#define Socket_Getpeername  0x4120E
#define Socket_Getsockname  0x4120F
#define Socket_Close        0x41210
#define Socket_Select       0x41211
#define Socket_Ioctl        0x41212
#define Socket_Read         0x41213
#define Socket_Write        0x41214
#define Socket_Readv        0x41216
#define Socket_Writev       0x41217
#define Socket_Gettsize     0x41218

/* A socket is a descriptor of the task's own, on the Internet module's
 * handle: the module's sockets are a source of descriptors named by its
 * SWI chunk (OS_Descriptor 20 and 25 to 27; Kernel h.descriptor). */
#define RISCOS_SOCKET_SOURCE 0x41200

/* Devices modules answer for under /dev (a GPU's DRM device, V4L2, a
 * pad's evdev), found through the kernel (OS_Descriptor 43) in
 * sys_device.c: a device's descriptors are of the source named by its
 * module's SWI chunk, its device SWI is that chunk + &E (0 ioctl, 1 map,
 * 2 export, 3 the munmap question) and its errors the chunk plus Linux's
 * errno.  No module is named here. */
#define RISCOS_DRM_SWI_OFFSET  0xE

/* The device SWI for descriptors of source, or 0 if it is no device's. */
hidden unsigned long riscos_drm_swi(long source);
/* Whether source's devices are under /dev/input (evdev: an ioctl's answer
 * is in R0). */
hidden int riscos_device_is_input(long source);
/* Linux's errno for a device's error number, 0 if it is none. */
hidden int riscos_device_errno(unsigned number);
/* munmap of a device's buffer: 1 if some device says it was one of its. */
hidden int riscos_device_unmap(unsigned long at, unsigned long length);

/* Issues SWI number with R0 to R9 in and out of r; returns the flags. */
hidden unsigned long __riscos_swi(unsigned long number, long r[10]);

/* As __riscos_swi, for a cancellation point: cancel is the thread's
 * cancel flag (src/thread/riscos64/swi_cp.s).  Acted on, with the thread
 * masking cancellation (pthread_cond_wait's PTHREAD_CANCEL_MASKED), it
 * returns RISCOS_CANCELLED instead of the flags, with __cancel's -ECANCELED
 * in r[0], for __riscos_call to give back as the call's result. */
hidden unsigned long __riscos_swi_cp(unsigned long number, long r[10], volatile int *cancel);
#define RISCOS_CANCELLED 1ul    /* below NZCV: never a flags value */

/* The calling thread's note of the cancel flag of the cancellation point
 * it is in, or 0 (src/thread/riscos64/pthread_cancel.c). */
hidden volatile int **__riscos_cp_slot(void);

/* Set once the first thread's TLS is in place: its set_tid_address. */
extern hidden int __riscos_tls_ready;

/* The SWI with the X bit, R0 to R9 from r; -errno if it gave an error.
 * In a cancellation point it goes through __riscos_swi_cp. */
hidden long __riscos_call(unsigned long number, long r[10]);

/* -errno for an error block the OS gave. */
hidden long __riscos_error(const void *error);

/* The errno the SWI definitions give an error number (swigen -e). */
hidden int __riscos_errno_of_error(unsigned number);

/* Ends the calling thread with value: clears *cleartid and wakes what
 * waits on it, as Linux does for CLONE_CHILD_CLEARTID, then OS_Thread 1,
 * without touching the stack once the word is clear.  cleartid may be 0. */
hidden _Noreturn void __riscos_thread_end(volatile int *cleartid, long value);

/* Releases a range of addresses (OS_VM 1), then ends the thread as
 * __riscos_thread_end does: for a detached thread freeing its own stack. */
hidden _Noreturn void __riscos_unmap_end(void *base, size_t size, volatile int *cleartid,
                                         long value);

/* The word the kernel would clear as the calling thread ends
 * (set_tid_address, CLONE_CHILD_CLEARTID), one for each thread. */
hidden volatile int **__riscos_cleartid(void);

/* The calling thread's kernel id (OS_Thread 4). */
hidden long __riscos_tid(void);

/* The task a pidfd is on, -EBADF, or -EINVAL for another descriptor
 * (sys_process.c). */
hidden long __riscos_pidfd_task(long fd);

/* SEM_UNDO's adjustments given back, as the task calls exit
 * (sys_sysvipc.c). */
hidden void __riscos_sem_undo_all(void);

/* The families. */
/* The CPU time, in nanoseconds, of the caller's children it has waited
 * for and of theirs (OS_Process 5's R5): times, getrusage. */
hidden long __riscos_children_cpu_ns(void);

/* sys_system.c: uname answers as Linux (sysname "Linux", release
 * "6.6.0-riscos64") when __riscos_linux_uname is set, by the loader in
 * glibc mode; __riscos_uname_linux always does (linuxcode.c). */
struct utsname;
extern hidden int __riscos_linux_uname;
hidden long __riscos_uname_linux(struct utsname *u);

hidden long __riscos_sys_file(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_dir(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_memory(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_thread(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_signal(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_time(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_process(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_socket(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_poll(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_system(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_mqueue(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_sysvshm(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_copy(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_sysvipc(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_sched(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_sys_more(long n, long a, long b, long c, long d, long e, long f);
/* socketpair(AF_UNIX) and the socket calls on its ends (sys_unix.c);
 * -ENOTSOCK for a kernel descriptor that is not one. */
hidden long __riscos_unix_pair(long n, long a, long b, long c, long d, long e, long f);
hidden long __riscos_unix_socket(long type, long protocol);
/* FIONREAD on an AF_UNIX socket: the bytes a read would find; -ENOTTY for
 * a descriptor that is not one. */
hidden long __riscos_unix_fionread(long fd, int *arg);

/* What sys_socket gives the file family for a socket's descriptor. */
/* The handle descriptor fd is on, and its source in *source; -ENOTSOCK
 * (OS_Descriptor 26's &4EC) if it is not a module's handle. */
hidden long __riscos_socket_handle(long fd, long *source);
/* Read or write handle h of source, as OS_Descriptor's Read and Write
 * said to (&4ED). */
hidden long __riscos_socket_rw(long source, long h, int write, void *buffer, size_t length);
hidden long __riscos_socket_ioctl(long fd, long h, unsigned long request, void *arg);
hidden long __riscos_socket_setfl(long fd, long h, long flags);

/* posix, which must be there, as FileSwitch's name for it in out
 * (sys_names.c), with OS_File 17's kind (1 a file, 2 a directory, 3 an
 * image) and load address in *kind and *load, either of which may be
 * NULL.  0 or -errno: EACCES for the root, which has no RISC OS name. */
hidden long __riscos_filename(const char *posix, char *out, size_t size, long *kind,
                              unsigned long *load);

/* A RISC OS name ("Choices:x", "<Choices$Write>.x", "ADFS::Disc.$.x")
 * given to a call that takes a POSIX one (sys_names.c): whether name is
 * one, and its POSIX name in out (name itself if it is not one, or if
 * FileSwitch cannot make it whole). */
hidden int __riscos_is_os_name(const char *name);
hidden const char *__riscos_os_name(const char *name, char *out, size_t size);

/* Names ending ",xxx" (sys_types.c): the RISC OS file type a ported
 * program gives a file by its name, as UnixLib has it on 32-bit RISC OS.
 * __riscos_typed_name is the name a call on an existing object uses: name
 * itself if that is there or has no suffix, else name without it, in
 * stem.  __riscos_typed_make is the same for a call that makes the
 * object, with the type to give what it makes in *type (-1 for none) and
 * whether the stem was there already in *there.  __riscos_type_set gives
 * the object dirfd and name lead to the type (OS_File 18). */
hidden const char *__riscos_typed_name(long dirfd, const char *name, char *stem, size_t size);
hidden const char *__riscos_typed_make(long dirfd, const char *name, char *stem, size_t size,
                                       int *type, int *there);
hidden long __riscos_type_set(long dirfd, const char *name, int type);
#define RISCOS_TYPED_STEM 1024     /* the size of a stem buffer */

/* A clear register block. */
static inline void __riscos_regs(long r[10])
{
	for (int i = 0; i < 10; i++) r[i] = 0;
}

#endif
