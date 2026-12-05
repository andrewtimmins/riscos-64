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

/* peer.c: PhoneLink's protocol core (c.kdc, c.json, c.sha256) on this
 * computer, with sockets and mbedTLS (hosttls.c) where the module has
 * the Internet module and AcornSSL: it pairs with the KDE Connect app on
 * a phone or an Android emulator and does what the module does with
 * each event, printing it.  Commands on standard input, one a line:
 *
 *   pair | accept | reject | unpair | ping [text] | ring | clip <text>
 *   url <url> | text <text> | file <path> | dismiss <id> | reply <id> <text>
 *   action <id> <action> | play <player> <action> | sms <number> <text>
 *   commands | udp <host> [port] | connect <host> [port] | quit
 *
 * Options: -d <dir> (certificate, trust and received files; default
 * work/peer), -p <tcp port> (default 1720), -u <udp port> (1716, 0 for
 * none), -H <host> (connect to this address whatever the identity came
 * from: an emulator behind adb forward is 127.0.0.1).
 *
 * Lines beginning "EV " are the events, for test/live to read. */

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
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

#include "hosttls.h"
#include "json.h"
#include "kdc.h"

static kdc_self_t  self;
static kdc_link_t  link_;
static htls_t     *tls;
static char        dir[400] = "work/peer";
static char        force_host[64];
static char        peer_host[64];
static int         tcp_port = 1720, udp_port = 1716;
static char        rx[KDC_MAX_LINE];
static size_t      rx_len;
static bool        connected;

static int64_t now_s(void) { return (int64_t)time(NULL); }
static int64_t now_ms(void)
{
  struct timespec t;
  clock_gettime(CLOCK_REALTIME, &t);
  return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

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

/* --- the trust store: dir/trusted, "id sha256-of-certificate" lines ---------- */

static void fingerprint(const uint8_t *der, size_t n, char out[65])
{
  uint8_t h[32];
  kdc_sha256(der, n, h);
  for (int i = 0; i < 32; i++)
    sprintf(out + i * 2, "%02x", h[i]);
}

static bool trusted(const char *id, const char *fp)
{
  char  path[512], line[256];
  FILE *f;
  bool  yes = false;

  snprintf(path, sizeof path, "%s/trusted", dir);
  if ((f = fopen(path, "r")) == NULL)
    return false;
  while (fgets(line, sizeof line, f) != NULL) {
    char i[64], p[80];
    if (sscanf(line, "%63s %79s", i, p) == 2 && strcmp(i, id) == 0 && strcmp(p, fp) == 0)
      yes = true;
  }
  fclose(f);
  return yes;
}

static void trust(const char *id, const char *fp, bool keep)
{
  char  path[512], tmp[520], line[256];
  FILE *f, *o;

  snprintf(path, sizeof path, "%s/trusted", dir);
  snprintf(tmp, sizeof tmp, "%s.new", path);
  if ((o = fopen(tmp, "w")) == NULL)
    return;
  if ((f = fopen(path, "r")) != NULL) {
    while (fgets(line, sizeof line, f) != NULL)
      if (strncmp(line, id, strlen(id)) != 0)
        fputs(line, o);
    fclose(f);
  }
  if (keep)
    fprintf(o, "%s %s\n", id, fp);
  fclose(o);
  rename(tmp, path);
}

/* --- sending ----------------------------------------------------------------- */

static void send_line(kdc_link_t *l, const char *line, size_t len)
{
  (void)l;
  printf("TX %.*s", (int)len, line);
  if (tls != NULL)
    (void)htls_write(tls, line, len);
}

static void drop(void)
{
  if (tls != NULL)
    htls_close(tls);
  tls = NULL;
  connected = false;
  kdc_link_free(&link_);
  ev("closed");
}

/* A plain TCP connection made or taken: the identity, TLS, keys. */
static bool begin(int fd, bool we_connected)
{
  uint8_t peer_key[600], peer_cert[4096];
  size_t  pk, pc, mk;
  char    fp[65];
  const uint8_t *mine;

  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  if (we_connected) {
    /* We are the TCP client: our plain identity first, then the TLS
     * server's role. */
    size_t n;
    char  *s = kdc_identity_plain(&self, link_.id, link_.protocol, &n);
    printf("TX(plain) %s", s);
    if (s == NULL || send(fd, s, n, 0) != (ssize_t)n) {
      free(s);
      close(fd);
      return false;
    }
    free(s);
  } else {
    /* The phone connected: its plain identity, then we are the TLS
     * client. */
    char   line[8192];
    size_t n = 0;
    while (n < sizeof line - 1) {
      ssize_t r = recv(fd, line + n, 1, 0);
      if (r <= 0) {
        close(fd);
        return false;
      }
      if (line[n] == '\n')
        break;
      n++;
    }
    line[n] = 0;
    printf("RX(plain) %s\n", line);
    kdc_link_init(&link_, &self, send_line, NULL);
    if (!kdc_take_identity(&link_, &self, line, n)) {
      ev("identity-refused");
      close(fd);
      return false;
    }
  }
  tls = htls_start(fd, we_connected);
  if (tls == NULL) {
    ev("tls-failed");
    close(fd);
    return false;
  }
  pk = htls_peer_key(tls, peer_key, sizeof peer_key);
  pc = htls_peer_cert(tls, peer_cert, sizeof peer_cert);
  mine = htls_my_key(&mk);
  fingerprint(peer_cert, pc, fp);
  {
    /* the phone's certificate, for looking at (openssl x509 -inform der) */
    char  path[512];
    FILE *f;
    snprintf(path, sizeof path, "%s/peer.der", dir);
    if ((f = fopen(path, "wb")) != NULL) {
      fwrite(peer_cert, 1, pc, f);
      fclose(f);
    }
  }
  ev("tls %s peer-key %zu bytes cert %s", htls_version(tls), pk, fp);
  connected = true;
  link_.incoming = !we_connected;
  kdc_set_trusted(&link_, trusted(link_.id, fp));
  if (!kdc_tls_up(&link_, mine, mk, peer_key, pk)) {
    drop();
    return false;
  }
  if (link_.state == KL_READY)
    ev("ready %s \"%s\" %s v%d paired=%d", link_.id, link_.name, link_.type, link_.protocol,
       link_.pair == KP_PAIRED);
  rx_len = 0;
  return true;
}

static void connect_to(const char *host, unsigned port)
{
  struct sockaddr_in sa;
  int                fd = socket(AF_INET, SOCK_STREAM, 0);

  memset(&sa, 0, sizeof sa);
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)port);
  inet_pton(AF_INET, host, &sa.sin_addr);
  if (connect(fd, (struct sockaddr *)&sa, sizeof sa) != 0) {
    ev("connect-failed %s:%u %s", host, port, strerror(errno));
    close(fd);
    return;
  }
  snprintf(peer_host, sizeof peer_host, "%s", host);
  (void)begin(fd, true);
}

/* --- payloads ---------------------------------------------------------------- */

static bool exists(const char *name, void *ctx)
{
  char        path[700];
  struct stat st;
  snprintf(path, sizeof path, "%s/%s", (const char *)ctx, name);
  return stat(path, &st) == 0;
}

/* The phone's file at port: we connect and are the TLS client. */
static void fetch(const char *name, int64_t size, unsigned port)
{
  char               dl[500], safe[256], uniq[300], path[900];
  struct sockaddr_in sa;
  int                fd = socket(AF_INET, SOCK_STREAM, 0);
  htls_t            *t;
  FILE              *f;
  int64_t            got = 0;
  char               buf[65536];

  snprintf(dl, sizeof dl, "%s/Downloads", dir);
  mkdir(dl, 0755);
  kdc_safe_name(name, safe, sizeof safe);
  if (!kdc_unique_name(safe, exists, dl, uniq, sizeof uniq))
    return;
  snprintf(path, sizeof path, "%s/%s", dl, uniq);
  memset(&sa, 0, sizeof sa);
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)port);
  inet_pton(AF_INET, force_host[0] ? force_host : peer_host, &sa.sin_addr);
  if (connect(fd, (struct sockaddr *)&sa, sizeof sa) != 0 || (t = htls_start(fd, false)) == NULL) {
    ev("payload-failed %s", strerror(errno));
    close(fd);
    return;
  }
  if ((f = fopen(path, "wb")) == NULL) {
    htls_close(t);
    return;
  }
  while (got < size) {
    long n = htls_read(t, buf, (size_t)(size - got) < sizeof buf ? (size_t)(size - got) : sizeof buf);
    if (n <= 0)
      break;
    fwrite(buf, 1, (size_t)n, f);
    got += n;
  }
  fclose(f);
  htls_close(t);
  ev("received-file %s %lld/%lld", path, (long long)got, (long long)size);
}

/* Our file for the phone: listen on the first free payload port, say
 * so, and serve it to the first taker as the TLS server. */
static void offer(const char *path)
{
  struct sockaddr_in sa;
  struct stat        st;
  int                ls = socket(AF_INET, SOCK_STREAM, 0), fd, one = 1;
  unsigned           port;
  const char        *base = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
  htls_t            *t;
  FILE              *f;
  char               buf[65536];
  size_t             n;
  int64_t            sent = 0;
  struct pollfd      p;

  if (stat(path, &st) != 0 || (f = fopen(path, "rb")) == NULL) {
    ev("no-file %s", path);
    close(ls);
    return;
  }
  setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  for (port = KDC_PAYLOAD_FIRST; port <= KDC_PAYLOAD_LAST; port++) {
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    if (bind(ls, (struct sockaddr *)&sa, sizeof sa) == 0)
      break;
  }
  if (port > KDC_PAYLOAD_LAST || listen(ls, 1) != 0) {
    ev("no-payload-port");
    fclose(f);
    close(ls);
    return;
  }
  if (!kdc_send_share_file(&link_, base, (int64_t)st.st_size, port, (int64_t)st.st_mtime * 1000, false)) {
    ev("share-refused");
    fclose(f);
    close(ls);
    return;
  }
  p.fd = ls;
  p.events = POLLIN;
  if (poll(&p, 1, 30000) <= 0 || (fd = accept(ls, NULL, NULL)) < 0) {
    ev("payload-not-taken");
    fclose(f);
    close(ls);
    return;
  }
  close(ls);
  if ((t = htls_start(fd, true)) == NULL) {
    ev("payload-tls-failed");
    fclose(f);
    return;
  }
  while ((n = fread(buf, 1, sizeof buf, f)) > 0 && htls_write(t, buf, n))
    sent += (int64_t)n;
  fclose(f);
  htls_close(t);
  ev("sent-file %s %lld bytes port %u", base, (long long)sent, port);
}

/* --- events ------------------------------------------------------------------ */

static void handle(const char *line, size_t len)
{
  kdc_event_t e;

  printf("RX %.*s\n", (int)len, line);
  switch (kdc_receive(&link_, line, len, now_s(), &e)) {
  case KE_CLOSE:
    drop();
    break;
  case KE_READY:
    ev("ready %s \"%s\" %s v%d paired=%d in=%03x out=%03x", link_.id, link_.name, link_.type,
       link_.protocol, link_.pair == KP_PAIRED, link_.peer_in, link_.peer_out);
    if (link_.pair == KP_PAIRED)
      goto paired_now;
    break;
  case KE_PAIR_REQUEST:
    ev("pair-request key %s", link_.key);
    break;
  case KE_PAIRED: {
    uint8_t cert[4096];
    char    fp[65];
    size_t  n = htls_peer_cert(tls, cert, sizeof cert);
    fingerprint(cert, n, fp);
    trust(link_.id, fp, true);
    ev("paired key %s", link_.key);
  paired_now:
    {
      static const char *const keys[] = { "lock", "beep" };
      static const char *const names[] = { "Lock the screen", "Beep" };
      static const char *const cmds[] = { "*Lock", "*Beep" };
      (void)kdc_send_commands(&link_, keys, names, cmds, 2);
      (void)kdc_send_notification_request(&link_);
      (void)kdc_send_keyboard_state(&link_, true);
    }
    break;
  }
  case KE_UNPAIRED:
    trust(link_.id, "", false);
    ev("unpaired");
    break;
  case KE_BATTERY:
    ev("battery %d charging=%d", link_.battery, link_.charging);
    break;
  case KE_NOTIFICATION:
    ev("notification id=%s app=\"%s\" title=\"%s\" text=\"%s\" reply=%s actions=%zu", e.text,
       json_str(e.body, "appName", ""), json_str(e.body, "title", ""), json_str(e.body, "text", ""),
       json_str(e.body, "requestReplyId", "-"), json_count(json_get(e.body, "actions")));
    break;
  case KE_NOTIFICATION_GONE:
    ev("notification-gone id=%s", e.text);
    break;
  case KE_CLIPBOARD:
    ev("clipboard \"%s\"", e.text);
    break;
  case KE_PING:
    ev("ping \"%s\"", e.text != NULL ? e.text : "");
    break;
  case KE_FIND_ME:
    ev("find-me");
    break;
  case KE_SHARE_FILE:
    ev("share-file \"%s\" %lld bytes port %u", e.text, (long long)e.size, e.port);
    fetch(e.text, e.size, e.port);
    break;
  case KE_SHARE_TEXT:
    ev("share-text \"%s\"", e.text);
    break;
  case KE_SHARE_URL:
    ev("share-url \"%s\"", e.text);
    break;
  case KE_MPRIS:
    ev("mpris player=\"%s\" playing=%d title=\"%s\"", json_str(e.body, "player", ""),
       json_bool(e.body, "isPlaying", false), json_str(e.body, "title", ""));
    break;
  case KE_MOUSE:
    ev("mouse dx=%d dy=%d scroll=%d buttons=%x", e.dx, e.dy, e.scroll, e.buttons);
    break;
  case KE_KEY:
    ev("key \"%s\" special=%u mods=%x", e.text != NULL ? e.text : "", e.special, e.mods);
    if (json_bool(e.body, "sendAck", false))
      (void)kdc_send_mousepad_echo(&link_, &e);
    break;
  case KE_RUN_COMMAND:
    ev("run-command %s", e.text);
    break;
  case KE_SMS_MESSAGES:
    ev("sms-messages %zu", json_count(json_get(e.body, "messages")));
    break;
  default:
    break;
  }
}

/* The two keys and the timestamp, for settling the key's byte order
 * against what the phone shows (test/live). */
static void keys_line(void)
{
  char a[1024], b[1024];

  for (size_t i = 0; i < link_.my_key_len && i < 500; i++)
    sprintf(a + i * 2, "%02x", link_.my_key[i]);
  for (size_t i = 0; i < link_.peer_key_len && i < 500; i++)
    sprintf(b + i * 2, "%02x", link_.peer_key[i]);
  a[link_.my_key_len < 500 ? link_.my_key_len * 2 : 1000] = 0;
  b[link_.peer_key_len < 500 ? link_.peer_key_len * 2 : 1000] = 0;
  ev("keys ts %lld mine %s theirs %s", (long long)link_.pair_time, a, b);
}

static void command(char *s)
{
  char *arg = strchr(s, ' ');

  if (arg != NULL)
    *arg++ = 0;
  if (strcmp(s, "pair") == 0) {
    ev("pair-sent %d key %s", kdc_pair_request(&link_, now_s()), link_.key);
    keys_line();
  }
  else if (strcmp(s, "accept") == 0 || strcmp(s, "reject") == 0) {
    bool yes = s[0] == 'a';
    if (kdc_pair_answer(&link_, yes) && yes) {
      uint8_t cert[4096];
      char    fp[65];
      size_t  n = htls_peer_cert(tls, cert, sizeof cert);
      fingerprint(cert, n, fp);
      trust(link_.id, fp, true);
      ev("paired key %s", link_.key);
    }
  } else if (strcmp(s, "unpair") == 0) {
    kdc_unpair(&link_);
    trust(link_.id, "", false);
  } else if (strcmp(s, "ping") == 0)
    ev("ping-sent %d", kdc_send_ping(&link_, arg));
  else if (strcmp(s, "ring") == 0)
    ev("ring-sent %d", kdc_send_ring(&link_));
  else if (strcmp(s, "clip") == 0 && arg != NULL)
    ev("clip-sent %d", kdc_send_clipboard(&link_, arg, now_ms()));
  else if (strcmp(s, "url") == 0 && arg != NULL)
    ev("url-sent %d", kdc_send_share_url(&link_, arg));
  else if (strcmp(s, "text") == 0 && arg != NULL)
    ev("text-sent %d", kdc_send_share_text(&link_, arg));
  else if (strcmp(s, "file") == 0 && arg != NULL)
    offer(arg);
  else if (strcmp(s, "dismiss") == 0 && arg != NULL)
    ev("dismiss-sent %d", kdc_send_notification_dismiss(&link_, arg));
  else if (strcmp(s, "reply") == 0 && arg != NULL) {
    char *msg = strchr(arg, ' ');
    if (msg != NULL) {
      *msg++ = 0;
      ev("reply-sent %d", kdc_send_notification_reply(&link_, arg, msg));
    }
  } else if (strcmp(s, "action") == 0 && arg != NULL) {
    char *a = strchr(arg, ' ');
    if (a != NULL) {
      *a++ = 0;
      ev("action-sent %d", kdc_send_notification_action(&link_, arg, a));
    }
  } else if (strcmp(s, "play") == 0 && arg != NULL) {
    char *a = strchr(arg, ' ');
    if (a != NULL) {
      *a++ = 0;
      ev("mpris-sent %d", kdc_send_mpris_action(&link_, arg, a));
    }
  } else if (strcmp(s, "players") == 0)
    ev("players-sent %d", kdc_send_mpris_list_request(&link_));
  else if (strcmp(s, "sms") == 0 && arg != NULL) {
    char *a = strchr(arg, ' ');
    if (a != NULL) {
      *a++ = 0;
      ev("sms-sent %d", kdc_send_sms(&link_, arg, a));
    }
  } else if (strcmp(s, "conversations") == 0)
    ev("conversations-sent %d", kdc_send_sms_conversations_request(&link_));
  else if (strcmp(s, "udp") == 0 && arg != NULL) {
    char               host[64] = "";
    unsigned           port = KDC_UDP_PORT;
    struct sockaddr_in sa;
    size_t             n;
    char              *id = kdc_identity_udp(&self, &n);
    int                us = socket(AF_INET, SOCK_DGRAM, 0), one = 1;
    sscanf(arg, "%63s %u", host, &port);
    setsockopt(us, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    sa.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host, &sa.sin_addr);
    ev("udp-sent %zd", sendto(us, id, n, 0, (struct sockaddr *)&sa, sizeof sa));
    free(id);
    close(us);
  } else if (strcmp(s, "connect") == 0 && arg != NULL) {
    char     host[64] = "";
    unsigned port = KDC_TCP_FIRST;
    sscanf(arg, "%63s %u", host, &port);
    kdc_link_init(&link_, &self, send_line, NULL);
    connect_to(host, port);
  } else if (strcmp(s, "quit") == 0)
    exit(0);
  else
    ev("unknown-command %s", s);
}

int main(int argc, char **argv)
{
  int                ls, us = -1, one = 1, opt;
  struct sockaddr_in sa;
  char               idpath[512], in[4096];
  size_t             in_len = 0;
  FILE              *f;

  while ((opt = getopt(argc, argv, "d:p:u:H:")) != -1)
    switch (opt) {
    case 'd': snprintf(dir, sizeof dir, "%s", optarg); break;
    case 'p': tcp_port = atoi(optarg); break;
    case 'u': udp_port = atoi(optarg); break;
    case 'H': snprintf(force_host, sizeof force_host, "%s", optarg); break;
    default: return 2;
    }
  mkdir(dir, 0755);
  /* Our id: made once, kept. */
  snprintf(idpath, sizeof idpath, "%s/id", dir);
  if ((f = fopen(idpath, "r")) == NULL || fscanf(f, "%39s", self.id) != 1) {
    FILE *r = fopen("/dev/urandom", "rb");
    uint8_t b[16];
    if (r == NULL || fread(b, 1, 16, r) != 16)
      return 1;
    fclose(r);
    for (int i = 0; i < 16; i++)
      sprintf(self.id + i * 2, "%02x", b[i]);
    if (f != NULL)
      fclose(f);
    f = fopen(idpath, "w");
    fprintf(f, "%s\n", self.id);
  }
  fclose(f);
  snprintf(self.name, sizeof self.name, "RiscOS-64 host peer");
  snprintf(self.type, sizeof self.type, "desktop");
  self.tcp_port = (unsigned)tcp_port;
  self.plugins = KC_ALL;
  if (!htls_setup(dir, self.id)) {
    fprintf(stderr, "no certificate\n");
    return 1;
  }
  ev("self %s tcp %d udp %d", self.id, tcp_port, udp_port);

  ls = socket(AF_INET, SOCK_STREAM, 0);
  setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  memset(&sa, 0, sizeof sa);
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)tcp_port);
  if (bind(ls, (struct sockaddr *)&sa, sizeof sa) != 0 || listen(ls, 4) != 0) {
    perror("tcp");
    return 1;
  }
  if (udp_port != 0) {
    us = socket(AF_INET, SOCK_DGRAM, 0);
    setsockopt(us, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    sa.sin_port = htons((uint16_t)udp_port);
    if (bind(us, (struct sockaddr *)&sa, sizeof sa) != 0) {
      perror("udp");
      return 1;
    }
  }
  kdc_link_init(&link_, &self, send_line, NULL);
  for (;;) {
    struct pollfd p[4];
    int           np = 0;
    int           pi_in, pi_ls, pi_us = -1, pi_tls = -1;

    p[np].fd = 0; p[np].events = POLLIN; pi_in = np++;
    p[np].fd = ls; p[np].events = POLLIN; pi_ls = np++;
    if (us >= 0) { p[np].fd = us; p[np].events = POLLIN; pi_us = np++; }
    if (connected) {
      p[np].fd = htls_fd(tls); p[np].events = POLLIN; pi_tls = np++;
    }
    if (poll(p, (nfds_t)np, 1000) < 0 && errno != EINTR)
      return 1;
    if (kdc_tick(&link_, now_s()))
      ev("pairing-lapsed");
    if (p[pi_in].revents & (POLLIN | POLLHUP)) {
      ssize_t r = read(0, in + in_len, sizeof in - 1 - in_len);
      if (r <= 0) {
        /* stdin closed: keep running until killed, as a daemon would */
        p[pi_in].fd = -1;
        close(0);
        open("/dev/null", O_RDONLY);
        sleep(1);
      } else {
        char *nl;
        in_len += (size_t)r;
        in[in_len] = 0;
        while ((nl = strchr(in, '\n')) != NULL) {
          *nl = 0;
          if (in[0] != 0)
            command(in);
          memmove(in, nl + 1, in_len - (size_t)(nl + 1 - in) + 1);
          in_len -= (size_t)(nl + 1 - in);
        }
      }
    }
    if (p[pi_ls].revents & POLLIN) {
      struct sockaddr_in from;
      socklen_t          fl = sizeof from;
      int                fd = accept(ls, (struct sockaddr *)&from, &fl);
      if (fd >= 0) {
        if (connected)
          close(fd);
        else {
          inet_ntop(AF_INET, &from.sin_addr, peer_host, sizeof peer_host);
          ev("incoming from %s", peer_host);
          (void)begin(fd, false);
        }
      }
    }
    if (pi_us >= 0 && (p[pi_us].revents & POLLIN)) {
      char               buf[8192];
      struct sockaddr_in from;
      socklen_t          fl = sizeof from;
      ssize_t            n = recvfrom(us, buf, sizeof buf - 1, 0, (struct sockaddr *)&from, &fl);
      if (n > 0 && !connected) {
        kdc_link_t probe;
        char       host[64];
        buf[n] = 0;
        inet_ntop(AF_INET, &from.sin_addr, host, sizeof host);
        printf("RX(udp %s) %s", host, buf);
        kdc_link_init(&probe, &self, send_line, NULL);
        if (kdc_take_identity(&probe, &self, buf, (size_t)n)) {
          ev("discovered %s \"%s\" at %s tcp %u", probe.id, probe.name, host, probe.tcp_port);
          link_ = probe;
          connect_to(force_host[0] ? force_host : host, probe.tcp_port ? probe.tcp_port : KDC_TCP_FIRST);
        }
      }
    }
    if (pi_tls >= 0 && (p[pi_tls].revents & (POLLIN | POLLHUP))) {
      do {
        long n = htls_read(tls, rx + rx_len, sizeof rx - 1 - rx_len);
        char *nl;
        if (n <= 0) {
          drop();
          break;
        }
        rx_len += (size_t)n;
        while (connected && (nl = memchr(rx, '\n', rx_len)) != NULL) {
          size_t l = (size_t)(nl - rx);
          handle(rx, l);
          memmove(rx, nl + 1, rx_len - l - 1);
          rx_len -= l + 1;
        }
        if (rx_len >= sizeof rx - 1) {
          drop();
          break;
        }
      } while (connected && htls_pending(tls));
    }
  }
}
