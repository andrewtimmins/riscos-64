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
/* payloadhost.c: c.payload, the module's payload transfer, on this
 * computer: BSD sockets, mbedTLS (c/hosttls.c in AcornSSL's place) and
 * stdio as its operations, as c.files gives it the Internet module,
 * AcornSSL and OS_GBPB.  phonepeer.py plays the phone against it:
 *
 *   payloadhost DIR fetch PORT SIZE FILE PAIRED-FP
 *       the phone's file from 127.0.0.1:PORT into FILE
 *   payloadhost DIR offer FILE PAIRED-FP [WAIT] [OTHER]
 *       FILE offered: the share packet (made by c.kdc, as the module
 *       sends it) printed as "PACKET <json>", the phone's connection
 *       taken; OTHER says the connection is not from the link's address
 *
 * DIR holds our certificate (made once).  Progress lines "PROGRESS done
 * total" and log lines go to stdout; the last line is "RESULT <n>
 * <moved> <reason>" (h.payload's pp_result_t). */

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "hosttls.h"
#include "kdc.h"
#include "payload.h"

typedef struct {
  const char *path;
  FILE       *file;
  int         sock;
  bool        other;               /* pretend the connection came from elsewhere */
  htls_t     *tls[8];
  int         ntls;
} ctx_t;

static ctx_t ctx;

static long h_connect_tls(void *c_, unsigned port)
{
  ctx_t             *c = c_;
  struct sockaddr_in sa;
  int                s = socket(AF_INET, SOCK_STREAM, 0);
  htls_t            *t;

  memset(&sa, 0, sizeof sa);
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)port);
  sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (s < 0 || connect(s, (struct sockaddr *)&sa, sizeof sa) != 0) {
    if (s >= 0)
      close(s);
    return 0;
  }
  if ((t = htls_start(s, false)) == NULL) {
    close(s);
    return -1;
  }
  c->tls[c->ntls] = t;
  return ++c->ntls;
}

static long h_listen(void *c_, unsigned first, unsigned last, unsigned *port)
{
  int                s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  struct sockaddr_in sa;
  unsigned           p;

  (void)c_;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  for (p = first; p <= last; p++) {
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)p);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(s, (struct sockaddr *)&sa, sizeof sa) == 0)
      break;
  }
  if (p > last || listen(s, 1) != 0) {
    close(s);
    return -1;
  }
  *port = p;
  return s;
}

static long h_accept(void *c_, long ls, int seconds, bool *from_link)
{
  ctx_t        *c = c_;
  struct pollfd pf = { (int)ls, POLLIN, 0 };
  int           s;

  if (poll(&pf, 1, seconds * 1000) <= 0)
    return 0;
  if ((s = accept((int)ls, NULL, NULL)) < 0)
    return 0;
  *from_link = !c->other;
  c->sock = s;
  return s;
}

static long h_server_tls(void *c_, long s)
{
  ctx_t  *c = c_;
  htls_t *t = htls_start((int)s, true);

  if (t == NULL) {
    close((int)s);
    return -1;
  }
  c->tls[c->ntls] = t;
  return ++c->ntls;
}

static void h_close_listener(void *c_, long ls)
{
  (void)c_;
  close((int)ls);
}

static bool loud;

static void capture(kdc_link_t *l, const char *line, size_t len)
{
  (void)l;
  if (!loud)
    return;
  printf("PACKET %.*s", (int)len, line);
  if (len == 0 || line[len - 1] != '\n')
    printf("\n");
  fflush(stdout);
}

static kdc_self_t self = { "0123456789abcdef0123456789abcdef", "Test machine", "desktop", 1716, KC_ALL };
static int64_t    offer_size;

/* The share packet, made by c.kdc on a link as the module's is once
 * ready and paired (the earlier packets kept quiet). */
static bool h_announce(void *c_, unsigned port)
{
  ctx_t      *c = c_;
  kdc_link_t  l;
  kdc_event_t e;
  char        line[2048];
  static const uint8_t mine[] = { 0x30, 0x02, 0x01, 0x02 }, theirs[] = { 0x30, 0x02, 0x01, 0x01 };
  const char *leaf = strrchr(c->path, '/') != NULL ? strrchr(c->path, '/') + 1 : c->path;
  bool        ok;

  loud = false;
  kdc_link_init(&l, &self, capture, NULL);
  snprintf(line, sizeof line,
           "{\"id\":0,\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"phone_0123456789abcdef0123456789ab\","
           "\"protocolVersion\":8,\"deviceName\":\"Pretend phone\",\"deviceType\":\"phone\",\"tcpPort\":1716,"
           "\"targetDeviceId\":\"%s\",\"targetProtocolVersion\":8}}", self.id);
  ok = kdc_take_identity(&l, &self, line, strlen(line)) && kdc_tls_up(&l, mine, sizeof mine, theirs, sizeof theirs);
  snprintf(line, sizeof line,
           "{\"id\":0,\"type\":\"kdeconnect.identity\",\"body\":{\"deviceId\":\"phone_0123456789abcdef0123456789ab\","
           "\"protocolVersion\":8,\"deviceName\":\"Pretend phone\",\"deviceType\":\"phone\","
           "\"incomingCapabilities\":[\"kdeconnect.share.request\"],\"outgoingCapabilities\":[\"kdeconnect.share.request\"]}}");
  ok = ok && kdc_receive(&l, line, strlen(line), 1000, &e) == KE_READY;
  kdc_set_trusted(&l, true);
  loud = true;
  ok = ok && kdc_send_share_file(&l, leaf, offer_size, port, 0, false);
  loud = false;
  kdc_link_free(&l);
  return ok;
}

static htls_t *tls_of(void *c_, long h)
{
  ctx_t *c = c_;

  return h >= 1 && h <= c->ntls ? c->tls[h - 1] : NULL;
}

static bool h_peer_fingerprint(void *c_, long h, char fp[65])
{
  static const char hex[] = "0123456789abcdef";
  uint8_t           der[4096], sum[32];
  size_t            n = htls_peer_cert(tls_of(c_, h), der, sizeof der);

  if (n == 0)
    return false;
  kdc_sha256(der, n, sum);
  for (int i = 0; i < 32; i++) {
    fp[i * 2] = hex[sum[i] >> 4];
    fp[i * 2 + 1] = hex[sum[i] & 15];
  }
  fp[64] = 0;
  return true;
}

static long h_recv(void *c_, long h, void *buf, size_t len)
{
  return htls_read(tls_of(c_, h), buf, len);
}

static long h_send(void *c_, long h, const void *buf, size_t len)
{
  return htls_write(tls_of(c_, h), buf, len) ? (long)len : -1;
}

static void h_close(void *c_, long h)
{
  ctx_t *c = c_;

  htls_close(tls_of(c_, h));                /* the socket too */
  if (h >= 1 && h <= c->ntls)
    c->tls[h - 1] = NULL;
}

static bool h_open(void *c_, bool write)
{
  ctx_t *c = c_;

  c->file = fopen(c->path, write ? "wb" : "rb");
  return c->file != NULL;
}

static bool h_write(void *c_, const void *buf, size_t len)
{
  ctx_t *c = c_;

  return fwrite(buf, 1, len, c->file) == len;
}

static long h_read(void *c_, void *buf, size_t len)
{
  ctx_t *c = c_;

  return (long)fread(buf, 1, len, c->file);
}

static void h_close_file(void *c_)
{
  ctx_t *c = c_;

  if (c->file != NULL)
    fclose(c->file);
  c->file = NULL;
}

static void h_remove_file(void *c_)
{
  ctx_t *c = c_;

  remove(c->path);
}

static void h_progress(void *c_, int64_t done, int64_t total)
{
  static int64_t last = -1;

  (void)c_;
  /* every quarter, and the end */
  if (done == total || total == 0 || last < 0 || done * 4 / total != last * 4 / total)
    printf("PROGRESS %lld %lld\n", (long long)done, (long long)total);
  last = done;
}

static void h_log(void *c_, const char *text)
{
  (void)c_;
  printf("LOG %s\n", text);
}

int main(int argc, char *argv[])
{
  pp_ops_t    o = { &ctx, h_connect_tls, h_listen, h_accept, h_server_tls, h_close_listener, h_announce,
                    h_peer_fingerprint, h_recv, h_send, h_close, h_open, h_write, h_read, h_close_file,
                    h_remove_file, NULL, h_progress, h_log };
  pp_result_t r;
  int64_t     moved = 0;

  setvbuf(stdout, NULL, _IOLBF, 0);
  signal(SIGPIPE, SIG_IGN);                 /* a phone gone part way is a result, not a death */
  if (argc < 3 || !htls_setup(argv[1], self.id)) {
    fprintf(stderr, "payloadhost DIR setup | fetch PORT SIZE FILE FP | offer FILE FP [WAIT] [OTHER]\n");
    return 2;
  }
  if (strcmp(argv[2], "setup") == 0)
    return 0;                               /* our certificate made */
  ctx.sock = -1;
  if (strcmp(argv[2], "fetch") == 0 && argc >= 7) {
    ctx.path = argv[5];
    r = payload_fetch(&o, (unsigned)atoi(argv[3]), atoll(argv[4]), argv[6], &moved);
  } else if (strcmp(argv[2], "offer") == 0 && argc >= 5) {
    FILE *f = fopen(argv[3], "rb");
    ctx.path = argv[3];
    if (f != NULL) {
      fseek(f, 0, SEEK_END);
      offer_size = ftell(f);
      fclose(f);
    }
    ctx.other = argc >= 7 && strcmp(argv[6], "other") == 0;
    r = payload_offer(&o, offer_size, argv[4], argc >= 6 ? atoi(argv[5]) : 10, &moved);
  } else {
    fprintf(stderr, "payloadhost: what?\n");
    return 2;
  }
  printf("RESULT %d %lld %s\n", (int)r, (long long)moved, payload_reason(r));
  return 0;
}
