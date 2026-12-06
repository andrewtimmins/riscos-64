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

/* mirrortest.c: the ADB host (HWSupport.ADB c.adb, c.adbkey) and the
 * scrcpy client (c.scrcpy) on this computer, against a phone or an
 * emulator's adbd over TCP, as the ADB module and !Mirror use them on
 * the boards:
 *
 *   mirrortest unit                    the encodings, without a device
 *   mirrortest live <host> <port> <jar> <out.h264> [seconds]
 *       connect (CNXN, AUTH with our key if asked), push the server,
 *       start it, open video and control, write the stream to out.h264
 *       (Annex B, what VideoDecode is fed), then press Home and Back,
 *       touch the screen's centre, type text, and say what came back.
 *
 * Lines beginning "EV " are for test/live to read. */

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "adb.h"
#include "adbkey.h"
#include "adbmdns.h"
#include "adbpair.h"
#include "adbtls.h"
#include "rate.h"
#include "scrcpy.h"
#include "spake2.h"
#include "mbedtls/sha256.h"
#include "mbedtls/sha512.h"

static int failed, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static void ev(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void ev(const char *fmt, ...)
{
  va_list ap;
  printf("EV ");
  va_start(ap, fmt);
  vprintf(fmt, ap);
  va_end(ap);
  printf("\n");
  fflush(stdout);
}

/* --- a TCP transport ------------------------------------------------------- */

static long tcp_send(void *ctx, const void *buf, size_t len)
{
  int    fd = *(int *)ctx;
  size_t done = 0;

  while (done < len) {
    ssize_t n = send(fd, (const char *)buf + done, len - done, MSG_NOSIGNAL);
    if (n <= 0)
      return -1;
    done += (size_t)n;
  }
  return (long)done;
}

static long tcp_recv(void *ctx, void *buf, size_t len, unsigned timeout_ms)
{
  int           fd = *(int *)ctx;
  struct pollfd p = { fd, POLLIN, 0 };
  int           r = poll(&p, 1, (int)timeout_ms);
  ssize_t       n;

  if (r == 0)
    return 0;
  if (r < 0)
    return errno == EINTR ? 0 : -1;
  n = recv(fd, buf, len, 0);
  return n <= 0 ? -1 : (long)n;
}

/* --- unit ------------------------------------------------------------------ */

static unsigned sessions, packets, configs, keys;
static FILE    *h264;

static void on_session(void *ctx, unsigned w, unsigned h)
{
  (void)ctx;
  sessions++;
  ev("session %ux%u", w, h);
}

static void on_packet(void *ctx, const uint8_t *data, size_t len, bool config, bool key, uint64_t pts)
{
  (void)ctx;
  (void)pts;
  packets++;
  if (config)
    configs++;
  if (key)
    keys++;
  if (h264 != NULL)
    fwrite(data, 1, len, h264);
}

static void test_spake2(void);
static void test_delayed_ack(void);
static void test_rate(void);

static int unit(void)
{
  uint8_t      m[400];
  char         cmd[600], *clip;
  scr_video_t  v;
  scr_sink_t   sink = { on_session, on_packet, NULL };
  uint8_t      stream[200];
  size_t       n = 0;
  unsigned     w, h;

  test_spake2();

  CHECK(scr_msg_key(m, SCR_DOWN, AK_HOME, 0, 0) == 14 && m[0] == 0 && m[1] == 0 && m[5] == 3);
  CHECK(scr_msg_touch(m, SCR_DOWN, SCR_POINTER_MOUSE, 360, 760, 720, 1520, 1.0f, SCR_BUTTON_PRIMARY,
                      SCR_BUTTON_PRIMARY) == 32);
  CHECK(m[0] == 2 && m[2] == 0xFF && m[9] == 0xFF);                     /* pointer -1 */
  CHECK(m[10] == 0 && m[13] == 0x68 && m[17] == 0xF8);                  /* x 360, y 760 */
  CHECK(m[18] == 0x02 && m[19] == 0xD0 && m[20] == 0x05 && m[21] == 0xF0);  /* 720 x 1520 */
  CHECK(m[22] == 0xFF && m[23] == 0xFF);                                /* pressure 1.0 */
  CHECK(scr_msg_scroll(m, 1, 2, 3, 4, 0, -1.0f, 0) == 21 && m[0] == 3);
  CHECK(m[15] == 0xF8 && m[16] == 0x00);                                /* -1/16 = -0x0800 */
  CHECK(scr_msg_text(m, sizeof m, "h\xc3\xa9llo") == 11 && m[4] == 6);
  CHECK(scr_msg_back(m, SCR_DOWN) == 2 && m[0] == 4);
  CHECK(scr_msg_simple(m, SCR_ROTATE) == 1 && m[0] == 11);
  CHECK(scr_msg_set_clipboard(m, sizeof m, 7, true, "abc") == 17 && m[0] == 9 && m[8] == 7 && m[9] == 1);
  {
    static const uint8_t dm[] = { 0, 0, 0, 0, 3, 'x', 'y', 'z', 1 };
    CHECK(scr_device_msg(dm, 4, &clip) == 0 && clip == NULL);
    CHECK(scr_device_msg(dm, sizeof dm, &clip) == 8 && clip != NULL && strcmp(clip, "xyz") == 0);
    free(clip);
  }
  CHECK(scr_server_command(cmd, sizeof cmd, 0x12345678, 1024, 4000000, "h264") > 0);
  CHECK(strstr(cmd, "scid=12345678") != NULL && strstr(cmd, "Server 5.0.1 ") != NULL);
  CHECK(strstr(cmd, "tunnel_forward=true") != NULL && strstr(cmd, "audio=false") != NULL);
  scr_socket_name(cmd, sizeof cmd, 0x92345678);
  CHECK(strcmp(cmd, "localabstract:scrcpy_12345678") == 0);

  /* a stream: dummy, name, codec, session, config packet, key frame, split anywhere */
  stream[n++] = 0;
  memset(stream + n, 0, 64);
  memcpy(stream + n, "Pixel 7", 7);
  n += 64;
  memcpy(stream + n, "\x68\x32\x36\x34", 4); n += 4;
  memcpy(stream + n, "\x80\0\0\0\0\0\x02\xd0\0\0\x05\xf0", 12); n += 12;
  memcpy(stream + n, "\x40\0\0\0\0\0\0\0\0\0\0\x04", 12); n += 12;
  memcpy(stream + n, "\0\0\0\x01", 4); n += 4;
  memcpy(stream + n, "\x20\0\0\0\0\0\x10\0\0\0\0\x05", 12); n += 12;
  memcpy(stream + n, "\0\0\0\x01\x65", 5); n += 5;
  scr_video_init(&v, true);
  for (size_t i = 0; i < n; i++)
    CHECK(scr_video_feed(&v, stream + i, 1, &sink));
  CHECK(strcmp(v.name, "Pixel 7") == 0 && v.codec == SCR_CODEC_H264);
  CHECK(sessions == 1 && v.width == 720 && v.height == 1520);
  CHECK(packets == 2 && configs == 1 && keys == 1);
  scr_video_free(&v);
  scr_fit(720, 1520, 400, 400, &w, &h);
  CHECK(w == 189 && h == 400);
  scr_fit(1520, 720, 400, 400, &w, &h);
  CHECK(w == 400 && h == 189);

  /* adbd's key form: 524 bytes base64'd (700 characters with padding) */
  {
    char pem[4096], name[] = "test@riscos64";
    adbkey_t k;
    uint8_t  token[20] = { 1, 2, 3 }, sig[512];
    long     len = adbkey_make(pem, sizeof pem);
    FILE    *f;
    CHECK(len > 0 && adbkey_load(&k, pem, (size_t)len, name));
    CHECK(strlen(k.pubkey) == 700 + 1 + strlen(name));
    CHECK(k.key.sign(k.key.ctx, token, sig, sizeof sig) == 256);
    /* for test/live: python checks the form and the signature */
    if ((f = fopen("work/key.pem", "w")) != NULL) {
      fputs(pem, f);
      fclose(f);
    }
    if ((f = fopen("work/key.pub", "w")) != NULL) {
      fputs(k.pubkey, f);
      fclose(f);
    }
    if ((f = fopen("work/token.sig", "wb")) != NULL) {
      fwrite(sig, 1, 256, f);
      fclose(f);
    }
    adbkey_free(&k);
  }
  /* c.adbmdns: the question, and an answer as Android's responder gives
   * one (PTR, SRV with its target compressed, A in the additionals) */
  {
    uint8_t         q[128], a[512];
    size_t          n = adbmdns_query(q, sizeof q, 0x1234, ADBMDNS_PAIRING, true), at = 12, srv_rd;
    adbmdns_found_t f[ADBMDNS_MOST];
    unsigned        nf;
    static const char type[] = "\x10_adb-tls-pairing\x04_tcp\x05local";
    CHECK(n == 12 + 29 + 4 && q[0] == 0x12 && q[1] == 0x34 && q[5] == 1);
    CHECK(memcmp(q + 12, type, 28) == 0 && q[40] == 0 && q[42] == 12 && q[43] == 0x80 && q[44] == 1);
    memset(a, 0, sizeof a);
    a[2] = 0x84;                                    /* response, authoritative */
    a[7] = 2;                                       /* PTR, SRV */
    a[11] = 1;                                      /* A */
    memcpy(a + at, type, 29);                       /* the type's name at 12 */
    at += 29;
    a[at + 1] = 12; a[at + 3] = 1; a[at + 7] = 120; /* PTR IN 120 */
    a[at + 9] = 13;
    at += 10;
    a[at++] = 10; memcpy(a + at, "studio-abc", 10); at += 10;
    a[at++] = 0xC0; a[at++] = 12;                   /* the instance at 51 */
    a[at++] = 0xC0; a[at++] = 51;                   /* SRV's name */
    a[at + 1] = 33; a[at + 2] = 0x80; a[at + 3] = 1; a[at + 7] = 120;
    a[at + 9] = 6 + 14;
    at += 10;
    srv_rd = at;
    a[at + 4] = 37123 >> 8; a[at + 5] = 37123 & 255;
    at += 6;
    a[at++] = 11; memcpy(a + at, "Android_xyz", 11); at += 11;
    a[at++] = 0xC0; a[at++] = 12 + 22;              /* "local" */
    a[at++] = 0xC0; a[at++] = (uint8_t)(srv_rd + 6);
    a[at + 1] = 1; a[at + 3] = 1; a[at + 7] = 120; a[at + 9] = 4;
    at += 10;
    a[at++] = 192; a[at++] = 168; a[at++] = 0; a[at++] = 42;
    nf = adbmdns_heard(a, at, 0x0A000001u, ADBMDNS_PAIRING, f, 0);
    CHECK(nf == 1 && strcmp(f[0].instance, "studio-abc") == 0 && f[0].port == 37123);
    CHECK(nf == 1 && strcmp(f[0].host, "Android_xyz.local") == 0 && f[0].addr == 0xC0A8002Au);
    CHECK(adbmdns_heard(a, at, 0x0A000001u, ADBMDNS_CONNECT, f, 0) == 0);   /* not the type asked */
    a[2] = 0;                                       /* a question is not an answer */
    CHECK(adbmdns_heard(a, at, 0x0A000001u, ADBMDNS_PAIRING, f, 0) == 0);
  }
  test_delayed_ack();
  test_rate();
  printf("Mirror unit: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}

/* --- delayed_ack (c.adb), against a device in this program ------------------ *
 * The device side as AOSP's adbd does it (adb.cpp handle_packet,
 * sockets.cpp local_socket_flush_outgoing/incoming, send_ready): it
 * lists delayed_ack in its CNXN, takes an OPEN's arg1 as what it may send
 * ahead (CLSE if that does not match the feature), answers with an OKAY
 * giving its own window (32 MB, INITIAL_DELAYED_ACK_BYTES), sends while
 * its window is above 0 (one read past it), takes a 4-byte OKAY payload
 * as bytes given back, and OKAYs each WRTE of ours with the bytes taken.
 * Without the feature: one WRTE until an empty OKAY, both ways.
 * The host's banner is read as parse_banner and CanUseFeature do (split
 * at ':', ';', '=' and ',', every byte kept, a NUL too): 06/12/2026 the
 * board's push failed because ours ended "delayed_ack\0", which adbd
 * does not take, so it refused the OPEN that carried a window.  "sync:"
 * is file_sync_service's SEND: "path,mode", DATA of at most 64 KB, DONE,
 * then OKAY (or FAIL with why), QUIT. */

typedef struct {
  bool     feature;                 /* the device lists delayed_ack */
  bool     delayed;                 /* both do */
  uint8_t *out;                     /* bytes for the host to read */
  size_t   out_len, out_pos, out_cap;
  int64_t  credit;                  /* what it may still send */
  uint32_t host_id;
  size_t   total, sent;             /* the stream it sends */
  bool     waiting;                 /* classic: its WRTE not yet OKAYed */
  bool     seen_okay;
  unsigned ahead, ahead_most;       /* WRTEs sent since the host's last OKAY */
  unsigned okays, bad;
  size_t   took;                    /* bytes of the host's WRTEs */
  bool     sync;                    /* the stream is "sync:" */
  uint8_t *in;                      /* sync: requests not yet whole */
  size_t   in_len, in_cap;
  char     spec[256];               /* SEND's "path,mode" */
  size_t   file_got;                /* DATA bytes */
  unsigned file_bad, sync_bad, datas;
  bool     done, quit;
} fdev_t;

static void     fdev_put32(uint8_t *p, uint32_t v);
static uint32_t fdev_get32(const uint8_t *p);
static void     fdev_msg(fdev_t *d, uint32_t cmd, uint32_t a0, uint32_t a1, const void *data, size_t len);

/* parse_banner then CanUseFeature: the host lists the feature exactly. */
static bool fdev_host_lists(const uint8_t *b, size_t n, const char *feature)
{
  size_t at = 0, colons = 0, end, fl = strlen(feature);

  while (at < n && colons < 2)                  /* pieces[2] */
    if (b[at++] == ':')
      colons++;
  if (colons < 2)
    return false;
  for (end = at; end < n && b[end] != ':'; end++)
    ;
  while (at < end) {                            /* each "key=value" */
    size_t pe = at, eq = 0, eqat = 0;

    while (pe < end && b[pe] != ';')
      pe++;
    for (size_t i = at; i < pe; i++)
      if (b[i] == '=') {
        eq++;
        eqat = i;
      }
    if (eq == 1 && eqat - at == 8 && memcmp(b + at, "features", 8) == 0)
      for (size_t f = eqat + 1; f <= pe; ) {
        size_t fe = f;

        while (fe < pe && b[fe] != ',')
          fe++;
        if (fe - f == fl && memcmp(b + f, feature, fl) == 0)
          return true;
        f = fe + 1;
      }
    at = pe + 1;
  }
  return false;
}

/* The pattern a pushed file's byte i has. */
static uint8_t push_byte(size_t i)
{
  return (uint8_t)(i * 13 + (i >> 9) + 5);
}

static void fdev_sync_reply(fdev_t *d, const char *id, const char *why)
{
  uint8_t r[8 + 64];
  size_t  wl = why != NULL ? strlen(why) : 0;

  memcpy(r, id, 4);
  fdev_put32(r + 4, (uint32_t)wl);
  memcpy(r + 8, why != NULL ? why : "", wl);
  if (d->delayed && d->credit <= 0)
    d->sync_bad++;                    /* adbd would wait for the host's OKAY */
  fdev_msg(d, ADB_WRTE, 77, d->host_id, r, 8 + wl);
  d->credit -= (int64_t)(8 + wl);
}

/* The sync service reading what the host wrote. */
static void fdev_sync(fdev_t *d, const uint8_t *data, size_t n)
{
  size_t at = 0;

  if (d->in_len + n > d->in_cap) {
    d->in_cap = (d->in_len + n) * 2;
    d->in = realloc(d->in, d->in_cap);
  }
  memcpy(d->in + d->in_len, data, n);
  d->in_len += n;
  while (d->in_len - at >= 8) {
    const uint8_t *q = d->in + at;
    uint32_t       len = fdev_get32(q + 4);

    if (memcmp(q, "SEND", 4) == 0) {
      if (len > 1024 || len >= sizeof d->spec) {
        d->sync_bad++;
        fdev_sync_reply(d, "FAIL", "path too long");
        break;
      }
      if (d->in_len - at < 8 + len)
        break;
      memcpy(d->spec, q + 8, len);
      d->spec[len] = 0;
      if (strchr(d->spec, ',') == NULL) {
        d->sync_bad++;
        fdev_sync_reply(d, "FAIL", "missing , in ID_SEND_V1");
      }
      at += 8 + len;
    } else if (memcmp(q, "DATA", 4) == 0) {
      if (d->spec[0] == 0 || len > 64 * 1024) {
        d->sync_bad++;
        fdev_sync_reply(d, "FAIL", "invalid data message");
        break;
      }
      if (d->in_len - at < 8 + len)
        break;
      for (uint32_t i = 0; i < len; i++)
        if (q[8 + i] != push_byte(d->file_got + i))
          d->file_bad++;
      d->file_got += len;
      d->datas++;
      at += 8 + len;
    } else if (memcmp(q, "DONE", 4) == 0) {
      d->done = true;
      fdev_sync_reply(d, "OKAY", NULL);
      at += 8;
    } else if (memcmp(q, "QUIT", 4) == 0) {
      d->quit = true;
      at += 8;
    } else {
      d->sync_bad++;
      fdev_sync_reply(d, "FAIL", "unknown request");
      break;
    }
  }
  memmove(d->in, d->in + at, d->in_len - at);
  d->in_len -= at;
}

static void fdev_put32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t fdev_get32(const uint8_t *p)
{
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void fdev_msg(fdev_t *d, uint32_t cmd, uint32_t a0, uint32_t a1, const void *data, size_t len)
{
  if (d->out_len + 24 + len > d->out_cap) {
    d->out_cap = (d->out_len + 24 + len) * 2;
    d->out = realloc(d->out, d->out_cap);
  }
  fdev_put32(d->out + d->out_len, cmd);
  fdev_put32(d->out + d->out_len + 4, a0);
  fdev_put32(d->out + d->out_len + 8, a1);
  fdev_put32(d->out + d->out_len + 12, (uint32_t)len);
  fdev_put32(d->out + d->out_len + 16, 0);
  fdev_put32(d->out + d->out_len + 20, cmd ^ 0xFFFFFFFFu);
  if (len != 0)
    memcpy(d->out + d->out_len + 24, data, len);
  d->out_len += 24 + len;
}

static void fdev_stream(fdev_t *d)
{
  static uint8_t chunk[60000];

  while (d->sent < d->total && (d->delayed ? d->credit > 0 : !d->waiting)) {
    size_t n = d->total - d->sent < sizeof chunk ? d->total - d->sent : sizeof chunk;

    for (size_t i = 0; i < n; i++)
      chunk[i] = (uint8_t)((d->sent + i) * 7 + 3);
    fdev_msg(d, ADB_WRTE, 77, d->host_id, chunk, n);
    d->sent += n;
    d->credit -= (int64_t)n;
    d->waiting = true;
    if (++d->ahead > d->ahead_most)
      d->ahead_most = d->ahead;
  }
}

static long fdev_send(void *ctx, const void *buf, size_t len)
{
  fdev_t        *d = ctx;
  const uint8_t *m = buf, *data = m + 24;
  uint32_t       cmd = fdev_get32(m), a0 = fdev_get32(m + 4), a1 = fdev_get32(m + 8), n = fdev_get32(m + 12);

  if (len != 24 + n)
    d->bad++;
  switch (cmd) {
  case ADB_CNXN: {
    char banner[600];
    /* longer than the host keeps, with the feature at the end */
    snprintf(banner, sizeof banner, "device::ro.product.name=fake;ro.product.model=Fake phone;"
             "ro.product.device=fake;features=sendrecv_v2_brotli,remount_shell,sendrecv_v2,abb_exec,"
             "fixed_push_mkdir,fixed_push_symlink_timestamp,abb,shell_v2,cmd,ls_v2,apex,stat_v2,"
             "sendrecv_v2_lz4,sendrecv_v2_zstd,sendrecv_v2_dry_run_send,openscreen_mdns,track_app%s",
             d->feature ? ",delayed_ack" : "");
    d->delayed = d->feature && fdev_host_lists(data, n, "delayed_ack");
    fdev_msg(d, ADB_CNXN, ADB_VERSION, 1024 * 1024, banner, strlen(banner));
    break;
  }
  case ADB_OPEN: {
    size_t sl = n;

    while (sl > 0 && data[sl - 1] == 0)         /* StripTrailingNulls */
      sl--;
    d->sync = sl == 5 && memcmp(data, "sync:", 5) == 0;
    d->host_id = a0;
    if ((a1 != 0) != d->delayed) {
      d->bad++;
      fdev_msg(d, ADB_CLSE, 0, a0, NULL, 0);
      break;
    }
    d->credit = a1;
    if (d->delayed) {
      uint8_t w[4];
      fdev_put32(w, 32u * 1024u * 1024u);
      fdev_msg(d, ADB_OKAY, 77, a0, w, 4);
    } else
      fdev_msg(d, ADB_OKAY, 77, a0, NULL, 0);
    fdev_stream(d);
    break;
  }
  case ADB_OKAY:
    d->okays++;
    d->ahead = 0;
    if (d->delayed) {
      if (n != 4)
        d->bad++;
      else
        d->credit += (int32_t)fdev_get32(data);
    } else {
      if (n != 0)
        d->bad++;
      d->waiting = false;
    }
    fdev_stream(d);
    break;
  case ADB_WRTE:
    d->took += n;
    if (d->delayed) {
      uint8_t w[4];
      fdev_put32(w, n);
      fdev_msg(d, ADB_OKAY, 77, a0, w, 4);
    } else
      fdev_msg(d, ADB_OKAY, 77, a0, NULL, 0);
    if (d->sync)
      fdev_sync(d, data, n);
    break;
  default:
    break;
  }
  return (long)len;
}

static long fdev_recv(void *ctx, void *buf, size_t len, unsigned timeout_ms)
{
  fdev_t *d = ctx;
  size_t  n = d->out_len - d->out_pos;

  (void)timeout_ms;
  if (n == 0)
    return 0;
  /* in pieces, as TCP gives them */
  if (n > len)
    n = len;
  if (n > 3000)
    n = 3000;
  memcpy(buf, d->out + d->out_pos, n);
  d->out_pos += n;
  if (d->out_pos == d->out_len)
    d->out_pos = d->out_len = 0;
  return (long)n;
}

static void delayed_ack_run(bool feature)
{
  static fdev_t   d;
  static adb_t    a;
  static uint8_t  buf[70000];
  adb_transport_t t = { fdev_send, fdev_recv, &d };
  size_t          got = 0, bad_bytes = 0;
  int             s;
  bool            wrote;
  static uint8_t  big[700000];

  memset(&d, 0, sizeof d);
  d.feature = feature;
  d.total = 3 * 1024 * 1024 + 123;
  adb_init(&a, &t, NULL);
  CHECK(adb_connect(&a, 1000));
  CHECK(a.delayed_ack == feature);
  CHECK(d.delayed == feature);                          /* the device takes ours too */
  CHECK(strlen(a.banner) == sizeof a.banner - 1);       /* cut short, the feature found anyway */
  s = adb_open(&a, "shell:fake", 1000);
  CHECK(s >= 0);
  while (s >= 0 && got < d.total) {
    long n = adb_read(&a, s, buf, sizeof buf, 1000);
    if (n <= 0)
      break;
    for (long i = 0; i < n; i++)
      if (buf[i] != (uint8_t)((got + (size_t)i) * 7 + 3))
        bad_bytes++;
    got += (size_t)n;
  }
  CHECK(got == d.total);
  CHECK(bad_bytes == 0);
  CHECK(a.error[0] == 0);
  CHECK(d.bad == 0);
  if (feature)
    CHECK(d.ahead_most > 3);                /* several WRTEs before an OKAY */
  else
    CHECK(d.ahead_most == 1);
  wrote = s >= 0 && adb_write(&a, s, big, sizeof big, 1000);
  CHECK(wrote);
  while (d.out_len != d.out_pos)
    (void)adb_pump(&a, 0);
  CHECK(d.took == sizeof big);
  CHECK(d.bad == 0);
  ev("delayed_ack %s: %zu bytes read in order, at most %u WRTEs before an OKAY, %u OKAYs; %zu written",
     feature ? "on" : "off", got, d.ahead_most, d.okays, d.took);
  adb_close(&a, s);
  adb_free(&a);
  free(d.out);
}

/* adb_push as !Mirror does it (ADB_Push: scrcpy-server, 717 KB in the
 * ROM), against file_sync_service. */
static void push_run(bool feature)
{
  static fdev_t   d;
  static adb_t    a;
  static uint8_t  file[734120];
  adb_transport_t t = { fdev_send, fdev_recv, &d };
  bool            ok;

  memset(&d, 0, sizeof d);
  d.feature = feature;
  for (size_t i = 0; i < sizeof file; i++)
    file[i] = push_byte(i);
  adb_init(&a, &t, NULL);
  CHECK(adb_connect(&a, 1000));
  CHECK(a.delayed_ack == feature && d.delayed == feature);
  ok = adb_push(&a, file, sizeof file, "/data/local/tmp/scrcpy-server.jar", 0644, 1765000000u, 1000);
  CHECK(ok);
  CHECK(a.error[0] == 0);
  CHECK(strcmp(d.spec, "/data/local/tmp/scrcpy-server.jar,420") == 0);
  CHECK(d.file_got == sizeof file);
  CHECK(d.file_bad == 0);
  CHECK(d.datas == (sizeof file + 65535) / 65536);
  CHECK(d.done && d.quit);
  CHECK(d.sync_bad == 0 && d.bad == 0);
  ev("push, delayed_ack %s: %zu bytes in %u DATA, %s", feature ? "on" : "off", d.file_got, d.datas,
     ok ? "OKAY" : a.error);
  adb_free(&a);
  free(d.out);
  free(d.in);
}

/* The banner as adbd reads it, and the 06/12/2026 fault: with the NUL
 * sent, the feature is not taken. */
static void test_banner(void)
{
  static const char ours[] = "host::features=shell_v2,cmd,stat_v2,ls_v2,fixed_push_mkdir,delayed_ack";

  CHECK(fdev_host_lists((const uint8_t *)ours, sizeof ours - 1, "delayed_ack"));
  CHECK(!fdev_host_lists((const uint8_t *)ours, sizeof ours, "delayed_ack"));       /* NUL sent */
  CHECK(fdev_host_lists((const uint8_t *)ours, sizeof ours, "shell_v2"));
  CHECK(!fdev_host_lists((const uint8_t *)"host::features=delayed_ackx", 27, "delayed_ack"));
  CHECK(fdev_host_lists((const uint8_t *)"host::a=b;features=x,delayed_ack;c=d", 36, "delayed_ack"));
  CHECK(!fdev_host_lists((const uint8_t *)"host:features=delayed_ack", 25, "delayed_ack"));
}

static void test_delayed_ack(void)
{
  test_banner();
  delayed_ack_run(true);
  delayed_ack_run(false);
  push_run(true);
  push_run(false);
}

/* --- the phone's bit rate (c.rate) ----------------------------------------- *
 * Mirror$BitRate's numbers; 1 Mbps over Wi-Fi and 4 by USB; halved after
 * two 5 s periods more than 500 ms behind, to 250 kbps at least.  The
 * lags are the board's (06/12/2026, 4 Mbps over the Pinebook's Wi-Fi:
 * 60, 1637, 2139, 6946, 8388 ms). */
static void test_rate(void)
{
  rate_t r;
  bool   steps[8];
  static const long board[] = { 60, 1637, 2139, 6946, 8388 };

  CHECK(rate_parse("1000000") == 1000000u && rate_parse("1M") == 1000000u && rate_parse("500k") == 500000u);
  CHECK(rate_parse(" 2m ") == 2000000u && rate_parse("4000000") == 4000000u && rate_parse("1024") == 1024u);
  CHECK(rate_parse("") == 0 && rate_parse("abc") == 0 && rate_parse("12x") == 0 && rate_parse(NULL) == 0);
  CHECK(rate_parse("250000000") == 0 && rate_parse("k") == 0);

  rate_init(&r, 0, false);
  CHECK(r.rate == RATE_WIFI && r.floor == RATE_FLOOR);
  rate_init(&r, 0, true);
  CHECK(r.rate == RATE_USB);
  rate_init(&r, 2000000u, false);
  CHECK(r.rate == 2000000u);
  rate_init(&r, 100000u, false);              /* asked for less than the floor: kept */
  CHECK(r.rate == 100000u && !rate_period(&r, 900) && !rate_period(&r, 900) && r.rate == 100000u);

  /* The board's run at 4 Mbps: the third period (the second behind) halves it. */
  rate_init(&r, 4000000u, false);
  for (int i = 0; i < 5; i++)
    steps[i] = rate_period(&r, board[i]);
  CHECK(!steps[0] && !steps[1] && steps[2] && !steps[3] && steps[4]);
  CHECK(r.rate == 1000000u);
  ev("rate: the board's lags from 4 Mbps: halved at periods 3 and 5, now %u kbps", r.rate / 1000u);

  /* From 1 Mbps: one period behind then caught up does nothing; a period
   * with no packets neither counts nor clears; then the floor holds. */
  rate_init(&r, 0, false);
  CHECK(!rate_period(&r, 800) && !rate_period(&r, 300) && !rate_period(&r, 800));
  CHECK(!rate_period(&r, -1) && rate_period(&r, 900) && r.rate == 500000u);
  CHECK(!rate_period(&r, 501) && rate_period(&r, 501) && r.rate == 250000u);
  CHECK(!rate_period(&r, 5000) && !rate_period(&r, 5000) && !rate_period(&r, 5000) && r.rate == 250000u);
  CHECK(!rate_period(&r, 500) && !rate_period(&r, 500));         /* 500 is not more than 500 */
}

/* --- SPAKE2 (c.spake2) ---------------------------------------------------- */

static int fixed_rng(void *ctx, unsigned char *out, size_t len)
{
  unsigned *seed = ctx;
  for (size_t i = 0; i < len; i++) {
    *seed = *seed * 1103515245u + 12345u;
    out[i] = (uint8_t)(*seed >> 16);
  }
  return 0;
}

static void unhex(const char *h, uint8_t *out, size_t n)
{
  for (size_t i = 0; i < n; i++) {
    unsigned v;
    sscanf(h + 2 * i, "%2x", &v);
    out[i] = (uint8_t)v;
  }
}

static void test_spake2(void)
{
  uint8_t  sk[32], h[64], pub[32], want[32], one[32], enc[32], v[32];
  spake2_t a, b;
  uint8_t  ma[32], mb[32], ka[64], kb[64];
  unsigned s1 = 1, s2 = 2;
  static const char cn[] = "adb pair client", sn[] = "adb pair server";

  /* RFC 8032 7.1 test 1: the public key of a secret key */
  unhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60", sk, 32);
  unhex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", want, 32);
  mbedtls_sha512(sk, 32, h, 0);
  h[0] &= 0xF8;
  h[31] = (uint8_t)((h[31] & 0x7F) | 0x40);
  CHECK(spake2_scalarmult_enc(pub, spake2_B, h));
  CHECK(memcmp(pub, want, 32) == 0);

  /* M and N: the first of the SHA-256 chain from their seed that is a
   * point (re-encoded by multiplying by one) */
  memset(one, 0, sizeof one);
  one[0] = 1;
  for (int which = 0; which < 2; which++) {
    const char *seed = which ? "edwards25519 point generation seed (N)" : "edwards25519 point generation seed (M)";
    mbedtls_sha256((const unsigned char *)seed, strlen(seed), enc, 0);
    for (int i = 0; i < 100 && !spake2_scalarmult_enc(v, enc, one); i++)
      mbedtls_sha256(enc, 32, enc, 0);
    CHECK(memcmp(v, which ? spake2_N : spake2_M, 32) == 0);
    CHECK(memcmp(enc, which ? spake2_N : spake2_M, 32) == 0);
  }

  /* the two sides agree on the same password, not on different ones */
  CHECK(spake2_start(&a, SPAKE2_ALICE, cn, sizeof cn, sn, sizeof sn, (const uint8_t *)"123456", 6, fixed_rng, &s1, ma));
  CHECK(spake2_start(&b, SPAKE2_BOB, sn, sizeof sn, cn, sizeof cn, (const uint8_t *)"123456", 6, fixed_rng, &s2, mb));
  CHECK(spake2_finish(&a, mb, ka));
  CHECK(spake2_finish(&b, ma, kb));
  CHECK(memcmp(ka, kb, 64) == 0);
  s1 = 3;
  s2 = 4;
  CHECK(spake2_start(&a, SPAKE2_ALICE, cn, sizeof cn, sn, sizeof sn, (const uint8_t *)"123456", 6, fixed_rng, &s1, ma));
  CHECK(spake2_start(&b, SPAKE2_BOB, sn, sizeof sn, cn, sizeof cn, (const uint8_t *)"123457", 6, fixed_rng, &s2, mb));
  CHECK(spake2_finish(&a, mb, ka));
  CHECK(spake2_finish(&b, ma, kb));
  CHECK(memcmp(ka, kb, 64) != 0);
  /* not a point: y = p (all ones but the top byte 0x7f, low 0xed) */
  memset(enc, 0xFF, 32);
  enc[0] = 0xED;
  enc[31] = 0x7F;
  CHECK(!spake2_finish(&a, enc, ka));
}

/* --- wireless debugging: STLS and pairing -------------------------------- */

static adbtls_t *live_tls;

static bool host_starttls(adb_t *a, void *ctx)
{
  adbkey_t *k = ctx;
  char      err[160];

  if ((live_tls = adbtls_start(&a->t, &k->pk, 10000, err, sizeof err)) == NULL) {
    ev("tls-failed %s", err);
    snprintf(a->error, sizeof a->error, "%.90s", err);
    return false;
  }
  adbtls_transport(live_tls, &a->t);
  ev("tls-up");
  return true;
}

static bool load_key(adbkey_t *k)
{
  char  pem[4096];
  long  len;
  FILE *f;

  if ((f = fopen("work/adbkey.pem", "r")) != NULL) {
    len = (long)fread(pem, 1, sizeof pem - 1, f);
    fclose(f);
  } else {
    len = adbkey_make(pem, sizeof pem);
    if (len > 0 && (f = fopen("work/adbkey.pem", "w")) != NULL) {
      fwrite(pem, 1, (size_t)len, f);
      fclose(f);
    }
  }
  return len > 0 && adbkey_load(k, pem, (size_t)len, "mirrortest@riscos64");
}

static int tcp_to(const char *host, int port)
{
  struct sockaddr_in sa;
  int                fd = socket(AF_INET, SOCK_STREAM, 0), one = 1;

  memset(&sa, 0, sizeof sa);
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)port);
  inet_pton(AF_INET, host, &sa.sin_addr);
  if (connect(fd, (struct sockaddr *)&sa, sizeof sa) != 0) {
    close(fd);
    return -1;
  }
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  return fd;
}

/* mirrortest pair <host> <port> <code>, or pairpw with a password taken
 * whole (the QR code's P:, as Android Studio pairs) */
static bool whole_password;

static int pair(const char *host, int port, const char *code)
{
  adbkey_t        k;
  int             fd;
  adb_transport_t t = { tcp_send, tcp_recv, &fd };
  char            err[160], name[200];
  long            start = 0;
  struct timespec ts;

  if (!load_key(&k)) {
    ev("no-key");
    return 1;
  }
  if ((fd = tcp_to(host, port)) < 0) {
    ev("connect-failed %s", strerror(errno));
    return 1;
  }
  clock_gettime(CLOCK_MONOTONIC, &ts);
  start = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
  if (!(whole_password ? adbpair_password(&t, &k, code, name, sizeof name, err, sizeof err)
                       : adbpair(&t, &k, code, name, sizeof name, err, sizeof err))) {
    ev("pair-failed %s", err);
    return 1;
  }
  clock_gettime(CLOCK_MONOTONIC, &ts);
  ev("paired with \"%s\" in %ld ms", name, ts.tv_sec * 1000 + ts.tv_nsec / 1000000 - start);
  close(fd);
  adbkey_free(&k);
  return 0;
}

/* --- live ------------------------------------------------------------------- */

static long now_ms(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int live(const char *host, int port, const char *jar_path, const char *out, int seconds)
{
  struct sockaddr_in sa;
  int                fd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  adb_transport_t    t = { tcp_send, tcp_recv, &fd };
  adb_t              a;
  adbkey_t           k;
  char               pem[4096], sock[64], cmd[700], text[4096];
  FILE              *f;
  long               len, start;
  uint8_t           *jar;
  struct stat        st;
  int                server, video, control;
  uint32_t           scid;
  scr_video_t        v;
  scr_sink_t         sink = { on_session, on_packet, NULL };
  uint8_t            m[400];

  /* the key: made once, kept in work/ */
  if ((f = fopen("work/adbkey.pem", "r")) != NULL) {
    len = (long)fread(pem, 1, sizeof pem - 1, f);
    fclose(f);
  } else {
    len = adbkey_make(pem, sizeof pem);
    if (len > 0 && (f = fopen("work/adbkey.pem", "w")) != NULL) {
      fwrite(pem, 1, (size_t)len, f);
      fclose(f);
    }
  }
  if (len <= 0 || !adbkey_load(&k, pem, (size_t)len, "mirrortest@riscos64")) {
    ev("no-key");
    return 1;
  }
  memset(&sa, 0, sizeof sa);
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)port);
  inet_pton(AF_INET, host, &sa.sin_addr);
  if (connect(fd, (struct sockaddr *)&sa, sizeof sa) != 0) {
    ev("connect-failed %s", strerror(errno));
    return 1;
  }
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  adb_init(&a, &t, &k.key);
  a.starttls = host_starttls;
  a.starttls_ctx = &k;
  start = now_ms();
  if (!adb_connect(&a, 30000)) {
    ev("adb-failed state %d: %s", a.state, a.error);
    return 1;
  }
  ev("adb online in %ld ms, version %08x, max %u, auth %s: %.60s", now_ms() - start, a.version,
     a.max_payload, a.sent_pubkey ? "public key" : a.sent_signature ? "signature" : "none", a.banner);
  adb_shell(&a, "getprop ro.build.version.release", text, sizeof text, 5000);
  ev("android %s", strtok(text, "\r\n"));

  if (stat(jar_path, &st) != 0 || (jar = malloc((size_t)st.st_size)) == NULL ||
      (f = fopen(jar_path, "rb")) == NULL || fread(jar, 1, (size_t)st.st_size, f) != (size_t)st.st_size) {
    ev("no-jar");
    return 1;
  }
  fclose(f);
  start = now_ms();
  if (!adb_push(&a, jar, (size_t)st.st_size, SCR_JAR_DEVICE, 0644, (uint32_t)time(NULL), 10000)) {
    ev("push-failed: %s", a.error);
    return 1;
  }
  ev("pushed %lld bytes in %ld ms", (long long)st.st_size, now_ms() - start);
  adb_shell(&a, "ls -l " SCR_JAR_DEVICE, text, sizeof text, 5000);
  ev("on phone: %s", strtok(text, "\r\n"));

  srand((unsigned)time(NULL));
  scid = (uint32_t)rand() & 0x7FFFFFFFu;
  scr_server_command(cmd, sizeof cmd, scid, 1024, 4000000, "h264");
  {
    char service[800];
    snprintf(service, sizeof service, "shell:%s", cmd);
    if ((server = adb_open(&a, service, 5000)) < 0) {
      ev("server-failed");
      return 1;
    }
  }
  /* the server needs a moment to listen */
  scr_socket_name(sock, sizeof sock, scid);
  video = -1;
  for (int tries = 0; tries < 50 && video < 0; tries++) {
    char log[2048];
    long n = adb_read(&a, server, log, sizeof log - 1, 100);
    if (n > 0) {
      log[n] = 0;
      printf("SERVER %s", log);
    }
    video = adb_open(&a, sock, 2000);
  }
  if (video < 0) {
    ev("video-socket-failed");
    return 1;
  }
  if ((control = adb_open(&a, sock, 5000)) < 0) {
    ev("control-socket-failed");
    return 1;
  }
  ev("sockets open: video %d control %d", video, control);
  h264 = fopen(out, "wb");
  scr_video_init(&v, true);
  start = now_ms();
  {
    bool pressed = false;
    while (now_ms() - start < seconds * 1000L) {
      uint8_t buf[65536];
      long    n = adb_read(&a, video, buf, sizeof buf, 100);
      if (n < 0) {
        ev("video-closed");
        break;
      }
      if (n > 0 && !scr_video_feed(&v, buf, (size_t)n, &sink)) {
        ev("video-bad");
        break;
      }
      /* the server's log, if any */
      {
        char log[2048];
        long ln = adb_read(&a, server, log, sizeof log - 1, 0);
        if (ln > 0) {
          log[ln] = 0;
          printf("SERVER %s", log);
        }
      }
      /* input after a second: Home, then a touch at the centre */
      if (!pressed && now_ms() - start > 1000 && v.width != 0) {
        size_t l;
        pressed = true;
        l = scr_msg_key(m, SCR_DOWN, AK_HOME, 0, 0);
        l += scr_msg_key(m + l, SCR_UP, AK_HOME, 0, 0);
        ev("home-sent %d", adb_write(&a, control, m, l, 2000));
        l = scr_msg_touch(m, SCR_DOWN, SCR_POINTER_MOUSE, (int)v.width / 2, (int)v.height / 2, v.width,
                          v.height, 1.0f, SCR_BUTTON_PRIMARY, SCR_BUTTON_PRIMARY);
        l += scr_msg_touch(m + l, SCR_UP, SCR_POINTER_MOUSE, (int)v.width / 2, (int)v.height / 2, v.width,
                           v.height, 0.0f, SCR_BUTTON_PRIMARY, 0);
        ev("touch-sent %d", adb_write(&a, control, m, l, 2000));
      }
    }
  }
  fclose(h264);
  h264 = NULL;
  ev("stream: device \"%s\" codec %08x %ux%u, %u packets (%u config, %u key), %ld ms", v.name, v.codec,
     v.width, v.height, packets, configs, keys, now_ms() - start);
  adb_shell(&a, "dumpsys window | grep -m1 mCurrentFocus", text, sizeof text, 5000);
  ev("focus %s", strtok(text, "\r\n"));
  adb_close(&a, control);
  adb_close(&a, video);
  adb_close(&a, server);
  scr_video_free(&v);
  adb_free(&a);
  adbkey_free(&k);
  close(fd);
  return 0;
}

int main(int argc, char **argv)
{
  mkdir("work", 0755);
  if (argc >= 2 && strcmp(argv[1], "unit") == 0)
    return unit();
  if (argc >= 5 && strcmp(argv[1], "pair") == 0)
    return pair(argv[2], atoi(argv[3]), argv[4]);
  if (argc >= 5 && strcmp(argv[1], "pairpw") == 0) {
    whole_password = true;
    return pair(argv[2], atoi(argv[3]), argv[4]);
  }
  if (argc >= 6 && strcmp(argv[1], "live") == 0)
    return live(argv[2], atoi(argv[3]), argv[4], argv[5], argc >= 7 ? atoi(argv[6]) : 5);
  fprintf(stderr, "mirrortest unit | pair <host> <port> <code> | live <host> <port> <jar> <out.h264> [seconds]\n");
  return 2;
}
