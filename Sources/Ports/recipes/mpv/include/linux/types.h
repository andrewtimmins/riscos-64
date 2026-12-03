/* linux/types.h for libdrm's drm.h, which takes its Linux branch here (mpv is built with __linux__ defined; recipes/mpv): the
 * fixed-width names Linux's user-space headers use, on C's own types.
 * Written for RiscOS-64, not taken from Linux. */
#ifndef RISCOS64_LINUX_TYPES_H
#define RISCOS64_LINUX_TYPES_H
#include <stddef.h>
#include <stdint.h>
typedef int8_t   __s8;
typedef uint8_t  __u8;
typedef int16_t  __s16;
typedef uint16_t __u16;
typedef int32_t  __s32;
typedef uint32_t __u32;
typedef int64_t  __s64;
typedef uint64_t __u64;
typedef uint16_t __le16;
typedef uint16_t __be16;
typedef uint32_t __le32;
typedef uint32_t __be32;
typedef uint64_t __le64;
typedef uint64_t __be64;
typedef size_t   __kernel_size_t;    /* drm.h's map sizes */
#endif
