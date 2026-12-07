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

/* The V3D module's DRM device, /dev/dri/renderD128 (Doc.Plans.GPU, "DRM
 * device for Mesa"): its descriptors are source &81C80, its errors
 * &81C80 plus Linux's errno, and V3D_DRM (&81C8E) takes an ioctl (0), a
 * map (1: MMAP_BO's offset checked, the BO's address back) and the
 * question whether a range is a BO's (3, for munmap). */
#define RISCOS_V3D_SOURCE 0x81C80
#define V3D_DRM           0x81C8E

/* The Panfrost module's (the Mali GPU's, 24/11/2026): the same interface
 * in its own chunk, &82080.  A GPU driver module's DRM SWI is its chunk
 * plus &E and its errors its chunk plus Linux's errno, so the descriptor's
 * source names the SWI (riscos_drm_swi). */
#define RISCOS_PANFROST_SOURCE 0x82080
#define PANFROST_DRM           0x8208E
#define RISCOS_DRM_SWI_OFFSET  0xE

/* The VideoDecode module's /dev/video10 (V4L2, 28/11/2026,
 * Doc.Plans.VideoDecode 3.4): the same convention in its chunk, &82200;
 * VideoDecode_V4L2 (&8220E) takes the ioctl (0), the map (1, mmap's
 * offset a cookie, the buffer's address back) and the munmap question (3). */
#define RISCOS_VDEC_SOURCE 0x82200
#define VDEC_V4L2          0x8220E

/* The Joystick module's /dev/input/eventN (evdev, 04/12/2026, Doc.Plans.
 * GameControllers): the same convention in 5.30 Joystick's chunk, &43F40;
 * Joystick_Evdev (&43F4E) takes the ioctl (0) and gives its answer in R0
 * (EVIOCGNAME and EVIOCGBIT answer with a length, which SDL checks).  Its
 * errors are &43F40 plus Linux's errno from 2 (&43F41 is 5.30's BadJoy). */
#define RISCOS_JOYSTICK_SOURCE 0x43F40
#define JOYSTICK_EVDEV         0x43F4E

/* The Camera module's /dev/video0 (V4L2 capture, 04/12/2026,
 * Doc.Plans.Webcam): the same convention in its chunk, &82600. */
#define RISCOS_CAMERA_SOURCE 0x82600
#define CAMERA_V4L2          0x8260E

/* The VideoEncode module's /dev/video11 (V4L2 encoder, 04/12/2026,
 * Doc.Plans.VideoEncode 2): the same convention in its chunk, &82640. */
#define RISCOS_VENC_SOURCE 0x82640
#define VENC_V4L2          0x8264E

/* The device SWI for descriptors of source, or 0 if it is no such
 * driver's (a GPU's DRM, the video decoder's or encoder's V4L2, the
 * camera's V4L2, a pad's evdev). */
static inline unsigned long riscos_drm_swi(long source)
{
	return source == RISCOS_V3D_SOURCE || source == RISCOS_PANFROST_SOURCE ||
	       source == RISCOS_VDEC_SOURCE || source == RISCOS_JOYSTICK_SOURCE ||
	       source == RISCOS_CAMERA_SOURCE || source == RISCOS_VENC_SOURCE
	       ? (unsigned long)source + RISCOS_DRM_SWI_OFFSET : 0;
}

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
