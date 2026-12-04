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

/* eaptest: our EAP peer (c.eap, c.eaptls, c.mschapv2) against a RADIUS
 * server that is not ours (FreeRADIUS 3.2, test/radius: run-radius), the
 * way an access point carries EAP to one: each EAP packet of ours in an
 * Access-Request (RFC 2865 4.1, RFC 3579 3.1: EAP-Message, State,
 * Message-Authenticator), each Access-Challenge's EAP-Message back to the
 * peer.  On Access-Accept the server's keys for the access point,
 * MS-MPPE-Recv-Key and MS-MPPE-Send-Key (RFC 2548 2.4.2, 2.4.3,
 * decrypted with the shared secret), must be the two halves of the MSK
 * our side made (RFC 5216 2.3): that is the check that both sides derived
 * the same PMK.
 *
 *   eaptest <port> <secret> <pki dir>     the cases below, each a line
 *
 * The PKI directory holds ca.pem, other-ca.pem, client.pem and client.key
 * (test/radius/mkpki makes them). */

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "eap.h"
#include "ntlm.h"

static int         sock;
static const char *secret;
static uint8_t     radius_id;
static uint8_t     req_auth[16];
static uint8_t     state[256];
static size_t      state_len;
static uint8_t     pending[1600];          /* the peer's last EAP packet */
static size_t      pending_len;
static bool        verbose;
static int         fails;

static bool host_random(void *ctx, uint8_t *out, size_t n)
{
  int fd = open("/dev/urandom", O_RDONLY);
  (void)ctx;
  if (fd < 0 || read(fd, out, n) != (ssize_t)n)
    return false;
  close(fd);
  return true;
}

static int peer_send(void *ctx, const uint8_t *pkt, size_t len)
{
  (void)ctx;
  if (len > sizeof pending)
    return -1;
  memcpy(pending, pkt, len);
  pending_len = len;
  return 0;
}

static void peer_log(void *ctx, const char *line)
{
  (void)ctx;
  if (verbose)
    printf("      %s\n", line);
}

static size_t attr(uint8_t *p, unsigned type, const void *v, size_t n)
{
  p[0] = (uint8_t)type;
  p[1] = (uint8_t)(n + 2);
  memcpy(p + 2, v, n);
  return n + 2;
}

/* One round: the pending EAP packet to the server; the reply's code, and
 * its EAP-Message (joined) in eap, its keys if Accept. */
static int round_trip(const char *user, uint8_t *eap, size_t *eap_len, uint8_t recv_key[32],
                      uint8_t send_key[32], bool *have_keys)
{
  uint8_t pkt[4096], rep[4096], mac[16], zero[16];
  size_t  n = 20, ma;
  ssize_t got;

  host_random(NULL, req_auth, 16);
  pkt[0] = 1;                                      /* Access-Request */
  pkt[1] = ++radius_id;
  memcpy(pkt + 4, req_auth, 16);
  n += attr(pkt + n, 1, user, strlen(user));       /* User-Name */
  n += attr(pkt + n, 32, "tnet2-eaptest", 13);     /* NAS-Identifier */
  n += attr(pkt + n, 12, "\x00\x00\x05\x78", 4);   /* Framed-MTU 1400 */
  n += attr(pkt + n, 30, "02-00-00-00-00-01:eduroam-test", 30);   /* Called-Station-Id */
  n += attr(pkt + n, 31, "02-00-00-00-00-02", 17); /* Calling-Station-Id */
  for (size_t at = 0; at < pending_len; at += 253) {
    size_t c = pending_len - at > 253 ? 253 : pending_len - at;
    n += attr(pkt + n, 79, pending + at, c);       /* EAP-Message */
  }
  if (state_len != 0)
    n += attr(pkt + n, 24, state, state_len);      /* State */
  memset(zero, 0, 16);
  ma = n;
  n += attr(pkt + n, 80, zero, 16);                /* Message-Authenticator */
  pkt[2] = (uint8_t)(n >> 8);
  pkt[3] = (uint8_t)n;
  ntlm_hmac_md5(secret, strlen(secret), pkt, n, mac);
  memcpy(pkt + ma + 2, mac, 16);
  if (send(sock, pkt, n, 0) != (ssize_t)n)
    return -1;
  if ((got = recv(sock, rep, sizeof rep, 0)) < 20 || rep[1] != radius_id)
    return -1;

  /* The Response Authenticator (RFC 2865 3): MD5(Code+ID+Length+
   * RequestAuth+Attributes+Secret). */
  {
    ntlm_md5_t m;
    uint8_t    want[16];
    ntlm_md5_init(&m);
    ntlm_md5_add(&m, rep, 4);
    ntlm_md5_add(&m, req_auth, 16);
    ntlm_md5_add(&m, rep + 20, (size_t)got - 20);
    ntlm_md5_add(&m, secret, strlen(secret));
    ntlm_md5_end(&m, want);
    if (memcmp(want, rep + 4, 16) != 0) {
      printf("      the server's Response Authenticator does not check\n");
      return -1;
    }
  }
  *eap_len = 0;
  state_len = 0;
  *have_keys = false;
  for (size_t at = 20; at + 2 <= (size_t)got && rep[at + 1] >= 2;) {
    unsigned t = rep[at], l = rep[at + 1];
    if (at + l > (size_t)got)
      break;
    if (t == 79) {
      memcpy(eap + *eap_len, rep + at + 2, l - 2);
      *eap_len += l - 2;
    } else if (t == 24 && l - 2 <= sizeof state) {
      memcpy(state, rep + at + 2, l - 2);
      state_len = l - 2;
    } else if (t == 26 && l >= 2 + 6 + 2 + 2 && rep[at + 2] == 0 && rep[at + 3] == 0 &&
               rep[at + 4] == 0x01 && rep[at + 5] == 0x37 &&
               (rep[at + 6] == 16 || rep[at + 6] == 17)) {
      /* Vendor-Specific, Microsoft (311): MS-MPPE-Send-Key 16, -Recv-Key 17.
       * RFC 2548 2.4.2: Salt (2 bytes), then String: b(1) = MD5(S + R +
       * A), c(i) = p(i) xor b(i), b(i) = MD5(S + c(i-1)); the plain text
       * is the key's length, the key and padding. */
      const uint8_t *v = rep + at + 8;               /* vendor type, length, then salt */
      size_t         vl = (size_t)rep[at + 7] - 2, slen = vl - 2;
      uint8_t        plain[256], b[16];
      const uint8_t *c = v + 2;
      ntlm_md5_t     m;
      for (size_t i = 0; i < slen; i += 16) {
        ntlm_md5_init(&m);
        ntlm_md5_add(&m, secret, strlen(secret));
        if (i == 0) {
          ntlm_md5_add(&m, req_auth, 16);
          ntlm_md5_add(&m, v, 2);
        } else {
          ntlm_md5_add(&m, c + i - 16, 16);
        }
        ntlm_md5_end(&m, b);
        for (size_t j = 0; j < 16 && i + j < slen; j++)
          plain[i + j] = c[i + j] ^ b[j];
      }
      if (plain[0] == 32) {
        memcpy(rep[at + 6] == 17 ? recv_key : send_key, plain + 1, 32);
        if (rep[at + 6] == 16)
          *have_keys = true;
      }
    }
    at += l;
  }
  return rep[0];
}

typedef struct {
  const char *name;
  unsigned    method, inner;
  const char *identity, *anonymous, *password, *domain, *ca;
  bool        use_hash, client_cert;
  bool        should_work;
  const char *why_has;              /* a failure's reason should hold this */
} test_t;

static uint8_t *load(const char *dir, const char *name, size_t *len)
{
  char     path[512];
  FILE    *f;
  uint8_t *b;
  long     n;
  snprintf(path, sizeof path, "%s/%s", dir, name);
  if ((f = fopen(path, "rb")) == NULL)
    return NULL;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  rewind(f);
  b = malloc((size_t)n + 1);
  if (fread(b, 1, (size_t)n, f) != (size_t)n) {
    fclose(f);
    free(b);
    return NULL;
  }
  fclose(f);
  b[n] = 0;
  *len = (size_t)n + 1;                       /* PEM: the NUL counted, as mbedTLS wants */
  return b;
}

static void run(const test_t *t, const char *pki)
{
  eap_config_t cfg;
  eap_io_t     io = { NULL, peer_send, peer_log, host_random };
  eap_peer_t  *p;
  char         why[160];
  uint8_t      eap[4096], recv_key[32], send_key[32];
  size_t       eap_len;
  bool         have_keys = false;
  int          code = 0, st = EAP_GOING, rounds = 0;
  uint8_t     *ca = NULL, *cert = NULL, *key = NULL;
  const char  *outer = t->anonymous != NULL ? t->anonymous : t->identity;

  memset(&cfg, 0, sizeof cfg);
  cfg.method = t->method;
  cfg.inner = t->inner;
  snprintf(cfg.identity, sizeof cfg.identity, "%s", t->identity);
  if (t->anonymous != NULL)
    snprintf(cfg.anonymous, sizeof cfg.anonymous, "%s", t->anonymous);
  if (t->use_hash) {
    ntlm_nt_hash(t->password, cfg.nt_hash);
    cfg.have_nt_hash = true;
  } else if (t->password != NULL) {
    snprintf(cfg.password, sizeof cfg.password, "%s", t->password);
  }
  if (t->domain != NULL)
    snprintf(cfg.domain, sizeof cfg.domain, "%s", t->domain);
  if (t->ca != NULL)
    cfg.ca = ca = load(pki, t->ca, &cfg.ca_len);
  if (t->client_cert) {
    cfg.cert = cert = load(pki, "client.pem", &cfg.cert_len);
    cfg.key = key = load(pki, "client.key", &cfg.key_len);
  }
  p = eap_new(&cfg, &io, why, sizeof why);
  free(ca);
  free(cert);
  free(key);
  if (p == NULL) {
    printf("FAIL  %s: eap_new: %s\n", t->name, why);
    fails++;
    return;
  }
  /* The access point starts with EAP-Request/Identity (RFC 3748 5.1);
   * here, as hostapd does with RADIUS, the peer's Identity response goes
   * first, so the request is made locally. */
  state_len = 0;
  {
    static const uint8_t ident_req[5] = { EAP_CODE_REQUEST, 1, 0, 5, EAP_TYPE_IDENTITY };
    st = eap_receive(p, ident_req, sizeof ident_req);
  }
  while (st == EAP_GOING && rounds++ < 60) {
    code = round_trip(outer, eap, &eap_len, recv_key, send_key, &have_keys);
    if (code < 0) {
      printf("FAIL  %s: no answer from the RADIUS server\n", t->name);
      fails++;
      eap_free(p);
      return;
    }
    if (eap_len != 0)
      st = eap_receive(p, eap, eap_len);
    if (code == 2 || code == 3)               /* Accept or Reject: the end */
      break;
  }
  if (t->should_work) {
    const uint8_t *msk = eap_msk(p);
    if (code == 2 && st == EAP_SUCCEEDED && msk != NULL && have_keys &&
        memcmp(msk, recv_key, 32) == 0 && memcmp(msk + 32, send_key, 32) == 0) {
      printf("ok    %s: accepted, MSK = the server's MS-MPPE-Recv-Key || Send-Key (%u rounds)\n",
             t->name, rounds);
    } else {
      printf("FAIL  %s: RADIUS code %d, EAP state %d, keys %s, why \"%s\"\n", t->name, code, st,
             !have_keys ? "none" : msk != NULL && memcmp(msk, recv_key, 32) == 0 ? "match" :
             "DIFFER", eap_why(p));
      fails++;
    }
  } else {
    if (st == EAP_FAILED && (t->why_has == NULL || strstr(eap_why(p), t->why_has) != NULL)) {
      printf("ok    %s: refused: %s\n", t->name, eap_why(p));
    } else {
      printf("FAIL  %s: RADIUS code %d, EAP state %d, why \"%s\" (wanted a refusal: %s)\n",
             t->name, code, st, eap_why(p), t->why_has != NULL ? t->why_has : "any");
      fails++;
    }
  }
  eap_free(p);
}

int main(int argc, char *argv[])
{
  struct sockaddr_in a;
  struct timeval     tv = { 5, 0 };
  static const test_t tests[] = {
    { "PEAP/MSCHAPv2", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice", NULL, "correct horse",
      "uni.example.ac.uk", "ca.pem", false, false, true, NULL },
    { "PEAP/MSCHAPv2, anonymous outer identity", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice",
      "anonymous@uni.example.ac.uk", "correct horse", "uni.example.ac.uk", "ca.pem", false, false,
      true, NULL },
    { "PEAP/MSCHAPv2 from the remembered NT hash", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice",
      NULL, "correct horse", "radius.uni.example.ac.uk", "ca.pem", true, false, true, NULL },
    { "TTLS/PAP", EAP_TYPE_TTLS, EAP_INNER_PAP, "alice", "anonymous@uni.example.ac.uk",
      "correct horse", "uni.example.ac.uk", "ca.pem", false, false, true, NULL },
    { "TTLS/MSCHAPv2", EAP_TYPE_TTLS, EAP_INNER_MSCHAPV2, "alice", "anonymous@uni.example.ac.uk",
      "correct horse", "uni.example.ac.uk", "ca.pem", false, false, true, NULL },
    { "EAP-TLS", EAP_TYPE_TLS, 0, "alice@uni.example.ac.uk", NULL, NULL, "uni.example.ac.uk",
      "ca.pem", false, true, true, NULL },
    { "PEAP/MSCHAPv2, no CA (not checked)", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice", NULL,
      "correct horse", NULL, NULL, false, false, true, NULL },
    { "PEAP/MSCHAPv2, wrong password", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice", NULL,
      "battery staple", "uni.example.ac.uk", "ca.pem", false, false, false, "password" },
    { "TTLS/PAP, wrong password", EAP_TYPE_TTLS, EAP_INNER_PAP, "alice", NULL, "battery staple",
      "uni.example.ac.uk", "ca.pem", false, false, false, "password" },
    { "TTLS/MSCHAPv2, wrong password", EAP_TYPE_TTLS, EAP_INNER_MSCHAPV2, "alice", NULL,
      "battery staple", "uni.example.ac.uk", "ca.pem", false, false, false, "password" },
    { "PEAP, a CA that did not sign the server", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice", NULL,
      "correct horse", "uni.example.ac.uk", "other-ca.pem", false, false, false, "CA" },
    { "PEAP, the wrong domain", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "alice", NULL, "correct horse",
      "example.org", "ca.pem", false, false, false, "not for example.org" },
    { "PEAP, a domain that only ends the same (ac.uk is not ...xac.uk)", EAP_TYPE_PEAP,
      EAP_INNER_MSCHAPV2, "alice", NULL, "correct horse", "example.ac.uk.evil", "ca.pem", false,
      false, false, "not for" },
    { "PEAP, an unknown user", EAP_TYPE_PEAP, EAP_INNER_MSCHAPV2, "mallory", NULL, "x",
      "uni.example.ac.uk", "ca.pem", false, false, false, NULL },
  };

  if (argc < 4) {
    fprintf(stderr, "Syntax: eaptest <port> <secret> <pki dir> [-v]\n");
    return 2;
  }
  verbose = argc > 4 && strcmp(argv[4], "-v") == 0;
  secret = argv[2];
  sock = socket(AF_INET, SOCK_DGRAM, 0);
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_port = htons((uint16_t)atoi(argv[1]));
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (sock < 0 || connect(sock, (struct sockaddr *)&a, sizeof a) != 0)
    return 2;
  setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  for (unsigned i = 0; i < sizeof tests / sizeof tests[0]; i++)
    run(&tests[i], argv[3]);
  printf("%s: %d failure%s\n", fails ? "FAILED" : "passed", fails, fails == 1 ? "" : "s");
  return fails != 0;
}
