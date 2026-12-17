/*
 * Copyright 2026 RISC OS Developments Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* Interop rig (Doc.Plans.NetworkStack): this module's TCP (c.tcp,
 * c.socket, c.icmp) run on a Linux host on the end of a TUN device, so
 * that the peer is Linux's own TCP, captured with tcpdump on the TUN and
 * shaped with netem there.  Not built by "gmake": it needs a TUN device,
 * which test/tunrig.sh makes in a network namespace of its own (the
 * host's own network untouched) and runs this in.
 *
 *   tunpeer TUN listen PORT            accept one connection, read to the
 *                                      end, say the bytes and MB/s
 *   tunpeer TUN send ADDR PORT BYTES   connect, send BYTES of a pattern, close
 *   tunpeer TUN recv ADDR PORT         connect, read to the end
 *   tunpeer TUN echo PORT N            accept, N times: read 100, write 100
 *                                      (request/response: Nagle, delayed ACK)
 *
 * Our address is 10.77.0.2/24 on the TUN, Linux's 10.77.0.1.  The clock
 * is CLOCK_MONOTONIC; the stack's timers run every millisecond.
 */

#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../c/socket"
#include "../c/tcp"
#include "../c/udp"
#include "../c/cksum"
#include "../c/ip6"
#include "../c/firewall"
#include "../c/icmp"
#include "v6stubs.h"

#define OUR_ADDR  0x0A4D0002u
#define PEER_NET  0x0A4D0000u

inet_stats_t   inetstat;
ifnet_t        ifnets[IFNETS];
ifnet_t       *loif = &ifnets[0];
static ifnet_t *tunif = &ifnets[1];
static route_t tun_route;
static int     tunfd = -1;
static int     pkts_out;

static uint64_t mono_ns(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

void          inet_lock(void) {}
void          inet_unlock(void) {}
unsigned long inet_now(void) { return (unsigned long)(mono_ns() / 10000000u); }
uint32_t      inet_ms(void) { return (uint32_t)(mono_ns() / 1000000u); }
void          inet_wake_ms(uint32_t ms) { (void)ms; }
void          inet_changed(void) {}
void          inet_socket_changed(void) {}
void          inet_async_event(int id, uint16_t port) { (void)id; (void)port; }
void          inet_poll_locked(void) {}
int           inet_sleep(unsigned long cs) { (void)cs; return INET_CANNOT; }
void          inet_say(const char *line) { puts(line); }
int           inetstat_sysctl(_kernel_swi_regs *r) { (void)r; return EINVAL; }
char         *inet_ntoa_r(uint32_t a, char *buf) { sprintf(buf, "%u.%u.%u.%u", a >> 24, a >> 16 & 255, a >> 8 & 255, a & 255); return buf; }
ifnet_t      *if_by_name(const char *name) { (void)name; return NULL; }
ifnet_t      *if_for_address(uint32_t a) { return a == OUR_ADDR ? tunif : NULL; }
void          if_set_address(ifnet_t *ifp, uint32_t a, uint32_t m, uint32_t b)
{ (void)ifp; (void)a; (void)m; (void)b; }
route_t      *rtalloc(uint32_t dst) { (void)dst; return &tun_route; }
int           route_add(uint32_t d, uint32_t m, uint32_t g, unsigned f)
{ (void)d; (void)m; (void)g; (void)f; return 0; }
int           route_delete(uint32_t d, uint32_t m) { (void)d; (void)m; return 0; }
void          route_if_changed(ifnet_t *ifp) { (void)ifp; }
int           route_add_if(uint32_t d, uint32_t m, ifnet_t *i, unsigned f)
{ (void)d; (void)m; (void)i; (void)f; return 0; }
uint32_t      ip_source_for(uint32_t dst) { (void)dst; return OUR_ADDR; }
bool          igmp_member(const struct ifnet *ifp, uint32_t g) { (void)ifp; (void)g; return false; }
int           igmp_join(struct socket *so, uint32_t g, uint32_t i) { (void)so; (void)g; (void)i; return 0; }
int           igmp_drop(struct socket *so, uint32_t g, uint32_t i) { (void)so; (void)g; (void)i; return 0; }
void          igmp_drop_all(struct socket *so) { (void)so; }
struct ifnet *igmp_out_if(const struct socket *so, uint32_t g) { (void)so; (void)g; return tunif; }
uint16_t      ip_next_id(void) { static uint16_t id; return id++; }
unsigned      pkt_free_count(void) { return 1000; }
bool          if_tx_room(unsigned n) { (void)n; return true; }
void          if_loop_output(pkt_t *p) { pkt_free(p); }
bool          inet_aton_(const char *s, uint32_t *a, const char **end)
{ (void)s; (void)a; (void)end; return false; }
uint32_t      in_pseudo(uint32_t src, uint32_t dst, unsigned proto, size_t len)   /* c.ip's */
{
  return (src >> 16) + (src & 0xFFFFu) + (dst >> 16) + (dst & 0xFFFFu) + proto + (uint32_t)len;
}
int           ip_output_if(ifnet_t *ifp, pkt_t *p, uint32_t s, uint32_t d, unsigned pr, unsigned t)
{ (void)ifp; (void)s; (void)d; (void)pr; (void)t; pkt_free(p); return 0; }
int           ip_output_fragment(pkt_t *p, uint32_t s, uint32_t d, unsigned pr, unsigned t,
                                 bool b, uint16_t id, uint16_t fw)
{ (void)s; (void)d; (void)pr; (void)t; (void)b; (void)id; (void)fw; pkt_free(p); return 0; }

static _kernel_oserror swi_bad = { 1, "no such SWI here" };
_kernel_oserror *_swix(int swi_no, unsigned int mask, ...)
{
  (void)mask;
  return swi_no == OS_Descriptor ? NULL : &swi_bad;
}

pkt_t *pkt_get(void)
{
  pkt_t *p = calloc(1, sizeof *p);
  if (p != NULL) {
    p->data = p->buf + PKT_HEAD;
    pkts_out++;
  }
  return p;
}
size_t pkt_total(const pkt_t *p)
{
  size_t n = 0;
  for (; p != NULL; p = p->more)
    n += p->len;
  return n;
}
void pkt_free(pkt_t *p)
{
  if (p == NULL)
    return;
  pkt_free(p->more);
  pkts_out--;
  free(p);
}
void pkt_free_list(pkt_t *p)
{
  while (p != NULL) {
    pkt_t *n = p->next;
    pkt_free(p);
    p = n;
  }
}

/* IP over the TUN: c.ip's header (DF set, as c.ip sets it on everything
 * not fragmented), the TOS from ip_next_tos (TCP's ECT). */
uint8_t ip_next_tos;
static unsigned tun_write_errors;
int ip_output(pkt_t *p, uint32_t src, uint32_t dst, unsigned proto, unsigned ttl, bool bc)
{
  uint8_t *ip;
  (void)bc;
  if (p->len + 20 > tunif->mtu) {
    pkt_free(p);
    return EMSGSIZE;
  }
  if (src == 0)
    src = OUR_ADDR;
  p->data -= 20;
  p->len += 20;
  ip = p->data;
  ip[0] = 0x45;
  ip[1] = ip_next_tos;
  ip_next_tos = 0;
  put16(ip + 2, (unsigned)p->len);
  put16(ip + 4, ip_next_id());
  put16(ip + 6, 0x4000);
  ip[8] = (uint8_t)(ttl != 0 ? ttl : 64);
  ip[9] = (uint8_t)proto;
  put16(ip + 10, 0);
  put32(ip + 12, src);
  put32(ip + 16, dst);
  put16(ip + 10, in_cksum(ip, 20, 0));
  if (write(tunfd, p->data, p->len) < 0)
    tun_write_errors++;
  pkt_free(p);
  return 0;
}

static void tun_input(void)
{
  for (;;) {
    pkt_t   *p = pkt_get();
    ssize_t  n;
    uint8_t *ip;
    size_t   hlen;
    p->data = p->buf + PKT_HEAD - 20;
    n = read(tunfd, p->data, PKT_BYTES - PKT_HEAD + 20);
    if (n <= 0) {
      pkt_free(p);
      return;
    }
    p->len = (size_t)n;
    ip = p->data;
    if ((ip[0] >> 4) != 4 || n < 20 || get32(ip + 16) != OUR_ADDR) {
      pkt_free(p);
      continue;
    }
    hlen = (size_t)(ip[0] & 15) * 4u;
    if (ip[9] == IPPROTO_TCP)
      tcp_input(p, get32(ip + 12), get32(ip + 16), hlen);
    else if (ip[9] == IPPROTO_ICMP)
      icmp_input(p, get32(ip + 12), get32(ip + 16), hlen);
    else
      pkt_free(p);
  }
}

/* One millisecond's work: frames in (waiting up to 1 ms), timers. */
static void step(void)
{
  struct pollfd pf = { tunfd, POLLIN, 0 };
  static uint32_t last;
  (void)poll(&pf, 1, 1);
  tun_input();
  if (inet_ms() != last) {
    last = inet_ms();
    tcp_timer();
  }
}

static long sw(unsigned swi, long r0, long r1, long r2, long r3, long r4, int *err)
{
  _kernel_swi_regs r;
  _kernel_oserror *e;

  memset(&r, 0, sizeof r);
  r.r[0] = r0; r.r[1] = r1; r.r[2] = r2; r.r[3] = r3; r.r[4] = r4;
  e = socket_swi((int)(swi - Socket_00), &r);
  *err = e == NULL ? 0 : (int)(e->errnum - 0x20E00);
  return r.r[0];
}

static int nbio_socket(void)
{
  int  e, one = 1;
  long s = sw(Socket_Creat, AF_INET, SOCK_STREAM, 0, 0, 0, &e);
  sw(Socket_Ioctl, s, (long)FIONBIO, (long)&one, 0, 0, &e);
  return (int)s;
}

static uint32_t parse_addr(const char *a)
{
  unsigned b[4];
  sscanf(a, "%u.%u.%u.%u", &b[0], &b[1], &b[2], &b[3]);
  return b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
}

int tun_open(const char *name);   /* tunopen.c: apart, since Linux's headers and h.inet both say AF_INET */

static void report(const char *what, uint64_t bytes, uint64_t t0)
{
  double s = (mono_ns() - t0) / 1e9;
  tcpcb_t *tp = NULL;
  (void)tp;
  printf("tunpeer: %s %llu bytes in %.3f s = %.2f MB/s\n", what, (unsigned long long)bytes, s,
         bytes / s / 1e6);
  {
    unsigned x[4];
    tcp_extra_stats(x);
    printf("tunpeer: %u MTU resends, %u black hole fallbacks, %u CEs seen, %u ECE cuts\n", x[0], x[1], x[2], x[3]);
  }
  printf("tunpeer: retransmitted %u segments (%u timeouts, %u fast), %u segments sent, %u dup ACKs in, "
         "%u out-of-order in\n", inetstat.tcps_sndrexmitpack, inetstat.tcps_rexmttimeo,
         inetstat.tcps_fastrexmt, inetstat.tcps_sndtotal, inetstat.tcps_rcvdupack,
         inetstat.tcps_rcvoopack);
  fflush(stdout);
}

int main(int argc, char **argv)
{
  static uint8_t buf[1 << 20];
  int      e;
  uint64_t t0, total = 0;

  if (argc < 4) {
    fprintf(stderr, "usage: tunpeer TUN listen PORT | send ADDR PORT BYTES | recv ADDR PORT | echo PORT N\n");
    return 2;
  }
  tunfd = tun_open(argv[1]);
  loif->used = true;
  loif->flags = IFF_UP | IFF_LOOPBACK | IFF_RUNNING;
  loif->addr = 0x7F000001u;
  loif->mtu = 16384;
  strcpy(loif->name, "lo0");
  tunif->used = true;
  tunif->flags = IFF_UP | IFF_RUNNING;
  tunif->addr = OUR_ADDR;
  tunif->netmask = 0xFFFFFF00u;
  tunif->mtu = 1500;
  strcpy(tunif->name, "tun0");
  tun_route = (route_t){ true, PEER_NET, 0xFFFFFF00u, 0, RTF_UP, tunif, 0 };
  if (getenv("TUNPEER_ECN") != NULL)           /* 0 off, 1 passive (the default), 2 on */
    tcp_ecn_mode(atoi(getenv("TUNPEER_ECN")));
  if (getenv("TUNPEER_CC") != NULL)
    tcp_cc_set_default(getenv("TUNPEER_CC"));
  for (unsigned i = 0; i < sizeof buf; i++)
    buf[i] = (uint8_t)(i * 7u + (i >> 8));

  if (strcmp(argv[2], "listen") == 0 || strcmp(argv[2], "echo") == 0) {
    sockaddr_in_t a = { 16, AF_INET, htons_((uint16_t)atoi(argv[3])), 0, { 0 } }, from;
    int l = nbio_socket(), s, from_len = sizeof from;
    bool echo = argv[2][0] == 'e';
    long rounds = echo && argc > 4 ? atol(argv[4]) : 0;
    sw(Socket_Bind, l, (long)&a, sizeof a, 0, 0, &e);
    sw(Socket_Listen, l, 5, 0, 0, 0, &e);
    printf("tunpeer: listening on %s\n", argv[3]);
    fflush(stdout);
    do {
      step();
      from_len = sizeof from;
      s = (int)sw(Socket_Accept, l, (long)&from, (long)&from_len, 0, 0, &e);
    } while (e != 0);
    t0 = mono_ns();
    if (echo) {
      long done = 0, at = 0;
      while (done < rounds) {
        long n = sw(Socket_Read, s, (long)buf + at, 100 - at, 0, 0, &e);
        if (e == 0 && n == 0)
          break;
        if (e == 0 && n > 0 && (at += n) == 100) {
          sw(Socket_Write, s, (long)buf, 100, 0, 0, &e);
          at = 0;
          done++;
        }
        step();
      }
      printf("tunpeer: %ld exchanges in %.3f s, %.2f ms each\n", done, (mono_ns() - t0) / 1e9,
             (mono_ns() - t0) / 1e6 / (done ? done : 1));
    } else {
      for (;;) {
        long n = sw(Socket_Read, s, (long)buf, sizeof buf, 0, 0, &e);
        if (e == 0 && n == 0)
          break;
        if (e == 0 && n > 0)
          total += (uint64_t)n;
        else if (e != EWOULDBLOCK) {
          printf("tunpeer: read error %d\n", e);
          break;
        } else
          step();
      }
      report("received", total, t0);
      printf("tunpeer: rings at the end: receive %u\n", socktab[s]->rcv.size);
    }
    sw(Socket_Close, s, 0, 0, 0, 0, &e);
    sw(Socket_Close, l, 0, 0, 0, 0, &e);
  } else {
    sockaddr_in_t a = { 16, AF_INET, htons_((uint16_t)atoi(argv[4])), htonl_(parse_addr(argv[3])), { 0 } };
    int c = nbio_socket();
    bool send = strcmp(argv[2], "send") == 0;
    uint64_t want = send && argc > 5 ? strtoull(argv[5], NULL, 0) : 0;
    sw(Socket_Connect, c, (long)&a, sizeof a, 0, 0, &e);
    t0 = mono_ns();
    for (;;) {
      long n;
      if (send) {
        if (total >= want)
          break;
        uint64_t left = want - total, chunk = left < sizeof buf ? left : sizeof buf;
        n = sw(Socket_Write, c, (long)buf, (long)chunk, 0, 0, &e);
        if (e == 0 && n > 0)
          total += (uint64_t)n;
        else if (e != EWOULDBLOCK && e != EINPROGRESS && e != ENOTCONN) {
          printf("tunpeer: write error %d\n", e);
          break;
        }
      } else {
        n = sw(Socket_Read, c, (long)buf, sizeof buf, 0, 0, &e);
        if (e == 0 && n == 0)
          break;
        if (e == 0 && n > 0)
          total += (uint64_t)n;
        else if (e != EWOULDBLOCK && e != ENOTCONN) {
          printf("tunpeer: read error %d\n", e);
          break;
        }
      }
      step();
    }
    if (send) {
      /* Everything acknowledged before the time is taken. */
      while (socktab[c] != NULL && socktab[c]->snd.count > 0)
        step();
    }
    report(send ? "sent" : "received", total, t0);
    printf("tunpeer: rings at the end: send %u receive %u\n", socktab[c]->snd.size, socktab[c]->rcv.size);
    sw(Socket_Close, c, 0, 0, 0, 0, &e);
  }
  for (int i = 0; i < 300; i++)
    step();
  return 0;
}
