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

/* supptest: c.wpacrypto against the vectors of its standards, and
 * c.supplicant against a fake access point that runs the 4-way and group
 * key handshakes (IEEE 802.11-2020 12.7.6, 12.7.7) for AKMs 2 and 8.  The
 * PTKs are checked against Python's hmac and hashlib (made 23/11/2026),
 * an implementation independent of ours. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sae.h"
#include "supplicant.h"
#include "wpacrypto.h"

static unsigned checks, failed;
static bool     verbose;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAILED: %s\n", what);
  } else if (verbose) {
    printf("ok: %s\n", what);
  }
}

static size_t hex(const char *s, uint8_t *out)
{
  size_t n = 0;
  while (s[0] && s[1]) {
    unsigned v;
    sscanf(s, "%2x", &v);
    out[n++] = (uint8_t)v;
    s += 2;
  }
  return n;
}

static bool same_hex(const uint8_t *got, const char *want)
{
  uint8_t w[256];
  size_t  n = hex(want, w);
  return memcmp(got, w, n) == 0;
}

/* --- the primitives ------------------------------------------------------------ */

static void test_crypto(void)
{
  uint8_t out[128], k[64], m[64], w[64];
  size_t  n;

  {
    wpa_sha1_t s;
    wpa_sha1_init(&s);
    wpa_sha1_add(&s, "abc", 3);
    wpa_sha1_end(&s, out);
    check(same_hex(out, "a9993e364706816aba3e25717850c26c9cd0d89d"), "SHA-1 \"abc\" (FIPS 180-4 example)");
  }
  wpa_sha256("abc", 3, out);
  check(same_hex(out, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
        "SHA-256 \"abc\" (FIPS 180-4 example)");
  wpa_sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, out);
  check(same_hex(out, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"),
        "SHA-256 of the two-block message");
  wpa_hmac_sha1((const uint8_t *)"Jefe", 4, (const uint8_t *)"what do ya want for nothing?", 28, out);
  check(same_hex(out, "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"), "HMAC-SHA1 RFC 2202 case 2");
  wpa_hmac_sha256((const uint8_t *)"Jefe", 4, (const uint8_t *)"what do ya want for nothing?", 28,
                  out);
  check(same_hex(out, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"),
        "HMAC-SHA256 RFC 4231 case 2");
  memset(k, 0xAA, 131 > 64 ? 64 : 64);
  {
    uint8_t big[131];
    memset(big, 0xAA, sizeof big);
    wpa_hmac_sha256(big, sizeof big, (const uint8_t *)"Test Using Larger Than Block-Size Key - Hash Key First", 54, out);
    check(same_hex(out, "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"),
          "HMAC-SHA256 RFC 4231 case 6 (a key longer than a block)");
  }
  {
    uint8_t ikm[22], salt[13], info[10], prk[32];
    memset(ikm, 0x0b, 22);
    for (unsigned i = 0; i < 13; i++)
      salt[i] = (uint8_t)i;
    for (unsigned i = 0; i < 10; i++)
      info[i] = (uint8_t)(0xf0 + i);
    wpa_hkdf_extract(salt, 13, ikm, 22, prk);
    check(same_hex(prk, "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5"),
          "HKDF-Extract RFC 5869 test 1");
    wpa_hkdf_expand(prk, info, 10, out, 42);
    check(same_hex(out, "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865"),
          "HKDF-Expand RFC 5869 test 1, 42 bytes");
  }
  wpa_psk_from_passphrase("password", 8, (const uint8_t *)"IEEE", 4, out);
  check(same_hex(out, "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e"),
        "PSK from passphrase, IEEE 802.11-2020 J.4.2 vector 1");
  wpa_psk_from_passphrase("ThisIsAPassword", 15, (const uint8_t *)"ThisIsASSID", 11, out);
  check(same_hex(out, "0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af"),
        "PSK from passphrase, J.4.2 vector 2");
  memset(k, 0x0b, 20);
  wpa_prf_sha1(k, 20, "prefix", (const uint8_t *)"Hi There", 8, out, 64);
  check(same_hex(out, "bcd4c650b30b9684951829e0d75f9d54b862175ed9f00606e17d8da35402ffee"
                      "75df78c3d31e0f889f012120c0862beb67753e7439ae242edb8373698356cf5a"),
        "PRF-512, IEEE 802.11-2020 J.3.2 test case 1");
  memset(k, 1, 32);
  wpa_kdf_sha256(k, 32, "label", (const uint8_t *)"context", 7, out, 48);
  check(same_hex(out, "d9408ab5dbdfb05e86d21f716b537c441d7ac2c7fddb17296eb6743d9cac32b0"
                      "734bda7cc1e16f1d40a50aa0524cd9ec"),
        "KDF-SHA256-384 (12.7.1.6.2) agrees with Python's hmac");
  hex("000102030405060708090a0b0c0d0e0f", k);
  hex("00112233445566778899aabbccddeeff", m);
  wpa_aes128_encrypt(k, m, out);
  check(same_hex(out, "69c4e0d86a7b0430d8cdb78070b4c55a"), "AES-128, FIPS 197 C.1");
  wpa_aes128_decrypt(k, out, w);
  check(memcmp(w, m, 16) == 0, "and decrypted back");
  wpa_aes_wrap(k, m, 16, w);
  check(same_hex(w, "1fa68b0a8112b447aef34bd8fb5a7b829d3e862371d2cfe5"), "AES key wrap, RFC 3394 4.1");
  check(wpa_aes_unwrap(k, w, 16, out) && memcmp(out, m, 16) == 0, "and unwrapped, check value good");
  w[3] ^= 1;
  check(!wpa_aes_unwrap(k, w, 16, out), "a wrapped key one bit wrong fails its check");
  n = hex("2b7e151628aed2a6abf7158809cf4f3c", k);
  (void)n;
  wpa_aes_cmac(k, NULL, 0, out);
  check(same_hex(out, "bb1d6929e95937287fa37d129b756746"), "AES-CMAC, RFC 4493 example 1 (empty)");
  hex("6bc1bee22e409f96e93d7e117393172a", m);
  wpa_aes_cmac(k, m, 16, out);
  check(same_hex(out, "070a16b46b4d4144f79bdd9dd04a287c"), "AES-CMAC, RFC 4493 example 2 (16 bytes)");
  hex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411", m);
  wpa_aes_cmac(k, m, 40, out);
  check(same_hex(out, "dfa66747de9ae63030ca32611497c827"), "AES-CMAC, RFC 4493 example 3 (40 bytes)");
}

/* --- a fake access point ---------------------------------------------------------- */

static const uint8_t AP[6] = { 0x02, 0, 0, 0, 0, 0x01 };
static const uint8_t STA[6] = { 0x02, 0, 0, 0, 0, 0x02 };
/* Another BSSID of the same network (the hub's other radio: above STA, so
 * the PTK's address order differs), and a station that is not the AP. */
static const uint8_t AP2[6] = { 0x02, 0, 0, 0, 0, 0x03 };
static const uint8_t FOREIGN[6] = { 0x02, 0, 0, 0, 0, 0x09 };
static const uint8_t *cur_ap = AP;                   /* whom the frames should go to */
static uint8_t SNONCE[32], ANONCE[32];

static struct {
  uint8_t  frame[512];
  size_t   len;
  unsigned sent;
  uint8_t  tk[16], gtk[32], igtk[16], rsc[6];
  uint8_t  tk_addr[6];
  unsigned gtk_index, igtk_index, gtk_cipher, keys;
  bool     done, ok;
  char     why[96];
  bool     no_random;
} out;

static int t_send(void *ctx, const uint8_t addr[6], const uint8_t *pdu, size_t len)
{
  (void)ctx;
  check(memcmp(addr, cur_ap, 6) == 0, "a frame goes to the AP");
  memcpy(out.frame, pdu, len);
  out.len = len;
  out.sent++;
  return 0;
}

static int t_key(void *ctx, supp_key_kind_t kind, unsigned index, unsigned cipher,
                 const uint8_t *key, size_t keylen, const uint8_t rsc[6], const uint8_t addr[6])
{
  (void)ctx;
  out.keys++;
  if (kind == SUPP_KEY_PAIRWISE) {
    memcpy(out.tk, key, 16);
    memcpy(out.tk_addr, addr, 6);
  } else if (kind == SUPP_KEY_GROUP) {
    memcpy(out.gtk, key, keylen);
    out.gtk_index = index;
    out.gtk_cipher = cipher;
    memcpy(out.rsc, rsc, 6);
  } else {
    memcpy(out.igtk, key, 16);
    out.igtk_index = index;
  }
  return 0;
}

static bool t_random(void *ctx, uint8_t *o, size_t n)
{
  (void)ctx;
  if (out.no_random)
    return false;
  memcpy(o, SNONCE, n);
  return true;
}

static void t_log(void *ctx, const char *line)
{
  (void)ctx;
  if (verbose)
    printf("  %s\n", line);
}

static void t_done(void *ctx, bool ok, const char *why)
{
  (void)ctx;
  out.done = true;
  out.ok = ok;
  snprintf(out.why, sizeof out.why, "%s", why);
}

static struct {
  unsigned trans, status, count;
  uint8_t  body[128];
  size_t   len;
} auth;

static int t_auth(void *ctx, const uint8_t addr[6], unsigned transaction, unsigned status,
                  const uint8_t *body, size_t len)
{
  (void)ctx;
  check(memcmp(addr, AP, 6) == 0, "an SAE frame goes to the AP");
  auth.trans = transaction;
  auth.status = status;
  memcpy(auth.body, body, len);
  auth.len = len;
  auth.count++;
  return 0;
}

static bool t_rand_any(void *ctx, uint8_t *o, size_t n)
{
  static uint32_t x = 12345;
  (void)ctx;
  for (size_t i = 0; i < n; i++) {
    x = x * 1103515245u + 12345u;
    o[i] = (uint8_t)(x >> 16);
  }
  return true;
}

static const supp_driver_t drv = { NULL, t_send, t_key, t_random, t_log, t_done, t_auth };
static const supp_driver_t drv_sae = { NULL, t_send, t_key, t_rand_any, t_log, t_done, t_auth };

/* The AP's side, built from the standard with the primitives only. */
static void ap_ptk(const uint8_t pmk[32], unsigned akm, uint8_t ptk[48])
{
  uint8_t d[76];
  bool ap_first = memcmp(cur_ap, STA, 6) < 0;
  memcpy(d, ap_first ? cur_ap : STA, 6);
  memcpy(d + 6, ap_first ? STA : cur_ap, 6);
  memcpy(d + 12, memcmp(ANONCE, SNONCE, 32) < 0 ? ANONCE : SNONCE, 32);
  memcpy(d + 44, memcmp(ANONCE, SNONCE, 32) < 0 ? SNONCE : ANONCE, 32);
  if (akm == SUPP_AKM_PSK)
    wpa_prf_sha1(pmk, 32, "Pairwise key expansion", d, 76, ptk, 48);
  else
    wpa_kdf_sha256(pmk, 32, "Pairwise key expansion", d, 76, ptk, 48);
}

static void ap_mic(const uint8_t kck[16], unsigned akm, const uint8_t *pdu, size_t len,
                   uint8_t mic[16])
{
  uint8_t c[512], h[20];
  memcpy(c, pdu, len);
  memset(c + 81, 0, 16);
  if (akm == SUPP_AKM_PSK) {
    wpa_hmac_sha1(kck, 16, c, len, h);
    memcpy(mic, h, 16);
  } else {
    wpa_aes_cmac(kck, c, len, mic);
  }
}

static size_t ap_frame(uint8_t *f, uint16_t info, unsigned akm, uint64_t replay,
                       const uint8_t *nonce, const uint8_t *data, size_t dlen,
                       const uint8_t *kck)
{
  size_t len = 99 + dlen;
  memset(f, 0, len);
  f[0] = 2;
  f[1] = 3;
  f[2] = (uint8_t)((len - 4) >> 8);
  f[3] = (uint8_t)(len - 4);
  f[4] = 2;
  info |= akm == SUPP_AKM_PSK ? 2 : 0;
  f[5] = (uint8_t)(info >> 8);
  f[6] = (uint8_t)info;
  f[8] = 16;
  for (unsigned i = 0; i < 8; i++)
    f[9 + i] = (uint8_t)(replay >> (56 - 8 * i));
  if (nonce != NULL)
    memcpy(f + 17, nonce, 32);
  f[65] = 5;                                         /* RSC 5 */
  f[97] = (uint8_t)(dlen >> 8);
  f[98] = (uint8_t)dlen;
  memcpy(f + 99, data, dlen);
  if (kck != NULL)
    ap_mic(kck, akm, f, len, f + 81);
  return len;
}

/* Key data: the AP's RSN element, a GTK KDE and an IGTK one, padded and
 * wrapped with the KEK. */
static size_t ap_keydata(const uint8_t kek[16], const uint8_t *rsne, size_t rlen,
                         const uint8_t gtk[16], unsigned gidx, bool igtk, uint8_t *wrapped)
{
  uint8_t p[160];
  size_t  n = 0;
  memcpy(p, rsne, rlen);
  n = rlen;
  p[n++] = 0xDD;
  p[n++] = 22;
  p[n++] = 0x00; p[n++] = 0x0F; p[n++] = 0xAC; p[n++] = 1;
  p[n++] = (uint8_t)gidx;
  p[n++] = 0;
  memcpy(p + n, gtk, 16);
  n += 16;
  if (igtk) {
    p[n++] = 0xDD;
    p[n++] = 28;
    p[n++] = 0x00; p[n++] = 0x0F; p[n++] = 0xAC; p[n++] = 9;
    p[n++] = 4; p[n++] = 0;
    memset(p + n, 0, 6);
    n += 6;
    memset(p + n, 0x77, 16);
    n += 16;
  }
  if (n % 8 != 0 || n < 16) {
    p[n++] = 0xDD;
    while (n % 8 != 0 || n < 16)
      p[n++] = 0;
  }
  wpa_aes_wrap(kek, p, n, wrapped);
  return n + 8;
}

static const uint8_t AP_RSNE_PSK[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC,
                                       4, 1, 0, 0x00, 0x0F, 0xAC, 2, 0x0C, 0 };
static const uint8_t AP_RSNE_SAE[] = { 48, 24, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC,
                                       4, 2, 0, 0x00, 0x0F, 0xAC, 2, 0x00, 0x0F, 0xAC, 8, 0x80,
                                       0 };

static void run(unsigned want_akm, bool wrong_pass, bool bad_rsne, const char *name)
{
  supp_t     s;
  supp_rsn_t ap;
  uint8_t    own[40], pmk[32], ap_pmk[32], ptk[48], f[512], kd[200], gtk[16];
  unsigned   akm = 0;
  size_t     own_len, len, kdl;
  const uint8_t *ap_rsne = want_akm == SUPP_AKM_PSK ? AP_RSNE_PSK : AP_RSNE_SAE;
  size_t     ap_rsne_len = want_akm == SUPP_AKM_PSK ? sizeof AP_RSNE_PSK : sizeof AP_RSNE_SAE;
  char       what[160];

  memset(&out, 0, sizeof out);
  for (unsigned i = 0; i < 32; i++) {
    pmk[i] = (uint8_t)i;
    ANONCE[i] = (uint8_t)(0xA0 + i % 16);
    SNONCE[i] = (uint8_t)(0x50 + i % 16);
  }
  memcpy(ap_pmk, pmk, 32);
  if (wrong_pass)
    ap_pmk[0] ^= 1;
  memset(gtk, 0x33, 16);
  check(supp_parse_rsne(ap_rsne, ap_rsne_len, &ap), "the AP's RSN element parses");
  own_len = supp_rsne(&ap, true, true, &akm, own);
  snprintf(what, sizeof what, "%s: our RSN element chooses AKM %u", name, want_akm);
  check(own_len != 0 && akm == want_akm, what);
  supp_init(&s, &drv);
  supp_start(&s, STA, AP, pmk, akm, own, own_len, ap_rsne, ap_rsne_len);

  /* Message 1. */
  len = ap_frame(f, 0x0008 | 0x0080, akm, 1, ANONCE, NULL, 0, NULL);
  supp_receive(&s, AP, f, len);
  snprintf(what, sizeof what, "%s: message 1 answered with message 2", name);
  check(out.sent == 1 && supp_state(&s) == SUPP_WAIT_M3, what);
  if (akm == SUPP_AKM_PSK)
    check(same_hex(s.ptk, "b9a8a57f768c1bbf89fab5b30465e02de4d2832f8c209bb86568127a6ab4cc74"
                          "1483d66f06f35089264cd61b0a4080e6"),
          "PTK by PRF-384 agrees with Python's (AKM 2)");
  else
    check(same_hex(s.ptk, "120c89442fc343218a21e7f23ea4ad49dabbc55b116aae7c5463a329745aaf07"
                          "7c11f6e68981019a225957c1d2e1bff7"),
          "PTK by KDF-SHA256-384 agrees with Python's (AKM 8)");
  ap_ptk(ap_pmk, akm, ptk);
  {
    uint8_t mic[16];
    ap_mic(ptk, akm, out.frame, out.len, mic);
    snprintf(what, sizeof what, "%s: message 2's MIC is what the AP works out%s", name,
             wrong_pass ? " (it is not: wrong passphrase)" : "");
    check(wrong_pass ? memcmp(mic, out.frame + 81, 16) != 0 : memcmp(mic, out.frame + 81, 16) == 0,
          what);
    check(memcmp(out.frame + 17, SNONCE, 32) == 0, "message 2 carries the SNonce");
    check(out.frame[97] == 0 && out.frame[98] == own_len && memcmp(out.frame + 99, own, own_len) == 0,
          "message 2's key data is our RSN element");
    check((out.frame[6] & 0x08) && (out.frame[5] & 0x01) && !(out.frame[6] & 0x80),
          "message 2: pairwise, MIC, no ack");
  }
  if (wrong_pass) {
    /* The AP would give up; if it did not, message 3's MIC is wrong to us. */
    kdl = ap_keydata(ptk + 16, ap_rsne, ap_rsne_len, gtk, 1, akm != SUPP_AKM_PSK, kd);
    len = ap_frame(f, 0x0008 | 0x0080 | 0x0040 | 0x0100 | 0x0200 | 0x1000, akm, 2, ANONCE, kd, kdl,
                   ptk);
    supp_receive(&s, AP, f, len);
    check(out.done && !out.ok && supp_state(&s) == SUPP_FAILED && out.keys == 0,
          "wrong passphrase: message 3's MIC fails, no key installed, the join fails");
    return;
  }
  /* An old replay counter is ignored. */
  {
    unsigned before = out.sent;
    len = ap_frame(f, 0x0008 | 0x0080 | 0x0040 | 0x0100 | 0x0200 | 0x1000, akm, 1, ANONCE, NULL,
                   0, ptk);
    supp_receive(&s, AP, f, len);
    check(out.sent == before && supp_state(&s) == SUPP_WAIT_M3,
          "a key frame with the old replay counter is ignored");
  }
  /* Message 3. */
  if (bad_rsne) {
    uint8_t other[sizeof AP_RSNE_SAE];
    memcpy(other, ap_rsne, ap_rsne_len);
    other[7] = 2;                                      /* the group cipher changed: a downgrade */
    kdl = ap_keydata(ptk + 16, other, ap_rsne_len, gtk, 1, akm != SUPP_AKM_PSK, kd);
  } else {
    kdl = ap_keydata(ptk + 16, ap_rsne, ap_rsne_len, gtk, 1, akm != SUPP_AKM_PSK, kd);
  }
  len = ap_frame(f, 0x0008 | 0x0080 | 0x0040 | 0x0100 | 0x0200 | 0x1000, akm, 2, ANONCE, kd, kdl,
                 ptk);
  supp_receive(&s, AP, f, len);
  if (bad_rsne) {
    check(out.done && !out.ok && out.keys == 0,
          "message 3 whose RSN element is not the beacon's: refused, no key installed");
    return;
  }
  snprintf(what, sizeof what, "%s: message 3 answered with message 4", name);
  check(out.sent == 2, what);
  {
    uint8_t mic[16];
    ap_mic(ptk, akm, out.frame, out.len, mic);
    check(memcmp(mic, out.frame + 81, 16) == 0, "message 4's MIC is good");
    check(out.frame[16] == 2, "message 4 carries message 3's replay counter");
    check((out.frame[5] & 0x02) && (out.frame[5] & 0x01), "message 4: secure and MIC");
  }
  check(memcmp(out.tk, ptk + 32, 16) == 0, "the pairwise key installed is the PTK's TK");
  check(memcmp(out.gtk, gtk, 16) == 0 && out.gtk_index == 1 && out.gtk_cipher == SUPP_CIPHER_CCMP,
        "the group key installed is message 3's, index 1, CCMP");
  check(out.rsc[0] == 5, "with message 3's receive sequence counter");
  if (akm != SUPP_AKM_PSK)
    check(out.igtk[0] == 0x77 && out.igtk_index == 4, "and the IGTK, index 4 (PMF)");
  snprintf(what, sizeof what, "%s: the handshake is complete and the driver told", name);
  check(out.done && out.ok && supp_state(&s) == SUPP_DONE, what);

  /* A group key update. */
  memset(gtk, 0x44, 16);
  {
    uint8_t p[24] = { 0xDD, 22, 0x00, 0x0F, 0xAC, 1, 2, 0 };
    memcpy(p + 8, gtk, 16);
    wpa_aes_wrap(ptk + 16, p, 24, kd);
    len = ap_frame(f, 0x0080 | 0x0100 | 0x0200 | 0x1000, akm, 3, NULL, kd, 32, ptk);
  }
  out.done = false;
  supp_receive(&s, AP, f, len);
  check(out.sent == 3 && memcmp(out.gtk, gtk, 16) == 0 && out.gtk_index == 2,
        "group key message 1: the new group key installed at index 2, message 2 sent");
  {
    uint8_t mic[16];
    ap_mic(ptk, akm, out.frame, out.len, mic);
    check(memcmp(mic, out.frame + 81, 16) == 0 && !(out.frame[6] & 0x08),
          "group key message 2: MIC good, not pairwise");
  }
  supp_stop(&s);
  check(supp_state(&s) == SUPP_IDLE, "stopped, everything wiped");
}

static void test_rsne(void)
{
  supp_rsn_t r;
  uint8_t    own[40];
  unsigned   akm = 0;
  static const uint8_t tkip_group[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 2, 1, 0, 0x00, 0x0F, 0xAC,
                                        4, 1, 0, 0x00, 0x0F, 0xAC, 2, 0, 0 };
  static const uint8_t wpa3_only[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC,
                                       4, 1, 0, 0x00, 0x0F, 0xAC, 8, 0xC0, 0 };
  check(supp_parse_rsne(tkip_group, sizeof tkip_group, &r) && r.group == SUPP_CIPHER_TKIP,
        "an AP with a TKIP group cipher parses");
  check(supp_rsne(&r, false, false, &akm, own) == 22 && own[7] == 2 && akm == SUPP_AKM_PSK,
        "our element keeps the AP's TKIP group cipher, CCMP pairwise, PSK");
  check(supp_parse_rsne(wpa3_only, sizeof wpa3_only, &r) && (r.caps & SUPP_MFPR),
        "a WPA3-only AP (SAE, MFPR) parses");
  check(supp_rsne(&r, false, true, &akm, own) == 0, "without SAE wanted it is not joinable");
  check(supp_rsne(&r, true, true, &akm, own) != 0 && akm == SUPP_AKM_SAE && (own[20] & 0xC0) == 0xC0,
        "with SAE: AKM 8 and MFPC, MFPR set");
  check(supp_rsne(&r, true, false, &akm, own) == 0, "SAE without PMF is never offered");
}

/* WPA2/WPA3-Enterprise: the RSN element for AKMs 1 and 5, and the 802.1X
 * glue (EAPOL-Start, EAP-Packet to c.eap and back, no 4-way before EAP
 * succeeds, no success without a finished method).  The EAP methods
 * themselves are eaptest's, against FreeRADIUS. */
static void test_8021x(void)
{
  static const uint8_t ent[] = { 48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC,
                                 4, 1, 0, 0x00, 0x0F, 0xAC, 1, 0, 0 };
  static const uint8_t ent_pmf[] = { 48, 24, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC,
                                     4, 2, 0, 0x00, 0x0F, 0xAC, 1, 0x00, 0x0F, 0xAC, 5, 0x80, 0 };
  supp_rsn_t   r;
  supp_t       s;
  uint8_t      own[40], f[64];
  unsigned     akm = 0, before;
  size_t       n;
  eap_config_t cfg;

  check(supp_parse_rsne(ent, sizeof ent, &r) && supp_is_8021x(&r), "a WPA2-Enterprise AP is 802.1X");
  check(supp_rsne(&r, true, true, &akm, own) == 0, "it offers no PSK or SAE");
  check(supp_rsne_8021x(&r, false, &akm, own) == 22 && akm == SUPP_AKM_8021X && own[19] == 1,
        "our element for it: AKM 1");
  check(supp_parse_rsne(ent_pmf, sizeof ent_pmf, &r) && supp_is_8021x(&r),
        "a WPA2/WPA3-Enterprise AP (AKMs 1 and 5, MFPC) parses");
  check(supp_rsne_8021x(&r, true, &akm, own) != 0 && akm == SUPP_AKM_8021X_SHA256 &&
        (own[20] & SUPP_MFPC) != 0, "with PMF: AKM 5 and MFPC");
  check(supp_rsne_8021x(&r, false, &akm, own) != 0 && akm == SUPP_AKM_8021X,
        "without PMF: AKM 1");
  supp_parse_rsne(AP_RSNE_PSK, sizeof AP_RSNE_PSK, &r);
  check(!supp_is_8021x(&r) && supp_rsne_8021x(&r, true, &akm, own) == 0,
        "a PSK AP is not 802.1X");

  memset(&cfg, 0, sizeof cfg);
  cfg.method = EAP_TYPE_PEAP;
  strcpy(cfg.identity, "alice");
  strcpy(cfg.anonymous, "anonymous@example.ac.uk");
  strcpy(cfg.password, "correct horse");
  supp_parse_rsne(ent, sizeof ent, &r);
  n = supp_rsne_8021x(&r, false, &akm, own);
  memset(&out, 0, sizeof out);
  supp_init(&s, &drv_sae);
  check(supp_start_8021x(&s, STA, AP, akm, own, n, ent, sizeof ent, &cfg) && out.sent == 1 &&
        out.frame[1] == 1 && out.len == 4, "802.1X: EAPOL-Start sent");
  /* EAP-Request/Identity, in EAPOL (version 2, type 0). */
  memcpy(f, (const uint8_t[]){ 2, 0, 0, 5, 1, 7, 0, 5, 1 }, 9);
  supp_receive(&s, AP, f, 9);
  check(out.sent == 2 && out.frame[1] == 0 && out.frame[4] == 2 && out.frame[5] == 7 &&
        out.frame[8] == 1 && out.len == 9 + strlen(cfg.anonymous) &&
        memcmp(out.frame + 9, cfg.anonymous, strlen(cfg.anonymous)) == 0,
        "802.1X: the Identity request answered with the anonymous identity");
  before = out.sent;
  {
    uint8_t key[99];
    memset(key, 0, sizeof key);
    key[0] = 2; key[1] = 3; key[3] = 95; key[4] = 2; key[5] = 0x00; key[6] = 0x8A;
    supp_receive(&s, AP, key, sizeof key);
  }
  check(out.sent == before && !out.done, "802.1X: a key frame before EAP has finished is ignored");
  memcpy(f, (const uint8_t[]){ 2, 0, 0, 4, 3, 8, 0, 4 }, 8);       /* EAP-Success, too soon */
  supp_receive(&s, AP, f, 8);
  check(out.done && !out.ok && strstr(out.why, "before the login finished") != NULL,
        "802.1X: EAP-Success before any method finished is a failure, not a join");
  supp_stop(&s);

  memset(&out, 0, sizeof out);
  supp_init(&s, &drv_sae);
  supp_start_8021x(&s, STA, AP, akm, own, n, ent, sizeof ent, &cfg);
  memcpy(f, (const uint8_t[]){ 2, 0, 0, 4, 4, 1, 0, 4 }, 8);       /* EAP-Failure */
  supp_receive(&s, AP, f, 8);
  check(out.done && !out.ok && strstr(out.why, "refused") != NULL,
        "802.1X: EAP-Failure fails the join, saying the server refused");
  supp_stop(&s);

  cfg.password[0] = 0;
  memset(&out, 0, sizeof out);
  supp_init(&s, &drv_sae);
  check(!supp_start_8021x(&s, STA, AP, akm, own, n, ent, sizeof ent, &cfg) && out.done &&
        !out.ok && strstr(out.why, "password") != NULL,
        "802.1X: no password: refused before anything is sent, saying so");
  supp_stop(&s);
}

/* WPA3: SAE through the supplicant against an AP of c.sae's own, then the
 * 4-way with AKM 8 on the PMK both made. */
static void test_sae(bool h2e, bool wrong)
{
  supp_t       s;
  sae_t        ap;
  p256_point_t pt;
  uint8_t      commit[SAE_COMMIT_LEN], confirm[SAE_CONFIRM_LEN], f[128];
  char         what[120];
  const char  *name = h2e ? "SAE hash-to-element" : "SAE hunting-and-pecking";

  memset(&out, 0, sizeof out);
  memset(&auth, 0, sizeof auth);
  supp_init(&s, &drv_sae);
  snprintf(what, sizeof what, "%s: the commit is sent, status %u", name, h2e ? 126u : 0u);
  check(supp_sae_start(&s, STA, AP, (const uint8_t *)"Home", 4, "correct horse", h2e) &&
        auth.trans == 1 && auth.status == (h2e ? 126u : 0u) && auth.len == SAE_COMMIT_LEN, what);
  if (h2e) {
    sae_derive_pt((const uint8_t *)"Home", 4, wrong ? "wrong horse" : "correct horse", NULL, &pt);
    sae_set_pt(&ap, AP, STA, &pt);
  } else {
    sae_set_password(&ap, AP, STA, wrong ? "wrong horse" : "correct horse", NULL);
  }
  check(sae_commit(&ap, t_rand_any, NULL, commit), "the AP commits");
  check(sae_process_commit(&ap, auth.body, auth.len) == SAE_STATUS_SUCCESS,
        "the AP takes our commit");
  supp_sae_receive(&s, AP, 1, h2e ? 126u : 0u, commit, sizeof commit);
  check(auth.trans == 2 && auth.len == SAE_CONFIRM_LEN && supp_sae_state(&s) == SUPP_SAE_CONFIRMED,
        "the AP's commit answered with our confirm");
  if (wrong) {
    check(!sae_check_confirm(&ap, auth.body, auth.len), "wrong password: the AP refuses our confirm");
    check(sae_confirm(&ap, confirm), "the AP confirms anyway");
    supp_sae_receive(&s, AP, 2, 0, confirm, sizeof confirm);
    check(supp_sae_state(&s) == SUPP_SAE_FAILED && out.done && !out.ok && supp_sae_pmk(&s) == NULL,
          "and we refuse its confirm: no PMK, the join fails");
    return;
  }
  check(sae_check_confirm(&ap, auth.body, auth.len), "the AP accepts our confirm");
  check(sae_confirm(&ap, confirm), "the AP confirms");
  supp_sae_receive(&s, AP, 2, 0, confirm, sizeof confirm);
  snprintf(what, sizeof what, "%s: accepted, the PMK is the AP's", name);
  check(supp_sae_state(&s) == SUPP_SAE_ACCEPTED && supp_sae_pmk(&s) != NULL &&
        memcmp(supp_sae_pmk(&s), ap.pmk, 32) == 0 && out.done && out.ok, what);
  /* The 4-way on it, AKM 8. */
  {
    supp_rsn_t r;
    uint8_t    own[40], ptk[48], mic[16];
    unsigned   akm = 0;
    size_t     n, len;
    supp_parse_rsne(AP_RSNE_SAE, sizeof AP_RSNE_SAE, &r);
    n = supp_rsne(&r, true, true, &akm, own);
    for (unsigned i = 0; i < 32; i++)
      ANONCE[i] = (uint8_t)(0xA0 + i % 16);
    memset(&out, 0, sizeof out);
    supp_start(&s, STA, AP, supp_sae_pmk(&s), akm, own, n, AP_RSNE_SAE, sizeof AP_RSNE_SAE);
    len = ap_frame(f, 0x0008 | 0x0080, akm, 1, ANONCE, NULL, 0, NULL);
    supp_receive(&s, AP, f, len);
    memcpy(SNONCE, out.frame + 17, 32);             /* whatever it chose */
    ap_ptk(ap.pmk, akm, ptk);
    ap_mic(ptk, akm, out.frame, out.len, mic);
    check(out.sent == 1 && memcmp(mic, out.frame + 81, 16) == 0,
          "the 4-way's message 2 on the SAE PMK has the MIC the AP works out");
  }
}

/* --- rekeys and roams (the Pinebook's Virgin Media hub, 08/12/2026: the
 * firmware roamed between the hub's 5 GHz and 2.4 GHz BSSIDs, and the new
 * one's message 1 was dropped as "another station's" until it sent us
 * away) ------------------------------------------------------------------------------ */

#define I_M1   (0x0008 | 0x0080)
#define I_M3   (0x0008 | 0x0080 | 0x0040 | 0x0100 | 0x0200 | 0x1000)
#define I_G1   (0x0080 | 0x0100 | 0x0200 | 0x1000)

/* A 4-way with cur_ap from its message 1 (replay r, then r + 1); the PTK
 * the AP works out in ptk; true if both answers came and the keys went in. */
static bool four_way(supp_t *s, uint64_t r, const uint8_t gtk[16], unsigned gidx, uint8_t ptk[48])
{
  uint8_t  f[512], kd[200];
  size_t   len, kdl;
  unsigned sent = out.sent, keys = out.keys;

  len = ap_frame(f, I_M1, SUPP_AKM_PSK, r, ANONCE, NULL, 0, NULL);
  supp_receive(s, cur_ap, f, len);
  if (out.sent != sent + 1 || supp_state(s) != SUPP_WAIT_M3)
    return false;
  ap_ptk(s->pmk, SUPP_AKM_PSK, ptk);
  kdl = ap_keydata(ptk + 16, AP_RSNE_PSK, sizeof AP_RSNE_PSK, gtk, gidx, false, kd);
  len = ap_frame(f, I_M3, SUPP_AKM_PSK, r + 1, ANONCE, kd, kdl, ptk);
  out.done = false;
  supp_receive(s, cur_ap, f, len);
  return out.sent == sent + 2 && out.keys == keys + 2 && out.done && out.ok &&
         supp_state(s) == SUPP_DONE && memcmp(out.tk, ptk + 32, 16) == 0 &&
         memcmp(out.tk_addr, cur_ap, 6) == 0 && memcmp(out.gtk, gtk, 16) == 0 &&
         out.gtk_index == gidx;
}

/* Group key message 1 from cur_ap: a new GTK at gidx, replay r; true if it
 * went in and message 2 came back right. */
static bool group_rekey(supp_t *s, uint64_t r, const uint8_t ptk[48], const uint8_t gtk[16],
                        unsigned gidx)
{
  uint8_t  f[512], kd[40], mic[16];
  uint8_t  p[24] = { 0xDD, 22, 0x00, 0x0F, 0xAC, 1, 0, 0 };
  size_t   len;
  unsigned sent = out.sent;

  p[6] = (uint8_t)gidx;
  memcpy(p + 8, gtk, 16);
  wpa_aes_wrap(ptk + 16, p, 24, kd);
  len = ap_frame(f, I_G1, SUPP_AKM_PSK, r, NULL, kd, 32, ptk);
  out.done = false;
  supp_receive(s, cur_ap, f, len);
  if (out.sent != sent + 1 || memcmp(out.gtk, gtk, 16) != 0 || out.gtk_index != gidx ||
      !out.done || !out.ok)
    return false;
  ap_mic(ptk, SUPP_AKM_PSK, out.frame, out.len, mic);
  /* 12.7.7.3: MIC and Secure, not pairwise, no ack, no install; message 1's
   * replay counter; no key data. */
  return memcmp(mic, out.frame + 81, 16) == 0 && (out.frame[5] & 0x03) == 0x03 &&
         (out.frame[6] & 0xC8) == 0 && out.frame[16] == (uint8_t)r && out.frame[97] == 0 &&
         out.frame[98] == 0 && out.len == 99;
}

static void test_rekey_and_roam(void)
{
  supp_t     s;
  supp_rsn_t ap;
  uint8_t    own[40], pmk[32], ptk[48], ptk2[48], f[512], gtk[16], kd[200];
  unsigned   akm = 0, sent;
  size_t     own_len, len, kdl;

  memset(&out, 0, sizeof out);
  for (unsigned i = 0; i < 32; i++) {
    pmk[i] = (uint8_t)(0x10 + i);
    ANONCE[i] = (uint8_t)(0xB0 + i % 16);
    SNONCE[i] = (uint8_t)(0x60 + i % 16);
  }
  supp_parse_rsne(AP_RSNE_PSK, sizeof AP_RSNE_PSK, &ap);
  own_len = supp_rsne(&ap, false, false, &akm, own);
  supp_init(&s, &drv);
  cur_ap = AP;
  supp_start(&s, STA, AP, pmk, akm, own, own_len, AP_RSNE_PSK, sizeof AP_RSNE_PSK);
  memset(gtk, 0x51, 16);
  check(four_way(&s, 10, gtk, 1, ptk), "rekey: the first AP's 4-way, group key 1");

  /* The AP's group rekey (its GTK timer): index 2, then back to 1. */
  memset(gtk, 0x52, 16);
  check(group_rekey(&s, 12, ptk, gtk, 2), "group rekey from the AP: key 2 installed, 2 of 2 sent");
  memset(gtk, 0x53, 16);
  check(group_rekey(&s, 13, ptk, gtk, 1), "a second group rekey: key 1 updated, 2 of 2 sent");

  /* A group key message replayed: ignored, nothing sent or installed. */
  sent = out.sent;
  {
    uint8_t p[24] = { 0xDD, 22, 0x00, 0x0F, 0xAC, 1, 2, 0 };
    memset(p + 8, 0x5F, 16);
    wpa_aes_wrap(ptk + 16, p, 24, kd);
    len = ap_frame(f, I_G1, akm, 13, NULL, kd, 32, ptk);
  }
  supp_receive(&s, AP, f, len);
  check(out.sent == sent && out.gtk[0] == 0x53, "a replayed group key message is ignored");

  /* A truly foreign station: its message 1, and a group key message MICed
   * with our KCK (as if it knew it), are both ignored. */
  sent = out.sent;
  len = ap_frame(f, I_M1, akm, 100, ANONCE, NULL, 0, NULL);
  supp_receive(&s, FOREIGN, f, len);
  {
    uint8_t p[24] = { 0xDD, 22, 0x00, 0x0F, 0xAC, 1, 2, 0 };
    memset(p + 8, 0x66, 16);
    wpa_aes_wrap(ptk + 16, p, 24, kd);
    len = ap_frame(f, I_G1, akm, 101, NULL, kd, 32, ptk);
  }
  supp_receive(&s, FOREIGN, f, len);
  check(out.sent == sent && supp_state(&s) == SUPP_DONE && out.gtk[0] == 0x53 &&
        memcmp(s.ap, AP, 6) == 0,
        "frames from a foreign station are ignored: nothing sent, no key, still keyed");

  /* The AP's PTK rekey: a new message 1 (new ANonce) on the same
   * association, a new pairwise key. */
  for (unsigned i = 0; i < 32; i++)
    ANONCE[i] = (uint8_t)(0xC0 + i % 16);
  memset(gtk, 0x54, 16);
  check(four_way(&s, 20, gtk, 2, ptk2) && memcmp(ptk2 + 32, ptk + 32, 16) != 0,
        "PTK rekey: a new 4-way on the same association installs a new pairwise key");
  memcpy(ptk, ptk2, 48);

  /* The firmware roams to the hub's other BSSID.  Before the driver says
   * so, the new AP's message 1 is another station's... */
  for (unsigned i = 0; i < 32; i++)
    ANONCE[i] = (uint8_t)(0xD0 + i % 16);
  sent = out.sent;
  len = ap_frame(f, I_M1, akm, 1, ANONCE, NULL, 0, NULL);
  supp_receive(&s, AP2, f, len);
  check(out.sent == sent, "before the roam is known, the new BSSID's message 1 is ignored");

  /* ...and after, it is the AP's: a new 4-way from its own (lower) replay
   * counter, the keys installed for its address, then its group rekey. */
  supp_reassociated(&s, AP2, AP_RSNE_PSK, sizeof AP_RSNE_PSK);
  check(supp_state(&s) == SUPP_WAIT_M1 && memcmp(s.ap, AP2, 6) == 0 && !s.ptk_set,
        "roam: the new BSSID followed, the PTK and replay counter dropped");
  cur_ap = AP2;
  memset(gtk, 0x55, 16);
  check(four_way(&s, 1, gtk, 1, ptk2), "roam: the new BSSID's 4-way from replay counter 1, "
                                       "the pairwise key for its address");
  memset(gtk, 0x56, 16);
  check(group_rekey(&s, 3, ptk2, gtk, 2), "a group rekey after the roam: key 2 installed, "
                                          "2 of 2 sent to the new BSSID");

  /* The old BSSID is now someone else: its frames are ignored. */
  sent = out.sent;
  {
    uint8_t p[24] = { 0xDD, 22, 0x00, 0x0F, 0xAC, 1, 1, 0 };
    memset(p + 8, 0x77, 16);
    wpa_aes_wrap(ptk + 16, p, 24, kd);
    len = ap_frame(f, I_G1, akm, 50, NULL, kd, 32, ptk);
  }
  supp_receive(&s, AP, f, len);
  check(out.sent == sent && out.gtk[0] == 0x56, "after the roam, the old BSSID's frames are ignored");

  /* A roam whose new AP's message 3 carries another RSN element than its
   * beacon's: still refused (the check follows the new AP's element). */
  {
    uint8_t other[sizeof AP_RSNE_PSK];
    memcpy(other, AP_RSNE_PSK, sizeof other);
    other[7] = 2;
    supp_reassociated(&s, AP, other, sizeof other);
    cur_ap = AP;
    len = ap_frame(f, I_M1, akm, 1, ANONCE, NULL, 0, NULL);
    supp_receive(&s, AP, f, len);
    ap_ptk(pmk, akm, ptk);
    kdl = ap_keydata(ptk + 16, AP_RSNE_PSK, sizeof AP_RSNE_PSK, gtk, 1, false, kd);
    len = ap_frame(f, I_M3, akm, 2, ANONCE, kd, kdl, ptk);
    out.done = false;
    supp_receive(&s, AP, f, len);
    check(out.done && !out.ok && supp_state(&s) == SUPP_FAILED,
          "roam: message 3 not matching the new AP's own element is refused");
  }
  supp_stop(&s);
  cur_ap = AP;
}

int main(int argc, char **argv)
{
  verbose = argc > 1 && strcmp(argv[1], "-v") == 0;
  test_crypto();
  test_rsne();
  run(SUPP_AKM_PSK, false, false, "WPA2-PSK");
  run(SUPP_AKM_SAE, false, false, "SAE keys (AKM 8)");
  run(SUPP_AKM_PSK, true, false, "wrong passphrase");
  run(SUPP_AKM_PSK, false, true, "downgraded RSN element");
  {
    supp_t     s;
    supp_rsn_t ap;
    uint8_t    own[40], pmk[32] = { 0 }, f[128];
    unsigned   akm = 0;
    size_t     n, len;
    memset(&out, 0, sizeof out);
    out.no_random = true;
    supp_parse_rsne(AP_RSNE_PSK, sizeof AP_RSNE_PSK, &ap);
    n = supp_rsne(&ap, false, false, &akm, own);
    supp_init(&s, &drv);
    supp_start(&s, STA, AP, pmk, akm, own, n, AP_RSNE_PSK, sizeof AP_RSNE_PSK);
    len = ap_frame(f, 0x0008 | 0x0080, akm, 1, ANONCE, NULL, 0, NULL);
    supp_receive(&s, AP, f, len);
    check(out.sent == 0 && out.done && !out.ok, "no random source: no message 2, the join fails");
  }
  test_rekey_and_roam();
  check(supp_selftest(), "the module's self-test (supp_selftest): rekey, roam, foreign station");
  test_8021x();
  test_sae(false, false);
  test_sae(true, false);
  test_sae(true, true);
  printf("supptest: %u checks, %u failed\n", checks, failed);
  return failed != 0;
}
