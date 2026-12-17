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

/* Host test of the socket handles (c.socket, c.tcp, c.udp built in, IP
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
void          route_if_changed(ifnet_t *ifp) { (void)ifp; }
int           route_add_if(uint32_t d, uint32_t m, ifnet_t *i, unsigned f)
{ (void)d; (void)m; (void)i; (void)f; return 0; }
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

/* IP: every datagram queued, and pump() hands them to the protocol. */
static struct seg { pkt_t *p; uint32_t src, dst; unsigned proto; } q[4096];
static unsigned qh, qt;

int ip_output(pkt_t *p, uint32_t src, uint32_t dst, unsigned proto, unsigned ttl, bool bc)
{
  (void)ttl; (void)bc;
  if (qt - qh >= 4096) {
    pkt_free(p);
    return ENOBUFS;
  }
  q[qt++ % 4096] = (struct seg){ p, src, dst, proto };
  return 0;
}

/* Segments delivered, and the timers run, for cs centiseconds. */
static void pump(unsigned cs)
{
  for (unsigned t = 0; t <= cs; t++) {
    while (qh != qt) {
      struct seg s = q[qh++ % 4096];
      if (s.proto == IPPROTO_TCP)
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

/* --- the program's side ------------------------------------------------------ */

static int  fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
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

static sockaddr_in_t addr(uint16_t port)
{
  sockaddr_in_t a = { 16, AF_INET, htons_(port), htonl_(0x7F000001u), { 0 } };
  return a;
}

static int nbio_socket(unsigned type)
{
  int  e, one = 1;
  long s = sw(Socket_Creat, AF_INET, type, 0, &e);
  if (e != 0)
    return -e;
  sw(Socket_Ioctl, s, (long)FIONBIO, (long)&one, &e);
  return (int)s;
}

static unsigned count_all(void)
{
  unsigned n = 0;
  for (unsigned i = 0; i < SOALLSIZE; i++)
    n += soall[i] != NULL;
  return n;
}
static unsigned count_handles(void)
{
  unsigned n = 0;
  for (unsigned i = 0; i < SOCKTABSIZE; i++)
    n += socktab[i] != NULL;
  return n;
}
static unsigned count_timewait(void)
{
  unsigned n = 0;
  for (unsigned i = 0; i < SOALLSIZE; i++)
    if (soall[i] != NULL && soall[i]->tcb != NULL && strcmp(tcp_state_name(soall[i]), "TIME_WAIT") == 0)
      n++;
  return n;
}

/* One rd-style exchange: the client connects, the server accepts, writes,
 * and closes first; the client reads to the end and closes.  The server's
 * end is left in TIME_WAIT. */
static bool exchange(int listener)
{
  sockaddr_in_t a = addr(5400), from;
  int           from_len = sizeof from, e;
  char          buf[16];
  int           c = nbio_socket(SOCK_STREAM);
  long          s, n;

  if (c < 0) {
    CHECK(0, "socket() refused: %d", -c);
    return false;
  }
  sw(Socket_Connect, c, (long)&a, sizeof a, &e);
  CHECK(e == EINPROGRESS || e == 0, "connect: %d", e);
  pump(0);
  s = sw(Socket_Accept, listener, (long)&from, (long)&from_len, &e);
  if (e != 0) {
    CHECK(0, "accept: %d", e);
    return false;
  }
  sw(Socket_Write, s, (long)"ok", 2, &e);
  CHECK(e == 0, "write: %d", e);
  sw(Socket_Close, s, 0, 0, &e);
  CHECK(e == 0, "server close: %d", e);
  pump(30);
  n = sw(Socket_Read, c, (long)buf, sizeof buf, &e);
  CHECK(e == 0 && n == 2, "client read: %ld %d", n, e);
  n = sw(Socket_Read, c, (long)buf, sizeof buf, &e);
  CHECK(e == 0 && n == 0, "client EOF: %ld %d", n, e);
  sw(Socket_Close, c, 0, 0, &e);
  pump(30);
  return true;
}

int main(void)
{
  sockaddr_in_t a = addr(5400);
  int           e, listener, one = 1;
  unsigned      most_all = 0;

  loif->used = true;
  loif->flags = IFF_UP | IFF_LOOPBACK | IFF_RUNNING;
  loif->addr = 0x7F000001u;
  loif->netmask = 0xFF000000u;
  loif->mtu = 1500;
  strcpy(loif->name, "lo0");
  lo_route = (route_t){ true, 0x7F000000u, 0xFF000000u, 0, RTF_UP, loif, 0 };

  listener = nbio_socket(SOCK_STREAM);
  (void)one;
  sw(Socket_Bind, listener, (long)&a, sizeof a, &e);
  CHECK(e == 0, "bind: %d", e);
  sw(Socket_Listen, listener, 5, 0, &e);
  CHECK(e == 0, "listen: %d", e);

  /* 1. rd's pattern, 2000 times in a row (TIME_WAIT is 60 s; this takes
   * 2000 * 0.6 s of the stack's clock, so up to 100 at once, and soall
   * would fill without the reaping only past 1024). */
  for (int i = 0; i < 2000; i++) {
    if (!exchange(listener))
      break;
    if (count_all() > most_all)
      most_all = count_all();
    CHECK(count_handles() == 1, "after %d: %u handles in use", i, count_handles());
    if (fails > 10)
      return 1;
  }
  printf("2000 exchanges: %u TIME_WAITs now, at most %u sockets at once, %u handles in use\n",
         count_timewait(), most_all, count_handles());
  CHECK(count_timewait() >= 90, "the TIME_WAITs should still be there (%u)", count_timewait());

  /* 2. 2MSL later they are all gone. */
  pump(6200);
  CHECK(count_timewait() == 0, "%u TIME_WAITs left after 2MSL", count_timewait());
  CHECK(count_all() == 1, "%u sockets left, the listener's only expected", count_all());

  /* 3. A burst faster than TIME_WAIT ends: 1100 exchanges with no time
   * between, which fills soall; the oldest TIME_WAIT is reaped each time. */
  {
    sockaddr_in_t b = addr(5400), from;
    int           from_len = sizeof from;
    unsigned      done = 0;
    for (int i = 0; i < 1100; i++) {
      int c = nbio_socket(SOCK_STREAM);
      long s;
      if (c < 0) { CHECK(0, "burst %d: socket() %d", i, -c); break; }
      sw(Socket_Connect, c, (long)&b, sizeof b, &e);
      pump(0);
      s = sw(Socket_Accept, listener, (long)&from, (long)&from_len, &e);
      if (e != 0) { CHECK(0, "burst %d: accept %d", i, e); break; }
      sw(Socket_Close, s, 0, 0, &e);
      pump(0);
      sw(Socket_Close, c, 0, 0, &e);
      pump(0);
      done++;
    }
    printf("burst of %u: %u sockets, %u TIME_WAITs, %u handles\n", done, count_all(),
           count_timewait(), count_handles());
    CHECK(done == 1100, "burst stopped at %u", done);
    CHECK(count_all() <= SOALLSIZE, "soall over its size");
    pump(6200);
    CHECK(count_all() == 1, "%u sockets left after the burst's 2MSL", count_all());
  }

  /* 3b. The window (06/12/2026, twifirate): a receiver that does not
   * read takes a whole 64 KB window (h.inet SB_RCV_BYTES; it was 16 KB,
   * which held Wi-Fi to 16 KB a round trip) while the sender keeps up to
   * 64 KB more in its own ring (SB_SND_BYTES); then everything written
   * arrives, in order, as the receiver reads. */
  {
    static uint8_t out[300000], in[300000];
    sockaddr_in_t  b = addr(5400), from;
    int            from_len = sizeof from, c;
    unsigned       written = 0, got = 0;
    long           n, s;

    for (unsigned i = 0; i < sizeof out; i++)
      out[i] = (uint8_t)(i * 7u + (i >> 8));
    c = nbio_socket(SOCK_STREAM);
    sw(Socket_Connect, c, (long)&b, sizeof b, &e);
    pump(0);
    s = sw(Socket_Accept, listener, (long)&from, (long)&from_len, &e);
    CHECK(e == 0, "window: accept %d", e);
    for (int round = 0; round < 200 && e == 0; round++) {
      n = sw(Socket_Write, c, (long)(out + written), (long)(sizeof out - written), &e);
      if (e == 0 && n > 0)
        written += (unsigned)n;
      e = 0;
      pump(10);
    }
    printf("window: %u bytes written with nothing read, %u in the receiver's ring, %u in the "
           "sender's\n", written, socktab[s]->rcv.count, socktab[c]->snd.count);
    CHECK(socktab[s]->rcv.size == SB_RCV_BYTES && socktab[s]->rcv.count > 60000u,
          "window: the receiver took %u of a %u-byte ring", socktab[s]->rcv.count,
          socktab[s]->rcv.size);
    CHECK(socktab[c]->snd.size >= SB_SND_BYTES && written > 120000u,
          "window: %u written (a %u-byte send ring)", written, socktab[c]->snd.size);
    for (int round = 0; round < 5000 && got < sizeof out; round++) {
      n = sw(Socket_Read, s, (long)(in + got), (long)(sizeof in - got), &e);
      if (e == 0 && n > 0)
        got += (unsigned)n;
      if (written < sizeof out) {
        n = sw(Socket_Write, c, (long)(out + written), (long)(sizeof out - written), &e);
        if (e == 0 && n > 0)
          written += (unsigned)n;
      }
      pump(1);
    }
    CHECK(got == sizeof out && memcmp(in, out, sizeof out) == 0,
          "window: %u of %u bytes arrived, %s", got, (unsigned)sizeof out,
          memcmp(in, out, got) == 0 ? "in order" : "not as sent");
    sw(Socket_Close, c, 0, 0, &e);
    sw(Socket_Close, s, 0, 0, &e);
    pump(6200);
    CHECK(count_all() == 1, "%u sockets after the window test", count_all());
  }

  /* 4. Every handle taken: Accept is EMFILE and the connection waits. */
  {
    int  udp[SOCKTABSIZE], nudp = 0, c, from_len;
    long s;
    sockaddr_in_t from;
    c = nbio_socket(SOCK_STREAM);
    sw(Socket_Connect, c, (long)&a, sizeof a, &e);
    pump(0);
    while (nudp < SOCKTABSIZE && (udp[nudp] = nbio_socket(SOCK_DGRAM)) >= 0)
      nudp++;
    CHECK(udp[nudp] == -EMFILE, "socket() with the table full: %d", udp[nudp]);
    from_len = sizeof from;
    s = sw(Socket_Accept, listener, (long)&from, (long)&from_len, &e);
    CHECK(e == EMFILE, "accept with no handle free: %d", e);
    sw(Socket_Close, udp[--nudp], 0, 0, &e);
    from_len = sizeof from;
    s = sw(Socket_Accept, listener, (long)&from, (long)&from_len, &e);
    CHECK(e == 0, "accept once a handle is free: %d", e);
    sw(Socket_Close, s, 0, 0, &e);
    sw(Socket_Close, c, 0, 0, &e);
    while (nudp > 0)
      sw(Socket_Close, udp[--nudp], 0, 0, &e);
    pump(6200);
    CHECK(count_all() == 1, "%u sockets after the full table", count_all());
  }

  /* 5. Connections waiting when the listener closes go with it. */
  {
    int cs[3];
    for (int i = 0; i < 3; i++) {
      cs[i] = nbio_socket(SOCK_STREAM);
      sw(Socket_Connect, cs[i], (long)&a, sizeof a, &e);
    }
    pump(0);
    CHECK(count_all() == 7, "3 clients, 3 waiting, a listener: %u", count_all());
    sw(Socket_Close, listener, 0, 0, &e);
    pump(30);
    for (int i = 0; i < 3; i++)
      sw(Socket_Close, cs[i], 0, 0, &e);
    pump(6200);
    pump(6200);
    CHECK(count_all() == 0, "%u sockets after the listener went", count_all());
    CHECK(count_handles() == 0, "%u handles after the listener went", count_handles());
  }

  pump(0);
  CHECK(pkts_out == 0, "%d packets not given back", pkts_out);
  printf(fails == 0 ? "socktest: all passed\n" : "socktest: %d FAILED\n", fails);
  return fails != 0;
}
