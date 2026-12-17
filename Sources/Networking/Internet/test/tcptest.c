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

/* Host test of modern TCP (c.tcp, Doc.Plans.NetworkStack): both ends of
 * each connection are this stack's, joined by a simulated path with a
 * delay each way, a bottleneck rate with a queue, and losses chosen by
 * the test; every segment is looked at on the way (its options, window,
 * flags).  The clock is a millisecond one, run a millisecond at a time.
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
static uint32_t now_ms = 100000;
static int     pkts_out;

void          inet_lock(void) {}
void          inet_unlock(void) {}
unsigned long inet_now(void) { return now_ms / 10u; }
uint32_t      inet_ms(void) { return now_ms; }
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

/* --- the path ------------------------------------------------------------------ */

#define SERVER_PORT 5001
/* Direction 0 is towards the server (the client's sending), 1 back. */
typedef struct {
  uint32_t delay_ms;          /* one way */
  uint32_t rate;              /* bytes a millisecond, 0 for no bottleneck */
  uint32_t queue;             /* bytes the bottleneck holds, 0 for no limit */
  uint32_t busy_until_us;     /* the bottleneck's, in microseconds of now_ms */
} dir_t;
static dir_t dirs[2];

/* A segment as it went, parsed. */
typedef struct {
  int      dir;
  unsigned flags, win, len, hl;
  uint32_t seq, ack;
  bool     mss, ws, ts, sackperm;
  unsigned mssv, wsv, nsack;
  uint32_t tsval, tsecr, sack[4][2];
} seg_t;

/* The test's say over each segment: drop it (true). */
static bool (*drop_hook)(const seg_t *s);
static void (*seen_hook)(const seg_t *s);
static unsigned tail_drops;

/* Each direction a FIFO: its segments arrive in the order they went. */
#define QSIZE 65536u
static struct q { pkt_t *p; uint32_t src, dst, at_us; uint8_t tos; } q[2][QSIZE];

/* A router on the way out (step 5): datagrams over router_mtu dropped, an
 * ICMP fragmentation needed for each (if router_icmp) given to TCP a pump
 * later; ce_hook marks a segment Congestion Experienced. */
static unsigned router_mtu, router_icmp_mtu, icmp_sent;
static bool     router_icmp, icmp_pending;
static uint8_t  icmp_quote[28];
static bool   (*ce_hook)(const seg_t *s);
static uint8_t  seg_tos[2];              /* the TOS of the last data segment each way */
static unsigned qh[2], qt[2], qn;

static void parse(const uint8_t *th, size_t len, seg_t *s)
{
  memset(s, 0, sizeof *s);
  s->dir = get16(th + 2) == SERVER_PORT ? 0 : 1;
  s->seq = get32(th + 4);
  s->ack = get32(th + 8);
  s->hl = (th[12] >> 4) * 4u;
  s->flags = th[13];
  s->win = get16(th + 14);
  s->len = (unsigned)len - s->hl;
  for (unsigned o = 20; o < s->hl;) {
    unsigned k = th[o];
    if (k == 0)
      break;
    if (k == 1) {
      o++;
      continue;
    }
    unsigned ol = th[o + 1];
    if (k == 2) { s->mss = true; s->mssv = get16(th + o + 2); }
    if (k == 3) { s->ws = true; s->wsv = th[o + 2]; }
    if (k == 4) s->sackperm = true;
    if (k == 8) { s->ts = true; s->tsval = get32(th + o + 2); s->tsecr = get32(th + o + 6); }
    if (k == 5)
      for (unsigned i = 0; i < (ol - 2) / 8 && i < 4; i++, s->nsack++) {
        s->sack[i][0] = get32(th + o + 2 + 8 * i);
        s->sack[i][1] = get32(th + o + 6 + 8 * i);
      }
    o += ol;
  }
}

int ip_output(pkt_t *p, uint32_t src, uint32_t dst, unsigned proto, unsigned ttl, bool bc)
{
  seg_t    s;
  dir_t   *d;
  uint32_t now_us = now_ms * 1000u, start, size;

  (void)ttl; (void)bc;
  if (proto != IPPROTO_TCP || qn >= QSIZE - 1) {
    pkt_free(p);
    return proto != IPPROTO_TCP ? 0 : ENOBUFS;
  }
  parse(p->data, p->len, &s);
  if (seen_hook != NULL)
    seen_hook(&s);
  if (drop_hook != NULL && drop_hook(&s)) {
    pkt_free(p);
    return 0;
  }
  if (router_mtu != 0 && s.dir == 0 && p->len + 20 > router_mtu) {
    if (router_icmp && !icmp_pending) {
      uint8_t *ip = icmp_quote;
      memset(ip, 0, 20);
      ip[0] = 0x45;
      put16(ip + 2, (unsigned)p->len + 20);
      ip[9] = IPPROTO_TCP;
      put32(ip + 12, src);
      put32(ip + 16, dst);
      memcpy(ip + 20, p->data, 8);
      icmp_pending = true;
      icmp_sent++;
    }
    pkt_free(p);
    return 0;
  }
  {
    uint8_t tos = ip_next_tos;
    if (s.len != 0)
      seg_tos[s.dir] = tos;
    if (ce_hook != NULL && (tos & 3u) != 0 && ce_hook(&s))
      tos |= 3u;
    ip_next_tos = tos;                   /* for the queue entry below */
  }
  d = &dirs[s.dir];
  size = (uint32_t)p->len + 40u;
  start = (int32_t)(d->busy_until_us - now_us) > 0 ? d->busy_until_us : now_us;
  if (d->rate != 0) {
    if (d->queue != 0 && (uint64_t)(start - now_us) * d->rate / 1000u > d->queue) {
      tail_drops++;
      pkt_free(p);
      return 0;
    }
    d->busy_until_us = start + size * 1000u / d->rate;
    start = d->busy_until_us;
  }
  q[s.dir][qt[s.dir]++ % QSIZE] = (struct q){ p, src, dst, start + d->delay_ms * 1000u, ip_next_tos };
  ip_next_tos = 0;
  qn++;
  return 0;
}

/* Due segments delivered (in the order sent) and the timers run, for ms
 * milliseconds. */
static void deliver_due(void)
{
  uint32_t now_us = now_ms * 1000u;

  for (;;) {
    int d = -1;
    for (int i = 0; i < 2; i++)
      if (qh[i] != qt[i] && (int32_t)(q[i][qh[i] % QSIZE].at_us - now_us) <= 0 &&
          (d < 0 || (int32_t)(q[i][qh[i] % QSIZE].at_us - q[d][qh[d] % QSIZE].at_us) < 0))
        d = i;
    if (d < 0)
      return;
    struct q s = q[d][qh[d]++ % QSIZE];
    qn--;
    /* An IP header in front, as c.ip leaves it, for the ECN field. */
    s.p->data -= 20;
    s.p->len += 20;
    memset(s.p->data, 0, 20);
    s.p->data[0] = 0x45;
    s.p->data[1] = s.tos;
    tcp_input(s.p, s.src, s.dst, 20);
  }
}

static void pump(uint32_t ms)
{
  for (uint32_t t = 0; t <= ms; t++) {
    if (icmp_pending) {
      icmp_pending = false;
      tcp_mtu_notify(icmp_quote, sizeof icmp_quote, router_icmp_mtu);
    }
    deliver_due();
    if (t < ms) {
      now_ms++;
      tcp_timer();
    }
  }
}

static void path(uint32_t delay_ms, uint32_t rate, uint32_t queue)
{
  for (int i = 0; i < 2; i++)
    dirs[i] = (dir_t){ delay_ms, rate, queue, 0 };
}

/* --- the program's side ------------------------------------------------------ */

static int  fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                            printf(__VA_ARGS__); printf("\n"); } } while (0)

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

static sockaddr_in_t addr(uint16_t port)
{
  sockaddr_in_t a = { 16, AF_INET, htons_(port), htonl_(0x7F000001u), { 0 } };
  return a;
}

static int nbio_socket(void)
{
  int  e, one = 1;
  long s = sw(Socket_Creat, AF_INET, SOCK_STREAM, 0, 0, 0, &e);
  if (e != 0)
    return -e;
  sw(Socket_Ioctl, s, (long)FIONBIO, (long)&one, 0, 0, &e);
  return (int)s;
}

static int listener = -1;

static int listen_on(void)
{
  sockaddr_in_t a = addr(SERVER_PORT);
  int           e, s = nbio_socket();
  sw(Socket_Bind, s, (long)&a, sizeof a, 0, 0, &e);
  CHECK(e == 0, "bind %d", e);
  sw(Socket_Listen, s, 5, 0, 0, 0, &e);
  CHECK(e == 0, "listen %d", e);
  return s;
}

/* A connection made: c the client's end, s the server's; false if not. */
static bool connect_pair(int *c, int *s, uint32_t wait_ms)
{
  sockaddr_in_t a = addr(SERVER_PORT), from;
  int           e, from_len = sizeof from;

  *c = nbio_socket();
  sw(Socket_Connect, *c, (long)&a, sizeof a, 0, 0, &e);
  pump(wait_ms);
  *s = (int)sw(Socket_Accept, listener, (long)&from, (long)&from_len, 0, 0, &e);
  return e == 0;
}

static void close_pair(int c, int s)
{
  int e;
  sw(Socket_Close, c, 0, 0, 0, 0, &e);
  sw(Socket_Close, s, 0, 0, 0, 0, &e);
  pump(500);
}

static unsigned count_all(void)
{
  unsigned n = 0;
  for (unsigned i = 0; i < SOALLSIZE; i++)
    n += soall[i] != NULL;
  return n;
}

/* Bulk: total bytes from c to s, the receiver reading everything every
 * millisecond, the sender keeping its ring full.  Returns the ms taken
 * (0 if it did not finish in limit_ms), and checks every byte. */
static uint8_t *pattern;
static unsigned bulk_got;
static uint32_t bulk(int c, int s, unsigned total, uint32_t limit_ms)
{
  static uint8_t in[1 << 20];
  unsigned written = 0, got = 0;
  uint32_t start = now_ms;
  bool     same = true;
  int      e;

  while (got < total && now_ms - start < limit_ms) {
    long n;
    if (written < total) {
      n = sw(Socket_Write, c, (long)(pattern + written), (long)(total - written), 0, 0, &e);
      if (e == 0 && n > 0)
        written += (unsigned)n;
    }
    do {
      n = sw(Socket_Read, s, (long)in, sizeof in, 0, 0, &e);
      if (e == 0 && n > 0) {
        if (memcmp(in, pattern + got, (size_t)n) != 0)
          same = false;
        got += (unsigned)n;
      }
    } while (e == 0 && n > 0);
    pump(1);
#ifdef TCP_DEBUG
    if ((now_ms - start) % 1000 == 0) {
      tcpcb_t *tp = socktab[c]->tcb;
      printf("bulk %u ms: got %u cwnd %u ssthresh %u snd_wnd %u flight %u sndcount %u sndsize %u rcvsize %u rcvcount %u\n",
             now_ms - start, got, tp->snd_cwnd, tp->snd_ssthresh, tp->snd_wnd, tp->snd_max - tp->snd_una,
             socktab[c]->snd.count, socktab[c]->snd.size, socktab[s]->rcv.size, socktab[s]->rcv.count);
    }
#endif
  }
  CHECK(same, "bulk: the bytes that arrived are not what was sent");
  bulk_got = got;
  return got == total ? now_ms - start : 0;
}

/* --- the tests ----------------------------------------------------------------- */

static seg_t syn, synack, firstdata;
static unsigned data_segs, data_with_ts;
static uint32_t max_win_seen[2];
static void watch_hs(const seg_t *s)
{
  if ((s->flags & (TH_SYN | TH_ACK)) == TH_SYN)
    syn = *s;
  else if ((s->flags & (TH_SYN | TH_ACK)) == (TH_SYN | TH_ACK))
    synack = *s;
  else if (s->len > 0) {
    if (data_segs++ == 0)
      firstdata = *s;
    data_with_ts += s->ts;
  }
  if ((s->flags & TH_SYN) == 0 && s->win > max_win_seen[s->dir])
    max_win_seen[s->dir] = s->win;
}

/* 1. RFC 7323's options on the handshake and after; the window scaled. */
static void test_options(void)
{
  int c, s;
  memset(&syn, 0, sizeof syn);
  seen_hook = watch_hs;
  path(1, 0, 0);
  CHECK(connect_pair(&c, &s, 20), "connect");
  CHECK(syn.mss && syn.mssv == 1460, "SYN's MSS %u", syn.mssv);
  CHECK(syn.ws && syn.wsv == 7, "SYN's window scale %d %u", syn.ws, syn.wsv);
  CHECK(syn.ts && syn.tsval != 0 && syn.tsecr == 0, "SYN's timestamps %d %u %u", syn.ts, syn.tsval, syn.tsecr);
  CHECK(syn.win == 65535, "SYN's window %u (unscaled, at most 65535)", syn.win);
  CHECK(syn.sackperm && synack.sackperm, "SACK permitted: SYN %d SYN-ACK %d", syn.sackperm, synack.sackperm);
  CHECK(synack.ws && synack.wsv == 7 && synack.ts && synack.tsecr == syn.tsval,
        "SYN-ACK: ws %d/%u ts %d echo %u (SYN's %u)", synack.ws, synack.wsv, synack.ts, synack.tsecr, syn.tsval);
  data_segs = data_with_ts = 0;
  max_win_seen[0] = max_win_seen[1] = 0;
  CHECK(bulk(c, s, 200000, 5000) != 0, "200 KB over a 2 ms path");
  CHECK(data_segs > 0 && data_with_ts == data_segs, "%u of %u data segments with timestamps", data_with_ts, data_segs);
  CHECK(firstdata.len == 1448, "a full segment carries %u bytes (1460 less 12 of timestamps)", firstdata.len);
  CHECK(max_win_seen[1] == SB_RCV_BYTES >> 7 || max_win_seen[1] > SB_RCV_BYTES >> 7,
        "the receiver's window field %u (its 64 KB ring >> 7 is %u)", max_win_seen[1], SB_RCV_BYTES >> 7);
  CHECK(socktab[s]->tcb->snd_scale == 7 && socktab[c]->tcb->snd_scale == 7, "both ends scale by 7");
  close_pair(c, s);
  seen_hook = NULL;
}

/* 2. Autotuning: over a 100 ms round trip with no bottleneck, the receive
 * ring grows from 64 KB until the window keeps the path full, and the
 * transfer runs at many times 64 KB a round trip. */
#ifdef TCP_DEBUG
static void trace(const seg_t *s)
{
  static int lines;
  if (lines++ < 70)
    printf("%u %s seq %u ack %u len %u win %u fl %x\n", now_ms, s->dir ? "<-" : "->", s->seq, s->ack, s->len, s->win, s->flags);
}
#endif
static void test_autotune(void)
{
  int      c, s;
  uint32_t ms;
  unsigned total = 30u << 20;

  path(50, 0, 0);
#ifdef TCP_DEBUG
  seen_hook = trace;
#endif
  CHECK(connect_pair(&c, &s, 200), "connect over 100 ms");
  ms = bulk(c, s, total, 60000);
  CHECK(ms != 0, "30 MB over 100 ms did not finish in 60 s");
  printf("autotune: 30 MB over a 100 ms round trip in %u ms (%.1f MB/s; 64 KB a round trip is 0.66);"
         " rings %u (receive) %u (send)\n", ms, ms ? total / 1e3 / ms : 0.0,
         socktab[s]->rcv.size, socktab[c]->snd.size);
  CHECK(socktab[s]->rcv.size >= (2u << 20), "the receive ring grew only to %u", socktab[s]->rcv.size);
  CHECK(socktab[c]->snd.size >= (2u << 20), "the send ring grew only to %u", socktab[c]->snd.size);
  CHECK(ms != 0 && total / 1e3 / ms > 10.0, "30 MB at %.1f MB/s", ms ? total / 1e3 / ms : 0.0);
  close_pair(c, s);
}

/* 3. SO_RCVBUF stops the receive ring growing (and sizes it). */
static void test_rcvbuf(void)
{
  int      c, s, e, v = 32768;
  uint32_t ms;
  int      l2;
  sockaddr_in_t a = addr(SERVER_PORT + 1), from;
  int      from_len = sizeof from;

  path(50, 0, 0);
  l2 = nbio_socket();
  sw(Socket_Setsockopt, l2, SOL_SOCKET, SO_RCVBUF, (long)&v, 4, &e);
  CHECK(e == 0, "SO_RCVBUF %d", e);
  sw(Socket_Bind, l2, (long)&a, sizeof a, 0, 0, &e);
  sw(Socket_Listen, l2, 5, 0, 0, 0, &e);
  c = nbio_socket();
  sw(Socket_Connect, c, (long)&a, sizeof a, 0, 0, &e);
  pump(200);
  s = (int)sw(Socket_Accept, l2, (long)&from, (long)&from_len, 0, 0, &e);
  CHECK(e == 0, "accept %d", e);
  ms = bulk(c, s, 2u << 20, 60000);
  CHECK(ms != 0, "2 MB with a fixed ring");
  CHECK(socktab[s]->rcv.size == 65536 && !socktab[s]->rcv_auto,
        "SO_RCVBUF 32768 (65536 as Linux doubles it) on the listener: the accepted ring is %u, auto %d",
        socktab[s]->rcv.size, socktab[s]->rcv_auto);
  close_pair(c, s);
  sw(Socket_Close, l2, 0, 0, 0, 0, &e);
  pump(100);
}

/* 4. PAWS: a copy of an old segment, timestamp and all, sent again after
 * the sequence numbers it carried have come round, is dropped. */
static pkt_t   *saved;
static uint32_t saved_src, saved_dst;
static bool keep_first_data(const seg_t *s)
{
  (void)s;
  return false;
}
static void test_paws(void)
{
  int      c, s, e;
  unsigned before;
  uint8_t  buf[4096];
  long     n;
  uint32_t seq;
  tcpcb_t *tp;

  path(1, 0, 0);
  CHECK(connect_pair(&c, &s, 20), "connect");
  CHECK(bulk(c, s, 10000, 2000) != 0, "10 KB");
  tp = socktab[s]->tcb;
  /* A segment that is "new" by its sequence number (rcv_nxt) but has a
   * timestamp older than ts_recent: as one from a previous use of the
   * sequence space would be. */
  {
    pkt_t   *p = pkt_get();
    uint8_t *th = p->data;
    naddr_t  l, f;
    seq = tp->rcv_nxt;
    memset(th, 0, 32 + 100);
    put16(th, socktab[c]->lport);
    put16(th + 2, SERVER_PORT);
    put32(th + 4, seq);
    put32(th + 8, tp->snd_nxt);
    th[12] = (32 / 4) << 4;
    th[13] = TH_ACK;
    put16(th + 14, 1000);
    th[20] = 1; th[21] = 1; th[22] = 8; th[23] = 10;
    put32(th + 24, tp->ts_recent - 1000);
    put32(th + 28, 0);
    memset(th + 32, 'X', 100);
    p->len = 132;
    so_local(socktab[c], &l);
    so_foreign(socktab[c], &f);
    put16(th + 16, in_cksum(th, p->len, na_pseudo(&l, &f, IPPROTO_TCP, p->len)));
    before = inetstat.tcps_rcvduppack;
    tcp_input(p, 0x7F000001u, 0x7F000001u, 0);
  }
  pump(5);
  CHECK(inetstat.tcps_rcvduppack == before + 1, "PAWS did not count it a duplicate");
  CHECK(tp->rcv_nxt == seq, "PAWS let an old segment's bytes in");
  n = sw(Socket_Read, s, (long)buf, sizeof buf, 0, 0, &e);
  CHECK(e != 0 || n <= 0, "the receiver read %ld bytes of an old segment", n);
  (void)keep_first_data; (void)saved; (void)saved_src; (void)saved_dst;
  close_pair(c, s);
}

/* 5. A peer that offers neither window scaling nor timestamps (a 4.4BSD
 * SYN, MSS alone): the SYN-ACK answers with the MSS alone and the window
 * stays within 16 bits, unscaled. */
static seg_t answer;
static void watch_answer(const seg_t *s)
{
  if (s->dir == 1)
    answer = *s;
}
static void test_old_peer(void)
{
  pkt_t   *p = pkt_get();
  uint8_t *th = p->data;
  naddr_t  l = { false, 0x7F000001u, { { 0 } }, 0 }, f = l;

  path(1, 0, 0);
  memset(th, 0, 24);
  put16(th, 40000);
  put16(th + 2, SERVER_PORT);
  put32(th + 4, 12345);
  th[12] = (24 / 4) << 4;
  th[13] = TH_SYN;
  put16(th + 14, 8192);
  th[20] = 2; th[21] = 4; put16(th + 22, 1460);
  p->len = 24;
  put16(th + 16, in_cksum(th, p->len, na_pseudo(&l, &f, IPPROTO_TCP, p->len)));
  memset(&answer, 0, sizeof answer);
  seen_hook = watch_answer;
  tcp_input(p, 0x7F000001u, 0x7F000001u, 0);
  seen_hook = NULL;
  CHECK((answer.flags & (TH_SYN | TH_ACK)) == (TH_SYN | TH_ACK), "no SYN-ACK");
  CHECK(answer.mss && !answer.ws && !answer.ts && !answer.sackperm,
        "the SYN-ACK to an old peer: mss %d ws %d ts %d sackperm %d", answer.mss, answer.ws,
        answer.ts, answer.sackperm);
  CHECK(answer.hl == 24, "header %u bytes", answer.hl);
  /* The connection stays half open: let the SYN-ACK retransmissions and
   * the connection-establishment timer end it. */
  {
    unsigned i;
    for (i = 0; i < 400 && count_all() > 1; i++)
      pump(1000);
    CHECK(count_all() == 1, "the half-open connection is still there (%u sockets)", count_all());
  }
  while (qn > 0)
    pump(100);
}


/* --- step 2: SACK, RFC 6675, NewReno, limited transmit --------------------------- */

/* Data segments dropped by their order among the first transmissions. */
static uint32_t drop_seqs[8];
static unsigned ndrop_seqs, dropped;
static bool drop_listed(const seg_t *s)
{
  if (s->dir != 0 || s->len == 0)
    return false;
  for (unsigned i = 0; i < ndrop_seqs; i++)
    if (drop_seqs[i] == s->seq) {
      drop_seqs[i] = 0x5A5A5A5Au;          /* once: the resend goes through */
      dropped++;
      return true;
    }
  return false;
}

/* Three segments lost from one window of a long transfer, on a 100 ms path. */
static void lose_three(bool sack, uint32_t *ms_out, unsigned *rexmits, unsigned *rtos)
{
  int      c, s;
  tcpcb_t *tp;
  unsigned r0, t0;
  uint32_t ms;

  tcp_do_sack = sack;
  path(50, 0, 0);
  CHECK(connect_pair(&c, &s, 200), "connect");
  tp = socktab[c]->tcb;
  CHECK(((tp->t_flags & TF_SACK_PERMIT) != 0) == sack, "SACK permitted %d, wanted %d",
        (tp->t_flags & TF_SACK_PERMIT) != 0, sack);
  /* The 50th, 53rd and 56th segments, counted from the first. */
  ndrop_seqs = 3;
  dropped = 0;
  drop_seqs[0] = tp->snd_una + 49u * 1448u;
  drop_seqs[1] = tp->snd_una + 52u * 1448u;
  drop_seqs[2] = tp->snd_una + 55u * 1448u;
  drop_hook = drop_listed;
  r0 = inetstat.tcps_sndrexmitpack;
  t0 = inetstat.tcps_rexmttimeo;
  ms = bulk(c, s, 400000, 30000);
  drop_hook = NULL;
  CHECK(dropped == 3, "%u of the 3 dropped", dropped);
  *ms_out = ms;
  *rexmits = inetstat.tcps_sndrexmitpack - r0;
  *rtos = inetstat.tcps_rexmttimeo - t0;
  close_pair(c, s);
  tcp_do_sack = true;
}

static void test_sack_recovery(void)
{
  uint32_t ms_sack, ms_reno;
  unsigned rx_sack, rx_reno, rto_sack, rto_reno;

  lose_three(true, &ms_sack, &rx_sack, &rto_sack);
  lose_three(false, &ms_reno, &rx_reno, &rto_reno);
  printf("three losses in a window, 400 KB over 100 ms: SACK %u ms, %u resent, %u timeouts; "
         "NewReno %u ms, %u resent, %u timeouts\n", ms_sack, rx_sack, rto_sack, ms_reno, rx_reno, rto_reno);
  CHECK(ms_sack != 0 && rto_sack == 0 && rx_sack == 3, "SACK: %u resent, %u timeouts", rx_sack, rto_sack);
  CHECK(ms_reno != 0 && rto_reno == 0 && rx_reno == 3, "NewReno: %u resent, %u timeouts", rx_reno, rto_reno);
  /* NewReno repairs a hole a round trip; SACK all three in one. */
  CHECK(ms_reno >= ms_sack + 150, "NewReno (%u ms) should take two round trips more than SACK (%u ms)",
        ms_reno, ms_sack);
}

/* The receiver's SACK blocks: newest first, at most 3 beside timestamps. */
static seg_t last_ack_seen;
static void watch_acks(const seg_t *s)
{
  if (s->dir == 1 && s->len == 0 && s->nsack >= last_ack_seen.nsack)
    last_ack_seen = *s;
}
static void test_sack_blocks(void)
{
  int      c, s, e;
  tcpcb_t *tp;
  uint32_t base;
  static uint8_t buf[100000];

  path(5, 0, 0);
  CHECK(connect_pair(&c, &s, 20), "connect");
  tp = socktab[c]->tcb;
  base = tp->snd_una;
  /* Segments 2, 4, 6 and 8 lost: the receiver holds 3, 5, 7 and 9 apart. */
  ndrop_seqs = 4;
  dropped = 0;
  for (unsigned i = 0; i < 4; i++)
    drop_seqs[i] = base + (1u + 2u * i) * 1448u;
  drop_hook = drop_listed;
  seen_hook = watch_acks;
  memset(&last_ack_seen, 0, sizeof last_ack_seen);
  sw(Socket_Write, c, (long)pattern, 9 * 1448, 0, 0, &e);
  pump(6);                                 /* the ACKs for 3..9 are on their way back */
  drop_hook = NULL;
  {
    tcpcb_t *rp = socktab[s]->tcb;
    CHECK(rp->rcv_numsacks == 4, "the receiver keeps %u blocks", rp->rcv_numsacks);
    CHECK(rp->rcv_sack[0][0] == base + 8u * 1448u && rp->rcv_sack[0][1] == base + 9u * 1448u,
          "the newest block first");
  }
  pump(10);
  CHECK(last_ack_seen.nsack == 3 && last_ack_seen.ts, "the most blocks an ACK carried was %u (3 fit beside timestamps)",
        last_ack_seen.nsack);
  seen_hook = NULL;
  pump(1000);
  CHECK(sw(Socket_Read, s, (long)buf, sizeof buf, 0, 0, &e) == 9 * 1448 && memcmp(buf, pattern, 9 * 1448) == 0,
        "all nine segments arrive in order");
  CHECK(socktab[s]->tcb->rcv_numsacks == 0, "no blocks once the holes are filled");
  close_pair(c, s);
}

/* Limited transmit: a window of three with the first lost gives only two
 * duplicates; the two new segments they send bring the third. */
static void test_limited_transmit(void)
{
  int      c, s;
  tcpcb_t *tp;
  unsigned t0;

  path(20, 0, 0);
  CHECK(connect_pair(&c, &s, 100), "connect");
  tp = socktab[c]->tcb;
  tp->snd_cwnd = tp->snd_ssthresh = 3u * tcp_smss(tp);
  ndrop_seqs = 1;
  dropped = 0;
  drop_seqs[0] = tp->snd_una;
  drop_hook = drop_listed;
  t0 = inetstat.tcps_rexmttimeo;
  CHECK(bulk(c, s, 20 * 1448, 5000) != 0, "20 segments");
  drop_hook = NULL;
  CHECK(inetstat.tcps_rexmttimeo == t0, "a window of three, one lost: %u timeouts (limited transmit should "
        "have brought a third duplicate ACK)", inetstat.tcps_rexmttimeo - t0);
  close_pair(c, s);
}

/* --- step 3: RFC 6298 timers, RFC 5681, CUBIC -------------------------------------- */

static uint32_t syn_times[4];
static unsigned nsyn;
static bool drop_first_syn(const seg_t *s)
{
  if (s->dir == 0 && (s->flags & TH_SYN) != 0) {
    if (nsyn < 4)
      syn_times[nsyn] = now_ms;
    if (nsyn++ == 0)
      return true;
  }
  return false;
}
static unsigned first_flight;
static uint32_t flight_start;
static void count_first_flight(const seg_t *s)
{
  if (s->dir == 0 && s->len != 0 && now_ms == flight_start)
    first_flight++;
}

static void test_rto(void)
{
  int      c, s, e;
  tcpcb_t *tp;

  /* A lost SYN is resent after RFC 6298's 1 s; the connection starts
   * with one segment (RFC 5681 3.1). */
  path(5, 0, 0);
  nsyn = 0;
  drop_hook = drop_first_syn;
  CHECK(connect_pair(&c, &s, 1100), "connect after a lost SYN");
  drop_hook = NULL;
  CHECK(nsyn == 2 && syn_times[1] - syn_times[0] == 1000, "the SYN resent after %u ms (1000 wanted)",
        nsyn >= 2 ? syn_times[1] - syn_times[0] : 0);
  tp = socktab[c]->tcb;
  CHECK(tp->snd_cwnd == tcp_smss(tp), "cwnd %u after a lost SYN (one segment, %u)", tp->snd_cwnd, tcp_smss(tp));
  close_pair(c, s);

  /* On a 2 ms path the RTO comes down to its floor, 200 ms. */
  path(1, 0, 0);
  CHECK(connect_pair(&c, &s, 20), "connect");
  CHECK(bulk(c, s, 200000, 2000) != 0, "200 KB");
  tp = socktab[c]->tcb;
  CHECK(tp->t_rxtcur == 200, "RTO %u ms on a 2 ms path (200 wanted)", tp->t_rxtcur);
  close_pair(c, s);

  /* The initial window is ten segments (RFC 6928). */
  path(50, 0, 0);
  CHECK(connect_pair(&c, &s, 200), "connect");
  tp = socktab[c]->tcb;
  first_flight = 0;
  flight_start = now_ms;
  seen_hook = count_first_flight;
  sw(Socket_Write, c, (long)pattern, 100000, 0, 0, &e);
  seen_hook = NULL;
  CHECK(first_flight == 10, "%u segments in the first flight (10 wanted)", first_flight);
  pump(2000);
  close_pair(c, s);
}

/* TCP_CONGESTION, both numbers. */
static void test_cc_option(void)
{
  int  c, s, e, len;
  char name[16];

  path(5, 0, 0);
  CHECK(connect_pair(&c, &s, 50), "connect");
  len = sizeof name;
  sw(Socket_Getsockopt, c, IPPROTO_TCP, TCP_CONGESTION, (long)name, (long)&len, &e);
  CHECK(e == 0 && strcmp(name, "cubic") == 0, "default %s (cubic wanted), error %d", name, e);
  sw(Socket_Setsockopt, c, IPPROTO_TCP, TCP_CONGESTION_BSD, (long)"NewReno", 8, &e);
  CHECK(e == 0, "set newreno: %d", e);
  len = sizeof name;
  sw(Socket_Getsockopt, c, IPPROTO_TCP, TCP_CONGESTION, (long)name, (long)&len, &e);
  CHECK(e == 0 && strcmp(name, "newreno") == 0 && len == 8, "now %s (%d)", name, len);
  sw(Socket_Setsockopt, c, IPPROTO_TCP, TCP_CONGESTION, (long)"vegas", 6, &e);
  CHECK(e == ENOENT, "an unknown name: %d (ENOENT wanted)", e);
  close_pair(c, s);
}

/* After a loss at a window of 400 segments on a 100 ms path, how far
 * back the window has come in 4 s (RFC 9438 4.2: CUBIC's curve is back
 * to 95% of W_max in about 3 s from 280; NewReno, halved to 200, a segment a round trip:
 * 240).  The rings are grown first, so that only cwnd limits. */
static uint32_t cc_after_loss(const char *cc)
{
  int      c, s, e;
  tcpcb_t *tp;
  uint32_t smss, cw;

  path(50, 0, 0);
  CHECK(connect_pair(&c, &s, 200), "connect");
  sw(Socket_Setsockopt, c, IPPROTO_TCP, TCP_CONGESTION, (long)cc, (long)strlen(cc) + 1, &e);
  CHECK(bulk(c, s, 30u << 20, 20000) != 0, "30 MB to grow the rings");
  tp = socktab[c]->tcb;
  smss = tcp_smss(tp);
  tp->snd_cwnd = 400u * smss;
  tp->snd_max = tp->snd_una + 400u * smss;   /* FlightSize, for the cut */
  cc_cong_event(tp);
  tp->snd_max = tp->snd_nxt;
  tp->snd_cwnd = tp->snd_ssthresh;
  (void)bulk(c, s, 30u << 20, 4000);
  cw = tp->snd_cwnd / smss;
  close_pair(c, s);
  path(5, 0, 0);
  pump(2000);
  return cw;
}
static void test_cubic(void)
{
  uint32_t reno = cc_after_loss("newreno"), cubic = cc_after_loss("cubic");

  printf("4 s after a loss at 400 segments, 100 ms: NewReno's window %u segments, CUBIC's %u\n", reno, cubic);
  CHECK(reno >= 230 && reno <= 250, "NewReno at %u (about 240 wanted)", reno);
  CHECK(cubic >= 380, "CUBIC at %u (380, 95%% of W_max, wanted)", cubic);
}

/* --- step 4: delayed ACKs and Nagle ------------------------------------------------ */

static uint32_t ack_at, data_at;
static void watch_delack(const seg_t *s)
{
  if (s->dir == 1 && s->len == 0 && (s->flags & TH_ACK) != 0 && ack_at == 0)
    ack_at = now_ms;
  if (s->dir == 0 && s->len != 0 && data_at == 0)
    data_at = now_ms;
}

/* Two small writes, then the time until the receiver has both. */
static uint32_t two_writes(int c, int s)
{
  static uint8_t buf[256];
  int      e;
  unsigned got = 0;
  uint32_t start = now_ms;

  sw(Socket_Write, c, (long)pattern, 100, 0, 0, &e);
  sw(Socket_Write, c, (long)pattern + 100, 100, 0, 0, &e);
  while (got < 200 && now_ms - start < 1000) {
    long n = sw(Socket_Read, s, (long)buf, sizeof buf, 0, 0, &e);
    if (e == 0 && n > 0)
      got += (unsigned)n;
    else
      pump(1);
  }
  return got == 200 ? now_ms - start : 0;
}

static void test_delack(void)
{
  int      c, s, e, one = 1;
  uint32_t t, start;

  path(1, 0, 0);
  CHECK(connect_pair(&c, &s, 20), "connect");
  pump(100);
  /* One segment alone: its ACK waits 40 ms (TCPTV_DELACK). */
  ack_at = data_at = 0;
  seen_hook = watch_delack;
  start = now_ms;
  sw(Socket_Write, c, (long)pattern, 500, 0, 0, &e);
  pump(100);
  seen_hook = NULL;
  CHECK(ack_at != 0 && ack_at - start >= 40 && ack_at - start <= 42,
        "the lone segment's ACK after %u ms (40 wanted)", ack_at - start);
  {
    static uint8_t buf[600];
    sw(Socket_Read, s, (long)buf, sizeof buf, 0, 0, &e);
  }
  /* Nagle holds the second small write until the first is acknowledged:
   * at most the delayed ACK's 40 ms, not the original's 200. */
  t = two_writes(c, s);
  CHECK(t >= 40 && t <= 45, "two small writes with Nagle: %u ms (40-45 wanted)", t);
  pump(100);
  sw(Socket_Setsockopt, c, IPPROTO_TCP, TCP_NODELAY, (long)&one, sizeof one, &e);
  t = two_writes(c, s);
  CHECK(t != 0 && t <= 3, "with TCP_NODELAY: %u ms", t);
  pump(100);
  close_pair(c, s);
}

/* --- step 5: path MTU, black holes, ECN -------------------------------------------- */

static unsigned max_data_seen;
static void watch_size(const seg_t *s)
{
  if (s->dir == 0 && s->len > max_data_seen)
    max_data_seen = s->len;
}

static void test_pmtu(void)
{
  int      c, s, c2, s2;
  tcpcb_t *tp;
  unsigned rto0 = inetstat.tcps_rexmttimeo, bh0;
  unsigned x[4];

  /* A 1000-byte hop that says so: the sender drops to 960 and resends,
   * with no timeout. */
  path(10, 0, 0);
  CHECK(connect_pair(&c, &s, 50), "connect");
  tp = socktab[c]->tcb;
  CHECK(tp->t_maxseg == 1460, "MSS %u at the start", tp->t_maxseg);
  router_mtu = router_icmp_mtu = 1000;
  router_icmp = true;
  icmp_sent = 0;
  max_data_seen = 0;
  CHECK(bulk(c, s, 2000000, 10000) != 0, "2 MB through a 1000-byte hop");
  CHECK(tp->t_maxseg == 960 && icmp_sent >= 1, "MSS %u after %u ICMPs (960 wanted)", tp->t_maxseg, icmp_sent);
  CHECK(inetstat.tcps_rexmttimeo == rto0, "%u timeouts (none wanted)", inetstat.tcps_rexmttimeo - rto0);
  /* An ICMP quoting a sequence number not in flight is ignored (RFC 5927). */
  put32(icmp_quote + 24, tp->snd_una - 100000u);
  tcp_mtu_notify(icmp_quote, sizeof icmp_quote, 600);
  CHECK(tp->t_maxseg == 960, "MSS %u after a forged ICMP", tp->t_maxseg);
  /* The next connection to that address starts at the path's size. */
  CHECK(connect_pair(&c2, &s2, 50), "a second connection");
  CHECK(socktab[c2]->tcb->t_maxseg == 960, "its MSS %u (960 remembered)", socktab[c2]->tcb->t_maxseg);
  close_pair(c2, s2);
  close_pair(c, s);
  /* A router that does not say the MTU: the plateau below 1500. */
  memset(pmtu4, 0, sizeof pmtu4);
  CHECK(connect_pair(&c, &s, 50), "connect");
  tp = socktab[c]->tcb;
  router_mtu = 1400;
  router_icmp_mtu = 0;
  CHECK(bulk(c, s, 500000, 10000) != 0, "500 KB through a 1400-byte hop that gives no MTU");
  CHECK(tp->t_maxseg == 1006 - 40, "MSS %u (RFC 1191's plateau 1006 less 40 wanted)", tp->t_maxseg);
  close_pair(c, s);
  memset(pmtu4, 0, sizeof pmtu4);

  /* A black hole: big datagrams vanish, no ICMP.  After the second
   * timeout the sender tries 1200 and the transfer finishes. */
  router_mtu = 1300;
  router_icmp = false;
  tcp_extra_stats(x);
  bh0 = x[1];
  CHECK(connect_pair(&c, &s, 50), "connect");
  tp = socktab[c]->tcb;
  CHECK(bulk(c, s, 300000, 20000) != 0, "300 KB through a black hole");
  tcp_extra_stats(x);
  CHECK(tp->t_maxseg == 1200 && x[1] == bh0 + 1, "MSS %u after the black hole (1200 wanted), %u fallbacks",
        tp->t_maxseg, x[1] - bh0);
  close_pair(c, s);
  router_mtu = 0;
}

static seg_t ecn_syn, ecn_synack;
static unsigned ece_acks, cwr_segs;
static void watch_ecn(const seg_t *s)
{
  if ((s->flags & TH_SYN) != 0)
    *(s->dir == 0 ? &ecn_syn : &ecn_synack) = *s;
  else if (s->dir == 1 && (s->flags & TH_ECE) != 0)
    ece_acks++;
  else if (s->dir == 0 && (s->flags & TH_CWR) != 0)
    cwr_segs++;
}
static unsigned ce_marked;
static bool mark_once(const seg_t *s)
{
  if (s->dir == 0 && s->len != 0 && ce_marked == 0 && true) {
    ce_marked++;
    return true;
  }
  return false;
}

static void test_ecn(void)
{
  int      c, s;
  tcpcb_t *tp;
  unsigned x[4], rx0;

  /* By default ECN is answered, not asked for. */
  path(20, 0, 0);
  seen_hook = watch_ecn;
  CHECK(connect_pair(&c, &s, 100), "connect");
  CHECK((ecn_syn.flags & (TH_ECE | TH_CWR)) == 0, "the SYN asked for ECN by default");
  CHECK((socktab[c]->tcb->t_flags & TF_ECN_PERMIT) == 0, "ECN on by default");
  CHECK(bulk(c, s, 100000, 5000) != 0 && seg_tos[0] == 0, "no ECT on data without ECN (TOS %u)", seg_tos[0]);
  close_pair(c, s);

  /* Asked for: the handshake, ECT(0) on data, and one CE: one cut, CWR
   * once, ECE until it, no resend. */
  tcp_ecn_mode(2);
  CHECK(connect_pair(&c, &s, 100), "connect");
  tcp_ecn_mode(1);
  tp = socktab[c]->tcb;
  CHECK((ecn_syn.flags & (TH_ECE | TH_CWR)) == (TH_ECE | TH_CWR), "SYN flags %#x (ECE|CWR wanted)",
        ecn_syn.flags);
  CHECK((ecn_synack.flags & (TH_ECE | TH_CWR)) == TH_ECE, "SYN-ACK flags %#x (ECE wanted)", ecn_synack.flags);
  CHECK((tp->t_flags & TF_ECN_PERMIT) != 0 && (socktab[s]->tcb->t_flags & TF_ECN_PERMIT) != 0,
        "ECN agreed at both ends");
  CHECK(bulk(c, s, 200000, 5000) != 0 && seg_tos[0] == 2, "data TOS %u (ECT(0), 2, wanted)", seg_tos[0]);
  CHECK(seg_tos[1] == 0, "a bare ACK's TOS %u (not ECT)", seg_tos[1]);
  tcp_extra_stats(x);
  rx0 = inetstat.tcps_sndrexmitpack;
  ece_acks = cwr_segs = 0;
  ce_marked = 0;
  ce_hook = mark_once;
  {
    unsigned cuts0 = x[3], ce0 = x[2];
    CHECK(bulk(c, s, 2000000, 10000) != 0, "2 MB with one CE");
    tcp_extra_stats(x);
    CHECK(ce_marked == 1 && x[2] == ce0 + 1 && x[3] == cuts0 + 1, "%u marked, %u CEs seen, %u cuts",
          ce_marked, x[2] - ce0, x[3] - cuts0);
  }
  ce_hook = NULL;
  CHECK(cwr_segs == 1 && ece_acks >= 1, "%u CWR segments (1 wanted), %u ECE ACKs (until the CWR, a round trip of them)",
        cwr_segs, ece_acks);
  CHECK(inetstat.tcps_sndrexmitpack == rx0, "%u resent", inetstat.tcps_sndrexmitpack - rx0);
  CHECK((socktab[s]->tcb->t_flags & TF_ECN_SND_ECE) == 0, "the receiver still sending ECE");
  seen_hook = NULL;
  close_pair(c, s);
}

/* A reader slower than the path: what the receiver offers must fit its
 * ring, or the segment that does not loses its tail and the rest queue
 * out of order (the Pi 5's LAN rate halved while the scaled window was
 * rounded up). */
static int      room_sock;
static unsigned room_over;
static void watch_room(const seg_t *g)
{
  socket_t *so = socktab[room_sock];
  if (g->dir == 1 && (g->flags & TH_SYN) == 0 && so != NULL && so->tcb != NULL &&
      (int32_t)(g->ack + (g->win << so->tcb->rcv_scale) - (so->tcb->rcv_nxt + ring_space(&so->rcv))) > 0)
    room_over++;
}
static void test_window_room(void)
{
  static uint8_t buf[3000];
  int      c, s, e;
  unsigned got = 0, written = 0, oo0 = inetstat.tcps_rcvoopack, rx0 = inetstat.tcps_sndrexmitpack;
  uint32_t start = now_ms;

  path(1, 0, 0);
  CHECK(connect_pair(&c, &s, 20), "connect");
  room_sock = s;
  room_over = 0;
  seen_hook = watch_room;
  while (got < 1000000 && now_ms - start < 20000) {
    long n;
    if (written < 1000000) {
      n = sw(Socket_Write, c, (long)(pattern + written), (long)(1000000 - written), 0, 0, &e);
      if (e == 0 && n > 0)
        written += (unsigned)n;
    }
    n = sw(Socket_Read, s, (long)buf, 1000 + (long)(now_ms % 2000), 0, 0, &e);
    if (e == 0 && n > 0)
      got += (unsigned)n;
    pump(1);
  }
  seen_hook = NULL;
  CHECK(got == 1000000, "%u of 1 MB through a slow reader", got);
  CHECK(room_over == 0, "%u windows offered past the ring's room", room_over);
  CHECK(inetstat.tcps_rcvoopack == oo0 && inetstat.tcps_sndrexmitpack == rx0,
        "%u segments out of order, %u resent, on a path that loses nothing",
        inetstat.tcps_rcvoopack - oo0, inetstat.tcps_sndrexmitpack - rx0);
  close_pair(c, s);
}

int main(void)
{
  int e;

  loif->used = true;
  loif->flags = IFF_UP | IFF_LOOPBACK | IFF_RUNNING;
  loif->addr = 0x7F000001u;
  loif->netmask = 0xFF000000u;
  loif->mtu = 1500;
  strcpy(loif->name, "lo0");
  lo_route = (route_t){ true, 0x7F000000u, 0xFF000000u, 0, RTF_UP, loif, 0 };
  pattern = malloc(64u << 20);
  for (unsigned i = 0; i < (64u << 20); i++)
    pattern[i] = (uint8_t)(i * 7u + (i >> 8) + (i >> 16));

  listener = listen_on();
  test_options();
  test_autotune();
  test_rcvbuf();
  test_window_room();
  test_paws();
  test_old_peer();
  test_sack_blocks();
  test_sack_recovery();
  test_limited_transmit();
  test_rto();
  test_cc_option();
  test_cubic();
  test_delack();
  test_pmtu();
  test_ecn();

  sw(Socket_Close, listener, 0, 0, 0, 0, &e);
  pump(70000);
  pump(70000);
  CHECK(count_all() == 0, "%u sockets left at the end", count_all());
  CHECK(pkts_out == 0, "%d packets not given back", pkts_out);
  free(pattern);
  printf("tcptest: %d checks, %s\n", checks, fails == 0 ? "all passed" : "FAILED");
  if (fails != 0)
    printf("tcptest: %d FAILED\n", fails);
  return fails != 0;
}
