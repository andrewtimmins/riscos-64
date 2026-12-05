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

/* hosttls.c: what AcornSSL gives the module (its SO_ACORNSSL_PEERCHECK
 * any-certificate mode, a client certificate, the peer's public key, a
 * certificate made for a name), done on this computer with mbedTLS
 * directly, so the host peer (peer.c) can stand in for the module
 * against a real phone or an emulator. */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/error.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/pk.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/x509_csr.h"
#include "psa/crypto.h"

#include "hosttls.h"

static mbedtls_entropy_context  entropy;
static mbedtls_ctr_drbg_context drbg;
static mbedtls_x509_crt         my_cert;
static mbedtls_pk_context       my_key;
static uint8_t                  my_spki[600];
static size_t                   my_spki_len;
static bool                     ready;

struct htls {
  int                 fd;
  mbedtls_ssl_context ssl;
  mbedtls_ssl_config  conf;
};

static int any_cert(void *ctx, mbedtls_x509_crt *crt, int depth, uint32_t *flags)
{
  (void)ctx;
  (void)crt;
  (void)depth;
  *flags = 0;                       /* pinned by the caller, after the handshake */
  return 0;
}

static int send_cb(void *ctx, const unsigned char *buf, size_t len)
{
  int     fd = *(int *)ctx;
  ssize_t n = send(fd, buf, len, MSG_NOSIGNAL);

  if (n < 0)
    return errno == EAGAIN ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_NET_SEND_FAILED;
  return (int)n;
}

static int recv_cb(void *ctx, unsigned char *buf, size_t len)
{
  int     fd = *(int *)ctx;
  ssize_t n = recv(fd, buf, len, 0);

  if (n < 0)
    return errno == EAGAIN ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_NET_RECV_FAILED;
  return (int)n;
}

/* Our certificate: made once for the id (P-256, CN = the id, signed by
 * itself, ten years), kept in dir as cert.pem and key.pem. */
bool htls_setup(const char *dir, const char *id)
{
  char cert_path[512], key_path[512];
  int  r;

  if (ready)
    return true;
  psa_crypto_init();
  mbedtls_entropy_init(&entropy);
  mbedtls_ctr_drbg_init(&drbg);
  if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, (const unsigned char *)"pl", 2) != 0)
    return false;
  snprintf(cert_path, sizeof cert_path, "%s/cert.pem", dir);
  snprintf(key_path, sizeof key_path, "%s/key.pem", dir);
  mbedtls_x509_crt_init(&my_cert);
  mbedtls_pk_init(&my_key);
  if (mbedtls_x509_crt_parse_file(&my_cert, cert_path) != 0 ||
      mbedtls_pk_parse_keyfile(&my_key, key_path, NULL, mbedtls_ctr_drbg_random, &drbg) != 0) {
    mbedtls_x509write_cert crt;
    mbedtls_mpi            serial;
    unsigned char          buf[4096];
    char                   subject[128];
    FILE                  *f;

    mbedtls_x509_crt_free(&my_cert);
    mbedtls_x509_crt_init(&my_cert);
    mbedtls_pk_free(&my_key);
    mbedtls_pk_init(&my_key);
    if (mbedtls_pk_setup(&my_key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) != 0 ||
        mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(my_key), mbedtls_ctr_drbg_random,
                            &drbg) != 0)
      return false;
    mbedtls_x509write_crt_init(&crt);
    mbedtls_mpi_init(&serial);
    mbedtls_mpi_lset(&serial, 1);
    snprintf(subject, sizeof subject, "CN=%s,O=RiscOS-64,OU=PhoneLink", id);
    mbedtls_x509write_crt_set_subject_key(&crt, &my_key);
    mbedtls_x509write_crt_set_issuer_key(&crt, &my_key);
    mbedtls_x509write_crt_set_subject_name(&crt, subject);
    mbedtls_x509write_crt_set_issuer_name(&crt, subject);
    mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
    mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_serial(&crt, &serial);
    mbedtls_x509write_crt_set_validity(&crt, "20250101000000", "20351231235959");
    r = mbedtls_x509write_crt_pem(&crt, buf, sizeof buf, mbedtls_ctr_drbg_random, &drbg);
    mbedtls_x509write_crt_free(&crt);
    mbedtls_mpi_free(&serial);
    if (r != 0 || (f = fopen(cert_path, "w")) == NULL)
      return false;
    fputs((char *)buf, f);
    fclose(f);
    if (mbedtls_pk_write_key_pem(&my_key, buf, sizeof buf) != 0 || (f = fopen(key_path, "w")) == NULL)
      return false;
    fputs((char *)buf, f);
    fclose(f);
    if (mbedtls_x509_crt_parse_file(&my_cert, cert_path) != 0)
      return false;
  }
  r = mbedtls_pk_write_pubkey_der(&my_cert.pk, my_spki, sizeof my_spki);
  if (r <= 0)
    return false;
  memmove(my_spki, my_spki + sizeof my_spki - r, (size_t)r);
  my_spki_len = (size_t)r;
  ready = true;
  return true;
}

const uint8_t *htls_my_key(size_t *len)
{
  *len = my_spki_len;
  return my_spki;
}

htls_t *htls_start(int fd, bool server)
{
  htls_t *t = calloc(1, sizeof *t);
  int     r;

  if (t == NULL)
    return NULL;
  t->fd = fd;
  mbedtls_ssl_init(&t->ssl);
  mbedtls_ssl_config_init(&t->conf);
  if (mbedtls_ssl_config_defaults(&t->conf, server ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT,
                                  MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0)
    goto bad;
  mbedtls_ssl_conf_rng(&t->conf, mbedtls_ctr_drbg_random, &drbg);
  mbedtls_ssl_conf_authmode(&t->conf, MBEDTLS_SSL_VERIFY_OPTIONAL);
  mbedtls_ssl_conf_verify(&t->conf, any_cert, NULL);
  /* No CA names in the certificate request: a phone's TLS stack offers
   * its certificate only for an issuer named there, and its own is
   * signed by itself, so any list leaves it sending none. */
  mbedtls_ssl_conf_cert_req_ca_list(&t->conf, MBEDTLS_SSL_CERT_REQ_CA_LIST_DISABLED);
  if (mbedtls_ssl_conf_own_cert(&t->conf, &my_cert, &my_key) != 0)
    goto bad;
  if (mbedtls_ssl_setup(&t->ssl, &t->conf) != 0)
    goto bad;
  mbedtls_ssl_set_bio(&t->ssl, &t->fd, send_cb, recv_cb, NULL);
  while ((r = mbedtls_ssl_handshake(&t->ssl)) != 0) {
    if (r != MBEDTLS_ERR_SSL_WANT_READ && r != MBEDTLS_ERR_SSL_WANT_WRITE) {
      char e[160];
      mbedtls_strerror(r, e, sizeof e);
      fprintf(stderr, "TLS handshake (%s): -0x%04x %s\n", server ? "server" : "client", -r, e);
      goto bad;
    }
  }
  return t;
bad:
  mbedtls_ssl_free(&t->ssl);
  mbedtls_ssl_config_free(&t->conf);
  free(t);
  return NULL;
}

size_t htls_peer_key(htls_t *t, uint8_t *out, size_t size)
{
  const mbedtls_x509_crt *c = mbedtls_ssl_get_peer_cert(&t->ssl);
  int                     r;

  if (c == NULL)
    return 0;
  r = mbedtls_pk_write_pubkey_der((mbedtls_pk_context *)&c->pk, out, size);
  if (r <= 0)
    return 0;
  memmove(out, out + size - r, (size_t)r);
  return (size_t)r;
}

size_t htls_peer_cert(htls_t *t, uint8_t *out, size_t size)
{
  const mbedtls_x509_crt *c = mbedtls_ssl_get_peer_cert(&t->ssl);

  if (c == NULL || c->raw.len > size)
    return 0;
  memcpy(out, c->raw.p, c->raw.len);
  return c->raw.len;
}

const char *htls_version(htls_t *t)
{
  return mbedtls_ssl_get_version(&t->ssl);
}

long htls_read(htls_t *t, void *buf, size_t len)
{
  int r;

  do
    r = mbedtls_ssl_read(&t->ssl, buf, len);
  while (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE ||
         r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET);
  if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)
    return 0;
  return r;
}

bool htls_pending(htls_t *t)
{
  return mbedtls_ssl_get_bytes_avail(&t->ssl) > 0;
}

bool htls_write(htls_t *t, const void *buf, size_t len)
{
  const unsigned char *p = buf;

  while (len > 0) {
    int r = mbedtls_ssl_write(&t->ssl, p, len);
    if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE)
      continue;
    if (r <= 0)
      return false;
    p += r;
    len -= (size_t)r;
  }
  return true;
}

void htls_close(htls_t *t)
{
  if (t == NULL)
    return;
  mbedtls_ssl_close_notify(&t->ssl);
  mbedtls_ssl_free(&t->ssl);
  mbedtls_ssl_config_free(&t->conf);
  close(t->fd);
  free(t);
}

int htls_fd(htls_t *t)
{
  return t->fd;
}
