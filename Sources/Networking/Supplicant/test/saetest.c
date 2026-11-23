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

/* saetest: c.p256 and c.sae.  The vectors:
 *   RFC 9380 J.1.1 (P256_XMD:SHA-256_SSWU_RO_, msg ""): map_to_curve of
 *     u[0] and u[1] gives Q0 and Q1, and P = Q0 + Q1
 *   IEEE 802.11-2020's SAE hash-to-element vector: SSID "byteme", password
 *     "mekmitasdigoat", identifier "psk4internet" gives this PT
 *   the rest (hunting-and-pecking's PWE, PT without an identifier, both
 *     methods' commits, KCK, PMK and confirm with fixed rand and mask) from
 *     an independent Python implementation (integers, hmac, hashlib; made
 *     23/11/2026), which itself reproduces the two published vectors
 * and an SAE exchange between two of our peers with random rand and mask. */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "p256.h"
#include "sae.h"

static unsigned checks, failed;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAILED: %s\n", what);
  }
}

static void num(p256_num_t *r, const char *h)
{
  uint8_t b[32];
  for (unsigned i = 0; i < 32; i++) {
    unsigned v;
    sscanf(h + 2 * i, "%2x", &v);
    b[i] = (uint8_t)v;
  }
  p256_from_bytes(r, b);
}

static bool is(const p256_num_t *a, const char *h)
{
  p256_num_t b;
  num(&b, h);
  return p256_cmp(a, &b) == 0;
}

static bool bytes_are(const uint8_t *a, const char *h)
{
  for (size_t i = 0; h[2 * i] != 0; i++) {
    unsigned v;
    sscanf(h + 2 * i, "%2x", &v);
    if (a[i] != (uint8_t)v)
      return false;
  }
  return true;
}

static void test_curve(void)
{
  p256_point_t g, two, sum, q0, q1, p;
  p256_num_t   k, u;

  p256_generator(&g);
  check(p256_on_curve(&g), "the generator is on the curve");
  num(&k, "0000000000000000000000000000000000000000000000000000000000000002");
  p256_mul(&two, &k, &g);
  p256_add(&sum, &g, &g);
  check(p256_cmp(&two.x, &sum.x) == 0 && p256_cmp(&two.y, &sum.y) == 0, "2G by multiplying and by adding agree");
  check(is(&two.x, "7cf27b188d034f7e8a52380304b51ac3c08969e277f21b35a60b48fc47669978"),
        "2G's x (SEC 2 / NIST's known multiple)");
  num(&k, "ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632550");   /* n - 1 */
  p256_mul(&p, &k, &g);
  check(!p.infinity && p256_cmp(&p.x, &g.x) == 0 && p256_cmp(&p.y, &g.y) != 0, "(n - 1) G is -G");
  p256_add(&sum, &p, &g);
  check(sum.infinity, "and adding G to it gives the point at infinity");
  num(&u, "ad5342c66a6dd0ff080df1da0ea1c04b96e0330dd89406465eeba11582515009");
  p256_sswu(&q0, &u);
  check(is(&q0.x, "ab640a12220d3ff283510ff3f4b1953d09fad35795140b1c5d64f313967934d5") &&
        is(&q0.y, "dccb558863804a881d4fff3455716c836cef230e5209594ddd33d85c565b19b1"),
        "SSWU of u[0] is RFC 9380 J.1.1's Q0");
  num(&u, "8c0f1d43204bd6f6ea70ae8013070a1518b43873bcd850aafa0a9e220e2eea5a");
  p256_sswu(&q1, &u);
  check(is(&q1.x, "51cce63c50d972a6e51c61334f0f4875c9ac1cd2d3238412f84e31da7d980ef5") &&
        is(&q1.y, "b45d1a36d00ad90e5ec7840a60a4de411917fbe7c82c3949a6e699e5a1b66aac"),
        "SSWU of u[1] is RFC 9380 J.1.1's Q1");
  p256_add(&p, &q0, &q1);
  check(is(&p.x, "2c15230b26dbc6fc9a37051158c95b79656e17a1a920b11394ca91c44247d3e4") &&
        is(&p.y, "8a7a74985cc5c776cdfe4b1f19884970453912e9d31528c060be9ab5c43e8415"),
        "Q0 + Q1 is RFC 9380 J.1.1's P");
}

static const uint8_t A[6] = { 0x82, 0x7b, 0x91, 0x9d, 0xd4, 0xb9 };
static const uint8_t B[6] = { 0x1e, 0xec, 0x49, 0xea, 0x64, 0x88 };

static void exchange(bool h2e)
{
  sae_t        a, b;
  p256_point_t pt;
  p256_num_t   ra, ma, rb, mb;
  uint8_t      ca[SAE_COMMIT_LEN], cb[SAE_COMMIT_LEN], fa[SAE_CONFIRM_LEN], fb[SAE_CONFIRM_LEN];
  const char  *name = h2e ? "hash-to-element" : "hunting-and-pecking";
  char         what[120];

  if (h2e) {
    sae_derive_pt((const uint8_t *)"byteme", 6, "mekmitasdigoat", NULL, &pt);
    check(is(&pt.x, "321dedbbc436049a49ab2b300bc48aa2abbce9fcb90c453711844e890c177d89") &&
          is(&pt.y, "433854722e9f9cd4f84f56cd7d0e9ad5f77766a832c77a7b91f496f36f2483b3"),
          "PT for \"byteme\", \"mekmitasdigoat\" agrees with Python's");
    sae_set_pt(&a, A, B, &pt);
    sae_set_pt(&b, B, A, &pt);
    check(is(&a.pwe.x, "3d3c852a8ce98e5e4a893992d9e604a21853e7f117d14103f0229bd6f36653bf") &&
          is(&a.pwe.y, "a8d0cddb5153b985397391a45f9285862049041352cf5a36ba59580a4793173c"),
          "hash-to-element PWE agrees with Python's");
  } else {
    check(sae_set_password(&a, A, B, "mekmitasdigoat", NULL), "hunting-and-pecking finds a PWE");
    check(sae_set_password(&b, B, A, "mekmitasdigoat", NULL), "and the peer finds one too");
    check(is(&a.pwe.x, "69fdf86f627405902901384ca7ac713dcc6e89b3f5707d5980a3d6af7ee4c925") &&
          is(&a.pwe.y, "db41b30c5b8cf9d292959e1dd6a63d79669ee28d1b3281d4a6ad015cfb5c4a4f"),
          "hunting-and-pecking PWE agrees with Python's");
  }
  check(p256_cmp(&a.pwe.x, &b.pwe.x) == 0 && p256_cmp(&a.pwe.y, &b.pwe.y) == 0,
        "both peers have the same PWE");
  num(&ra, "000000000000000000000000000000000000000000000000ab54a98ceb1f3e05");
  num(&ma, "0000000000000000000000000000000000000009999999999999999999999999");
  num(&rb, "0000000000000000000000000000000002222222222222222222222222222222");
  num(&mb, "0000000000000000000000000000000000000000000000005555555555555555");
  check(sae_commit_with(&a, &ra, &ma, ca) && sae_commit_with(&b, &rb, &mb, cb), "both commit");
  check(ca[0] == 19 && ca[1] == 0, "a commit starts with group 19");
  check(bytes_are(ca + 2, "00000000000000000000000000000000000000099999999a44ee432684b8d79e"),
        "A's scalar agrees with Python's");
  if (h2e)
    check(bytes_are(ca + 34, "5d66ab25b590d4b56687b4bb6b5df0f7c9f2103d2b05ff800055d19d888badb4"
                             "3351556b58c02cd113d26e97454894cde6268c558c8455a23b6a007182bf70ec"),
          "A's element agrees with Python's (hash-to-element)");
  else
    check(bytes_are(ca + 34, "6ef9731f1d7b07d693a618e9d1ff01ff88d985bf653a5b5684b925e6ec95016f"
                             "47aaf17e42594f694fecea9ede3d0f83367024388352ec903cbc3766bb803c24"),
          "A's element agrees with Python's (hunting-and-pecking)");
  check(sae_process_commit(&a, cb, sizeof cb) == SAE_STATUS_SUCCESS &&
        sae_process_commit(&b, ca, sizeof ca) == SAE_STATUS_SUCCESS, "each takes the other's commit");
  check(memcmp(a.pmk, b.pmk, 32) == 0 && memcmp(a.kck, b.kck, 32) == 0, "both have the same KCK and PMK");
  if (h2e)
    check(bytes_are(a.kck, "32705fcae0233a1f4856b37c8e70cddf3c356e295261c0ae1d2d5236a5cfdfa1") &&
          bytes_are(a.pmk, "286c8ebac54e5087a65c0f252b33c4ebf532af70a2f360b49575a7826bfba269"),
          "KCK and PMK agree with Python's (hash-to-element)");
  else
    check(bytes_are(a.kck, "f4e012efbdb44c902224769f2c20d33fc1932216f7b5308ff68c5009f6a783b7") &&
          bytes_are(a.pmk, "117ef7686986d38db4fd17ee688bcfee6c490f749b8521b2556160fac1464e2f"),
          "KCK and PMK agree with Python's (hunting-and-pecking)");
  check(sae_confirm(&a, fa) && sae_confirm(&b, fb), "both confirm");
  check(fa[0] == 1 && fa[1] == 0, "send-confirm starts at 1");
  check(bytes_are(fa + 2, h2e ? "eaee9e700e5b1358d5fa5791811fd1ca8311132492b8d870aa6afb0e7522d04e"
                              : "badf9a187a683f9cdf0c12546932c3a81bda9fe94ab4de2f5a3923a7c512ff92"),
        "A's confirm agrees with Python's");
  snprintf(what, sizeof what, "%s: each accepts the other's confirm", name);
  check(sae_check_confirm(&a, fb, sizeof fb) && sae_check_confirm(&b, fa, sizeof fa), what);
  fb[10] ^= 1;
  check(!sae_check_confirm(&a, fb, sizeof fb), "a confirm one bit wrong is refused");
  /* A reflection, a bad element and a bad group are refused. */
  {
    sae_t c = a;
    check(sae_process_commit(&c, ca, sizeof ca) == SAE_STATUS_FAILURE, "our own commit reflected is refused");
    cb[40] ^= 1;
    check(sae_process_commit(&c, cb, sizeof cb) == SAE_STATUS_FAILURE, "an element off the curve is refused");
    cb[40] ^= 1;
    cb[0] = 20;
    check(sae_process_commit(&c, cb, sizeof cb) == SAE_STATUS_UNSUPPORTED_GROUP, "group 20 is refused as unsupported");
  }
}

static bool rnd(void *ctx, uint8_t *out, size_t n)
{
  (void)ctx;
  for (size_t i = 0; i < n; i++)
    out[i] = (uint8_t)rand();
  return true;
}

static void random_exchange(void)
{
  for (unsigned round = 0; round < 3; round++) {
    sae_t        a, b, w;
    uint8_t      ca[SAE_COMMIT_LEN], cb[SAE_COMMIT_LEN], fa[SAE_CONFIRM_LEN], fb[SAE_CONFIRM_LEN];
    p256_point_t pt;
    sae_derive_pt((const uint8_t *)"Home", 4, "correct horse battery", round == 2 ? "id" : NULL, &pt);
    sae_set_pt(&a, A, B, &pt);
    sae_set_pt(&b, B, A, &pt);
    check(sae_commit(&a, rnd, NULL, ca) && sae_commit(&b, rnd, NULL, cb) &&
          sae_process_commit(&a, cb, sizeof cb) == 0 && sae_process_commit(&b, ca, sizeof ca) == 0 &&
          sae_confirm(&a, fa) && sae_confirm(&b, fb) && sae_check_confirm(&a, fb, sizeof fb) &&
          sae_check_confirm(&b, fa, sizeof fa) && memcmp(a.pmk, b.pmk, 32) == 0,
          "an exchange with random rand and mask agrees on the PMK");
    /* A peer with the wrong password: the confirms do not match. */
    sae_derive_pt((const uint8_t *)"Home", 4, "wrong horse battery", NULL, &pt);
    sae_set_pt(&w, B, A, &pt);
    sae_set_pt(&a, A, B, &pt);
    sae_derive_pt((const uint8_t *)"Home", 4, "correct horse battery", NULL, &pt);
    sae_set_pt(&a, A, B, &pt);
    check(sae_commit(&a, rnd, NULL, ca) && sae_commit(&w, rnd, NULL, cb) &&
          sae_process_commit(&a, cb, sizeof cb) == 0 && sae_process_commit(&w, ca, sizeof ca) == 0 &&
          sae_confirm(&w, fb) && !sae_check_confirm(&a, fb, sizeof fb),
          "a peer with the wrong password: its confirm is refused");
  }
}

int main(void)
{
  p256_point_t pt;
  test_curve();
  sae_derive_pt((const uint8_t *)"byteme", 6, "mekmitasdigoat", "psk4internet", &pt);
  check(is(&pt.x, "b6e38c98750c684b5d17c3d8c9a4100b39931279187ca6cced5f37ef46ddfa97") &&
        is(&pt.y, "5687e972e50f73e3898861e7edad21bea7d5f622df88243bb804920ae8e647fa"),
        "PT is the IEEE 802.11 SAE hash-to-element vector (\"byteme\", \"psk4internet\")");
  exchange(false);
  exchange(true);
  random_exchange();
  printf("saetest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
