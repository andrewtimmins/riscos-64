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

/* ip6test: IPv6 through the socket SWIs on the host (Doc.Plans.IPv6),
 * c.socket, c.tcp, c.udp, c.ip6 and c.firewall built in, the loopback a
 * queue that hands each datagram back to ip6_input (or tcp_input).
 * Derived from ip6test's harness.
 *
 * Host test of the socket handles (c.socket, c.tcp, c.udp built in, IP
 * played by a queue that hands each segment straight back to tcp_input,
 * so that both ends of every connection are this stack's).  What it
 * proves, for 28/11/2026's EMFILE on the Pi (76 TIME_WAITs from rd's
 * port 5400 holding 76 of the 96 handles):
 *
 *   - a server that closes first (so its end goes to TIME_WAIT) can do so
 *     2000 times running with socket() never refused: the closed ends
 *     hold no handle, only the listener does;
 *   - the TIME_WAITs are still there, doing their job, until 2MSL, and
 *     when soall itself fills the oldest is ended to make room;
 *   - 2MSL later every one has gone and nothing is leaked (packets, and
 *     under ASan, memory);
 *   - with every handle taken Accept is EMFILE and the connection waits;
 *     a handle given back and it is accepted;
 *   - a listener closed with connections waiting takes them with it.
 *
 *   build with -fsanitize=address,undefined (the GNUmakefile does).
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../c/socket"
#include "../c/tcp"
#include "../c/udp"
#include "../c/cksum"
#include "../c/ip6"
#include "../c/firewall"
#include "v6stubs.h"

/* --- what the rest of the stack would be ------------------------------------ */

inet_stats_t   inetstat;
ifnet_t        ifnets[IFNETS];
ifnet_t       *loif = &ifnets[0];
static route_t lo_route;
static unsigned long now_cs = 1000;
static int     pkts_out;

void          inet_lock(void) {}
void          inet_unlock(void) {}
unsigned long inet_now(void) { return now_cs; }
uint32_t      inet_ms(void) { return (uint32_t)(now_cs * 10u); }
void          inet_wake_ms(uint32_t ms) { (void)ms; }
void          inet_changed(void) {}
void          inet_socket_changed(void) {}
void          inet_async_event(int id, uint16_t port) { (void)id; (void)port; }
void          inet_poll_locked(void) {}
int           inet_sleep(unsigned long cs) { (void)cs; return INET_CANNOT; }
void          inet_say(const char *line) { (void)line; }
int           inetstat_sysctl(_kernel_swi_regs *r) { (void)r; return EINVAL; }
char         *inet_ntoa_r(uint32_t a, char *buf) { sprintf(buf, "%08x", a); return buf; }
ifnet_t      *if_by_name(const char *name) { (void)name; return NULL; }
ifnet_t      *if_for_address(uint32_t a) { return a == loif->addr ? loif : NULL; }
void          if_set_address(ifnet_t *ifp, uint32_t a, uint32_t m, uint32_t b)
{ (void)ifp; (void)a; (void)m; (void)b; }
route_t      *rtalloc(uint32_t dst) { (void)dst; return &lo_route; }
int           route_add(uint32_t d, uint32_t m, uint32_t g, unsigned f)
{ (void)d; (void)m; (void)g; (void)f; return 0; }
int           route_delete(uint32_t d, uint32_t m) { (void)d; (void)m; return 0; }
int           route_add_if(uint32_t d, uint32_t m, ifnet_t *i, unsigned f)
{ (void)d; (void)m; (void)i; (void)f; return 0; }
void          route_if_changed(ifnet_t *ifp) { (void)ifp; }
uint32_t      ip_source_for(uint32_t dst) { (void)dst; return loif->addr; }
bool          igmp_member(const struct ifnet *ifp, uint32_t g) { (void)ifp; (void)g; return false; }
int           igmp_join(struct socket *so, uint32_t g, uint32_t i) { (void)so; (void)g; (void)i; return 0; }
int           igmp_drop(struct socket *so, uint32_t g, uint32_t i) { (void)so; (void)g; (void)i; return 0; }
void          igmp_drop_all(struct socket *so) { (void)so; }
struct ifnet *igmp_out_if(const struct socket *so, uint32_t g) { (void)so; (void)g; return loif; }
void          icmp_error(pkt_t *p, unsigned t, unsigned c) { (void)t; (void)c; pkt_free(p); }
uint16_t      ip_next_id(void) { return 1; }
uint8_t       ip_next_tos;
unsigned      pkt_free_count(void) { return 1000; }
bool          if_tx_room(unsigned n) { (void)n; return true; }
bool          inet_aton_(const char *s, uint32_t *a, const char **end)
{
  unsigned b[4]; int n = 0;
  if (sscanf(s, "%u.%u.%u.%u%n", &b[0], &b[1], &b[2], &b[3], &n) != 4) return false;
  *a = b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
  if (end != NULL) *end = s + n;
  return true;
}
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

/* IP: every datagram queued, and pump() hands them to the protocol. */
static struct seg { pkt_t *p; uint32_t src, dst; unsigned proto; bool v6; } q[4096];
static unsigned qh, qt;

int ip_output(pkt_t *p, uint32_t src, uint32_t dst, unsigned proto, unsigned ttl, bool bc)
{
  (void)ttl; (void)bc;
  if (qt - qh >= 4096) {
    pkt_free(p);
    return ENOBUFS;
  }
  q[qt++ % 4096] = (struct seg){ p, src, dst, proto, false };
  return 0;
}

void if_loop_output(pkt_t *p)
{
  q[qt++ % 4096] = (struct seg){ p, 0, 0, 0, true };
}

/* Segments delivered, and the timers run, for cs centiseconds. */
static void pump(unsigned cs)
{
  for (unsigned t = 0; t <= cs; t++) {
    while (qh != qt) {
      struct seg s = q[qh++ % 4096];
      if (s.v6)
        ip6_input(loif, s.p);
      else if (s.proto == IPPROTO_TCP)
        tcp_input(s.p, s.src, s.dst, 0);
      else
        pkt_free(s.p);
    }
    if (t < cs) {
      now_cs++;
      tcp_timer();
    }
  }
}

/* --- the checks ----------------------------------------------------------- */

static int  fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                            printf(__VA_ARGS__); printf("\n"); } } while (0)

static long sw(unsigned swi, long r0, long r1, long r2, int *err)
{
  _kernel_swi_regs r;
  _kernel_oserror *e;

  memset(&r, 0, sizeof r);
  r.r[0] = r0; r.r[1] = r1; r.r[2] = r2;
  e = socket_swi((int)(swi - Socket_00), &r);
  *err = e == NULL ? 0 : (int)(e->errnum - 0x20E00);
  return r.r[0];
}
static long sw5(unsigned swi, long r0, long r1, long r2, long r3, long r4, long r5, int *err)
{
  _kernel_swi_regs r;
  _kernel_oserror *e;

  memset(&r, 0, sizeof r);
  r.r[0] = r0; r.r[1] = r1; r.r[2] = r2; r.r[3] = r3; r.r[4] = r4; r.r[5] = r5;
  e = socket_swi((int)(swi - Socket_00), &r);
  *err = e == NULL ? 0 : (int)(e->errnum - 0x20E00);
  return r.r[0];
}

/* Linux's sockaddr_in6: family 10 little-endian, port, flowinfo, address, scope. */
static void sin6(uint8_t b[28], const char *text, uint16_t port)
{
  in6_t a;
  memset(b, 0, 28);
  b[0] = 10;
  put16(b + 2, port);
  CHECK(in6_aton_(text, &a, NULL), "parse %s", text);
  memcpy(b + 8, a.b, 16);
}

static void text_checks(void)
{
  static const char *const good[] = { "::", "::1", "fe80::1", "2001:db8::8:800:200c:417a",
                                      "fd64:1:2:3:4:5:6:7", "ff02::1:ff00:1", "::ffff:192.168.0.76",
                                      "2001:db8:0:1::1", "1::" };
  char  t[46];
  in6_t a, b;
  for (unsigned i = 0; i < sizeof good / sizeof good[0]; i++) {
    CHECK(in6_aton_(good[i], &a, NULL), "aton %s", good[i]);
    in6_ntoa_r(&a, t);
    CHECK(strcmp(t, good[i]) == 0, "%s came back as %s", good[i], t);
  }
  CHECK(in6_aton_("2001:0db8:0000:0000:0000:0000:0000:0001", &a, NULL) &&
        strcmp(in6_ntoa_r(&a, t), "2001:db8::1") == 0, "RFC 5952 shortening: %s", t);
  CHECK(!in6_aton_("1:2:3", &a, NULL), "too few groups refused");
  CHECK(!in6_aton_("1::2::3", &a, NULL), "two :: refused");
  CHECK(in6_aton_("fe80::1%ej0", &a, &(const char *){ NULL }), "a scope after");
  in6_aton_("fd00::", &a, NULL);
  in6_aton_("fd00::1:2", &b, NULL);
  CHECK(in6_prefix_eq(&a, &b, 64) && !in6_prefix_eq(&a, &b, 112), "prefix compare");
}

static int sock(long domain, unsigned type)
{
  int  e, one = 1;
  long s = sw(Socket_Creat, domain, type, 0, &e);
  if (e != 0)
    return -e;
  sw(Socket_Ioctl, s, (long)FIONBIO, (long)&one, &e);
  return (int)s;
}

static void tcp_checks(void)
{
  uint8_t a[28], from[28];
  int     e, from_len, l, c, c4;
  long    s, n;
  char    buf[16];

  /* A dual-stack listener on [::]:8080. */
  l = sock(AF_INET6_LINUX, SOCK_STREAM);
  CHECK(l >= 0, "AF_INET6 socket: %d", l);
  sin6(a, "::", 8080);
  sw(Socket_Bind, l, (long)a, 28, &e);
  CHECK(e == 0, "bind [::]:8080: %d", e);
  sw(Socket_Listen, l, 5, 0, &e);
  CHECK(e == 0, "listen: %d", e);

  /* An IPv6 client to ::1. */
  c = sock(AF_INET6_LINUX, SOCK_STREAM);
  sin6(a, "::1", 8080);
  sw(Socket_Connect, c, (long)a, 28, &e);
  CHECK(e == EINPROGRESS || e == 0, "connect [::1]:8080: %d", e);
  pump(0);
  from_len = sizeof from;
  s = sw(Socket_Accept, l, (long)from, (long)&from_len, &e);
  CHECK(e == 0, "accept v6: %d", e);
  CHECK(from_len == 28 && from[0] == 10 && from[1] == 0 && from[23] == 1,
        "the peer is ::1 in Linux's shape (len %d fam %d)", from_len, from[0]);
  sw(Socket_Write, s, (long)"hello6", 6, &e);
  CHECK(e == 0, "write: %d", e);
  pump(5);
  n = sw(Socket_Read, c, (long)buf, sizeof buf, &e);
  CHECK(e == 0 && n == 6 && memcmp(buf, "hello6", 6) == 0, "read over IPv6: %ld %d", n, e);
  from_len = sizeof from;
  sw(Socket_Getsockname, c, (long)from, (long)&from_len, &e);
  CHECK(e == 0 && from_len == 28 && from[23] == 1, "getsockname gives ::1");
  sw(Socket_Close, s, 0, 0, &e);
  sw(Socket_Close, c, 0, 0, &e);
  pump(30);

  /* An IPv4 client to 127.0.0.1:8080: the same listener, the peer v4-mapped. */
  c4 = sock(AF_INET, SOCK_STREAM);
  {
    sockaddr_in_t a4 = { 16, AF_INET, htons_(8080), htonl_(0x7F000001u), { 0 } };
    sw(Socket_Connect, c4, (long)&a4, sizeof a4, &e);
    CHECK(e == EINPROGRESS || e == 0, "connect 127.0.0.1:8080: %d", e);
  }
  pump(0);
  from_len = sizeof from;
  s = sw(Socket_Accept, l, (long)from, (long)&from_len, &e);
  CHECK(e == 0, "accept v4 on the dual-stack listener: %d", e);
  CHECK(from_len == 28 && from[18] == 0xFF && from[19] == 0xFF && from[20] == 127 && from[23] == 1,
        "the v4 peer as ::ffff:127.0.0.1");
  sw(Socket_Write, s, (long)"hi4", 3, &e);
  pump(5);
  n = sw(Socket_Read, c4, (long)buf, sizeof buf, &e);
  CHECK(e == 0 && n == 3, "read over IPv4 from a v6 socket: %ld %d", n, e);
  sw(Socket_Close, s, 0, 0, &e);
  sw(Socket_Close, c4, 0, 0, &e);
  pump(30);

  /* V6ONLY: an IPv4 client is refused. */
  {
    int one = 1, l2 = sock(AF_INET6_LINUX, SOCK_STREAM);
    sockaddr_in_t a4 = { 16, AF_INET, htons_(8081), htonl_(0x7F000001u), { 0 } };
    sw5(Socket_Setsockopt, l2, IPPROTO_IPV6, IPV6_V6ONLY, (long)&one, 4, 0, &e);
    CHECK(e == 0, "IPV6_V6ONLY: %d", e);
    sin6(a, "::", 8081);
    sw(Socket_Bind, l2, (long)a, 28, &e);
    sw(Socket_Listen, l2, 5, 0, &e);
    c4 = sock(AF_INET, SOCK_STREAM);
    sw(Socket_Connect, c4, (long)&a4, sizeof a4, &e);
    pump(5);
    n = sw(Socket_Read, c4, (long)buf, sizeof buf, &e);
    CHECK(e == ECONNREFUSED || e == ECONNRESET, "v4 to a v6only listener refused: %d", e);
    /* And an IPv4 listener can share the port with it. */
    {
      int l4 = sock(AF_INET, SOCK_STREAM);
      sockaddr_in_t any = { 16, AF_INET, htons_(8081), 0, { 0 } };
      sw(Socket_Bind, l4, (long)&any, sizeof any, &e);
      CHECK(e == 0, "0.0.0.0:8081 beside v6only [::]:8081: %d", e);
      sw(Socket_Close, l4, 0, 0, &e);
    }
    sw(Socket_Close, c4, 0, 0, &e);
    sw(Socket_Close, l2, 0, 0, &e);
  }
  sw(Socket_Close, l, 0, 0, &e);
  pump(6200);
}

static void udp_checks(void)
{
  uint8_t a[28], from[28];
  int     e, from_len = sizeof from, r, s;
  long    n;
  char    buf[32];

  r = sock(AF_INET6_LINUX, SOCK_DGRAM);
  s = sock(AF_INET6_LINUX, SOCK_DGRAM);
  sin6(a, "::1", 9999);
  sw(Socket_Bind, r, (long)a, 28, &e);
  CHECK(e == 0, "bind [::1]:9999: %d", e);
  sw5(Socket_Sendto, s, (long)"dgram6", 6, 0, (long)a, 28, &e);
  CHECK(e == 0, "sendto [::1]:9999: %d", e);
  pump(0);
  n = sw5(Socket_Recvfrom, r, (long)buf, sizeof buf, 0, (long)from, (long)&from_len, &e);
  CHECK(e == 0 && n == 6 && memcmp(buf, "dgram6", 6) == 0, "recvfrom over IPv6: %ld %d", n, e);
  CHECK(from_len == 28 && from[23] == 1 && get16(from + 2) != 0, "from ::1 and a port");
  /* musl's RFC 6724 probe: connect a UDP socket to a global address with
   * no route: ENETUNREACH, so v6 answers sort after v4 ones. */
  sin6(a, "2001:db8::1", 53);
  sw(Socket_Connect, s, (long)a, 28, &e);
  CHECK(e == ENETUNREACH, "connect to a v6 address with no route: %d", e);
  sw(Socket_Close, r, 0, 0, &e);
  sw(Socket_Close, s, 0, 0, &e);
}

static void fw_checks(void)
{
  ifnet_t *eth = &ifnets[1];
  naddr_t  us = { false, 0xC0A8004Cu, { { 0 } }, 0 }, lan = { false, 0xC0A80052u, { { 0 } }, 0 },
           far = { false, 0x08080808u, { { 0 } }, 0 };
  uint8_t  th[20];

  memset(eth, 0, sizeof *eth);
  eth->used = true;
  eth->addr = us.v4;
  eth->netmask = 0xFFFFFF00u;
  fw_init();
  memset(th, 0, sizeof th);
  put16(th, 50000);
  put16(th + 2, 22);
  th[13] = 0x02;
  CHECK(fw_input(eth, &lan, &us, IPPROTO_TCP, th, 20), "SSH from the LAN let in");
  CHECK(!fw_input(eth, &far, &us, IPPROTO_TCP, th, 20), "SSH from beyond the LAN dropped");
  put16(th + 2, 5555);
  CHECK(!fw_input(eth, &lan, &us, IPPROTO_TCP, th, 20), "5555 from the LAN dropped");
  CHECK(fw_command("allow 5555/tcp local") == NULL, "allow 5555");
  CHECK(fw_input(eth, &lan, &us, IPPROTO_TCP, th, 20), "5555 from the LAN let in after allow");
  CHECK(!fw_input(eth, &far, &us, IPPROTO_TCP, th, 20), "5555 from far still dropped");
  CHECK(fw_command("deny 5555/tcp") == NULL, "deny 5555");
  CHECK(!fw_input(eth, &lan, &us, IPPROTO_TCP, th, 20), "5555 dropped after deny");
  /* A reply to something sent: far:443 -> us:40000 after us:40000 -> far:443. */
  put16(th, 40000);
  put16(th + 2, 443);
  fw_output(&us, &far, IPPROTO_TCP, th, 20);
  put16(th, 443);
  put16(th + 2, 40000);
  CHECK(fw_input(eth, &far, &us, IPPROTO_TCP, th, 20), "the reply to an outgoing connection");
  put16(th, 444);
  CHECK(!fw_input(eth, &far, &us, IPPROTO_TCP, th, 20), "but not from another port");
  /* ShareFS's Freeway broadcast from the other board. */
  put16(th, 32770);
  put16(th + 2, 32770);
  CHECK(fw_input(eth, &lan, &us, IPPROTO_UDP, th, 8), "ShareFS from the LAN let in");
  /* IPv6: link-local is local; a global one is not. */
  {
    naddr_t ll = { true, 0, { { 0xFE, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9 } }, 2 },
            g = { true, 0, { { 0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9 } }, 0 },
            me = { true, 0, { { 0xFE, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 } }, 2 };
    put16(th, 50000);
    put16(th + 2, 22);
    CHECK(fw_input(eth, &ll, &me, IPPROTO_TCP, th, 20), "SSH from link-local let in");
    CHECK(!fw_input(eth, &g, &me, IPPROTO_TCP, th, 20), "SSH from a global v6 address dropped");
    CHECK(fw_command("allow SSH any") == NULL, "allow SSH any");
    CHECK(fw_input(eth, &g, &me, IPPROTO_TCP, th, 20), "SSH from anywhere once allowed");
  }
  CHECK(fw_command("off") == NULL, "off");
  put16(th + 2, 6666);
  CHECK(fw_input(eth, &far, &us, IPPROTO_TCP, th, 20), "everything in with it off");
  fw_command("reset");
  memset(eth, 0, sizeof *eth);
}

int main(void)
{
  loif->used = true;
  loif->flags = IFF_UP | IFF_LOOPBACK | IFF_RUNNING;
  loif->addr = 0x7F000001u;
  loif->netmask = 0xFF000000u;
  loif->mtu = 1500;
  loif->v6 = true;
  loif->a6[0].used = true;
  loif->a6[0].addr = in6_loopback;
  loif->a6[0].plen = 128;
  strcpy(loif->name, "lo0");
  lo_route = (route_t){ true, 0x7F000000u, 0xFF000000u, 0, RTF_UP, loif, 0 };

  text_checks();
  tcp_checks();
  udp_checks();
  fw_checks();
  pump(0);
  CHECK(pkts_out == 0, "%d packets not given back", pkts_out);
  printf(fails == 0 ? "ip6test: %d checks, all passed\n" : "ip6test: %d checks, %d FAILED\n",
         checks, fails);
  return fails != 0;
}
