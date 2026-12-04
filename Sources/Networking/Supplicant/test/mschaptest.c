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

/* mschaptest: c.mschapv2 against the published values: RFC 1320 A.5 (MD4),
 * the NBS/FIPS 81 DES example, RFC 2759 9.2 and 9.3, RFC 3079 3.5.3. */

#include <stdio.h>
#include <string.h>

#include "mschapv2.h"
#include "ntlm.h"

static int fails;

static void check(const char *what, const uint8_t *got, const uint8_t *want, size_t n)
{
  if (memcmp(got, want, n) == 0) {
    printf("ok    %s\n", what);
    return;
  }
  printf("FAIL  %s\n      got  ", what);
  for (size_t i = 0; i < n; i++)
    printf("%02X", got[i]);
  printf("\n      want ");
  for (size_t i = 0; i < n; i++)
    printf("%02X", want[i]);
  printf("\n");
  fails++;
}

static void unhex(const char *s, uint8_t *out)
{
  unsigned v;
  while (*s) {
    if (*s == ' ') { s++; continue; }
    sscanf(s, "%2x", &v);
    *out++ = (uint8_t)v;
    s += 2;
  }
}

int main(void)
{
  static const struct { const char *in, *md4; } md4v[] = {      /* RFC 1320 A.5 */
    { "", "31d6cfe0d16ae931b73c59d7e0c089c0" },
    { "a", "bde52cb31de33e46245e05fbdbd6fb24" },
    { "abc", "a448017aaf21d8525fc10ae87aa6729d" },
    { "message digest", "d9130a8164549fe818874806e1c7014b" },
    { "abcdefghijklmnopqrstuvwxyz", "d79e1c308aa5bbcdeea8ed63df412da9" },
    { "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
      "043f8582f241db351ce627e153e7f0e4" },
    { "12345678901234567890123456789012345678901234567890123456789012345678901234567890",
      "e33b4ddc9c38f2199c3e7b164fcc0536" } };
  uint8_t got[64], want[64], a[16], p[16], h[16], r[24], keys[32];
  char    s[43];

  for (unsigned i = 0; i < sizeof md4v / sizeof md4v[0]; i++) {
    char what[100];
    ntlm_md4(md4v[i].in, strlen(md4v[i].in), got);
    unhex(md4v[i].md4, want);
    snprintf(what, sizeof what, "MD4 (RFC 1320 A.5) \"%.20s\"", md4v[i].in);
    check(what, got, want, 16);
  }

  /* DES: the NBS example, key 133457799BBCDFF1, plaintext 0123456789ABCDEF,
   * ciphertext 85E813540F0AB405; the key given to ms_des7 as its 56 bits
   * (each byte's top seven, the parity bits dropped). */
  {
    uint8_t k7[7], in[8];
    unhex("13 34 57 79 9B BC DF F1", want);
    {
      uint64_t bits = 0;
      for (unsigned i = 0; i < 8; i++)
        bits = bits << 7 | (want[i] >> 1);
      for (unsigned i = 0; i < 7; i++)
        k7[i] = (uint8_t)(bits >> (48 - 8 * i));
    }
    unhex("01 23 45 67 89 AB CD EF", in);
    ms_des7(k7, in, got);
    unhex("85 E8 13 54 0F 0A B4 05", want);
    check("DES (FIPS 81 / NBS example)", got, want, 8);
  }

  /* RFC 2759 9.2 */
  unhex("5B 5D 7C 7D 7B 3F 2F 3E 3C 2C 60 21 32 26 26 28", a);
  unhex("21 40 23 24 25 5E 26 2A 28 29 5F 2B 3A 33 7C 7E", p);
  ms_nt_hash("clientPass", h);
  unhex("44 EB BA 8D 53 12 B8 D6 11 47 44 11 F5 69 89 AE", want);
  check("NtPasswordHash (RFC 2759 9.2)", h, want, 16);
  ms_nt_response(a, p, "User", h, r);
  unhex("82 30 9E CD 8D 70 8B 5E A0 8F AA 39 81 CD 83 54 42 33 11 4A 3D 85 D6 DF", want);
  check("NT-Response (RFC 2759 9.2)", r, want, 24);
  ms_nt_response(a, p, "DOMAIN\\User", h, got);
  check("NT-Response, DOMAIN\\ left out of the hash", got, want, 24);
  ntlm_md4(h, 16, got);
  unhex("41 C0 0C 58 4B D2 D9 1C 40 17 A2 A1 2F A5 9F 3F", want);
  check("PasswordHashHash (RFC 2759 9.2)", got, want, 16);
  ms_auth_response(h, r, p, a, "User", s);
  check("AuthenticatorResponse (RFC 2759 9.2)", (const uint8_t *)s,
        (const uint8_t *)"S=407A5589115FD0D6209F510FE9C04566932CDA56", 42);
  if (!ms_auth_check(h, r, p, a, "User", "S=407a5589115fd0d6209f510fe9c04566932cda56", 42)) {
    printf("FAIL  ms_auth_check (lower case)\n");
    fails++;
  } else {
    printf("ok    ms_auth_check (lower case)\n");
  }
  if (ms_auth_check(h, r, p, a, "User", "S=407A5589115FD0D6209F510FE9C04566932CDA57", 42)) {
    printf("FAIL  ms_auth_check took a wrong response\n");
    fails++;
  } else {
    printf("ok    ms_auth_check refuses a wrong response\n");
  }

  /* RFC 2759 9.3: "MyPw" */
  ms_nt_hash("MyPw", got);
  unhex("FC 15 6A F7 ED CD 6C 0E DD E3 33 7D 42 7F 4E AC", want);
  check("NtPasswordHash \"MyPw\" (RFC 2759 9.3)", got, want, 16);

  /* RFC 3079 3.5.3 */
  ms_peer_keys(h, r, keys);
  unhex("8B 7C DC 14 9B 99 3A 1B A1 18 CB 15 3F 56 DC CB", want);
  /* The RFC's sample is the server's send key (IsSend, IsServer: Magic3),
   * which is the peer's receive key, the second half here; the master key
   * FDECE371... and the peer's send key (Magic2) checked by the same
   * function the other way round. */
  check("SendStartKey128 (RFC 3079 3.5.3) = the peer's receive key", keys + 16, want, 16);

  printf("%s: %d failure%s\n", fails ? "FAILED" : "passed", fails, fails == 1 ? "" : "s");
  return fails != 0;
}
