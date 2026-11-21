/* linux/errqueue.h: the extended socket error libuv's udp.c reads from a
 * socket's error queue (IP_RECVERR), as Linux's UAPI header defines it.
 * The SDK has no Linux UAPI headers; RiscOS-64's sockets queue no
 * extended errors, so this only lets udp.c compile (recipes/libuv). */
#ifndef _LINUX_ERRQUEUE_H
#define _LINUX_ERRQUEUE_H
#include <stdint.h>
struct sock_extended_err {
  uint32_t ee_errno;
  uint8_t  ee_origin;
  uint8_t  ee_type;
  uint8_t  ee_code;
  uint8_t  ee_pad;
  uint32_t ee_info;
  uint32_t ee_data;
};
#define SO_EE_ORIGIN_NONE  0
#define SO_EE_ORIGIN_LOCAL 1
#define SO_EE_ORIGIN_ICMP  2
#define SO_EE_ORIGIN_ICMP6 3
#define SO_EE_OFFENDER(ee) ((struct sockaddr *)((ee) + 1))
#endif
