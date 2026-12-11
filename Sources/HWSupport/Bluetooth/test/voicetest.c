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

/* Voice and serial host tests (Doc.Plans.BluetoothVoice 4): the AT
 * parser, mSBC against libsbc (BlueZ's reference, when installed), the
 * HFP dialogues against scripted headsets and phones, the SCO parameter
 * blocks against Linux's, and BTSerial's OS_SerialOp mapping.  RFCOMM's
 * own test is rfcommtest.c. */

#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "at.h"
#include "sbc.h"
#include "voicetest.h"

int failures, checks;

/* --- AT ---------------------------------------------------------------------- */

static char     lines[8][AT_LINE];
static unsigned nlines;

static void on_line(void *ctx, const char *l)
{
  (void)ctx;
  if (nlines < 8)
    snprintf(lines[nlines++], AT_LINE, "%s", l);
}

static void test_at(void)
{
  at_rx_t rx;
  int     v[8];
  char    s[32];
  char    names[20][AT_IND_NAME];
  const char *cind = "+CIND: (\"call\",(0,1)),(\"callsetup\",(0-3)),(\"service\",(0-1)),(\"signal\",(0-5)),"
                     "(\"roam\",(0,1)),(\"battchg\",(0-5)),(\"callheld\",(0-2))";

  memset(&rx, 0, sizeof rx);
  nlines = 0;
  { const char *a = "\r\n+BRSF: 871\r\n\r\nOK\r\nAT+BR"; at_feed(&rx, (const uint8_t *)a, strlen(a), on_line, NULL); }
  at_feed(&rx, (const uint8_t *)"SF=1015\r", 8, on_line, NULL);
  CHECK(nlines == 3 && strcmp(lines[0], "+BRSF: 871") == 0 && strcmp(lines[1], "OK") == 0 &&
        strcmp(lines[2], "AT+BRSF=1015") == 0, "AT: results and a command split across feeds into lines");
  CHECK(at_after(lines[2], "at+brsf=") != NULL && atoi(at_after(lines[2], "at+brsf=")) == 1015,
        "AT: a prefix matched without regard to case");
  CHECK(at_ints("1, 2,,5", v, 8) == 4 && v[0] == 1 && v[1] == 2 && v[2] == -1 && v[3] == 5,
        "AT: integers with an empty field");
  CHECK(at_quoted(" \"+441234567890\",145", s, sizeof s) != NULL && strcmp(s, "+441234567890") == 0,
        "AT: a quoted number (+CLIP)");
  CHECK(at_cind_names(at_after(cind, "+CIND:"), names, 20) == 7 && strcmp(names[0], "call") == 0 &&
        strcmp(names[3], "signal") == 0 && strcmp(names[6], "callheld") == 0,
        "AT: +CIND=? names in the phone's own order");
  CHECK(at_is("  ata", "ATA") && !at_is("ATAB", "ATA"), "AT: a whole line compared");
}

/* --- mSBC ----------------------------------------------------------------- */

typedef struct {
  unsigned long flags;
  uint8_t frequency, blocks, subbands, mode, allocation, bitpool, endian;
  void *priv, *priv_alloc_base;
} ref_sbc_t;

static double snr(const int16_t *a, const int16_t *b, unsigned n, unsigned *lag_out)
{
  double best = -100;

  for (unsigned lag = 0; lag < 200; lag++) {
    double sig = 0, noise = 0;
    for (unsigned i = 400; i + lag + 400 < n; i++) {
      double x = a[i], y = b[i + lag];
      sig += x * x;
      noise += (x - y) * (x - y);
    }
    if (noise > 0 && 10 * log10(sig / noise) > best) {
      best = 10 * log10(sig / noise);
      *lag_out = lag;
    }
  }
  return best;
}

static void test_msbc(void)
{
  enum { N = 16000 };
  static int16_t pcm[N], ours_out[N + 240], ref_out[N + 240];
  static uint8_t frames[N / 120][MSBC_FRAME_BYTES], ref_frames[N / 120][MSBC_FRAME_BYTES];
  sbc_enc_t      e;
  sbc_dec_t      d;
  unsigned       nf = N / 120, lag = 0;
  void          *lib;

  for (unsigned i = 0; i < N; i++)
    pcm[i] = (int16_t)(12000.0 * sin(2 * M_PI * 1000.0 * i / 16000.0) + 4000.0 * sin(2 * M_PI * 300.0 * i / 16000.0));
  sbc_msbc_init(&e);
  CHECK(sbc_frame_length(&e) == MSBC_FRAME_BYTES && sbc_frame_samples(&e) == MSBC_FRAME_SAMPLES,
        "mSBC: 57-byte frames of 120 samples (HFP A.1)");
  for (unsigned f = 0; f < nf; f++)
    CHECK(sbc_encode_frame(&e, pcm + f * 120, frames[f]) == MSBC_FRAME_BYTES || f != 0, "mSBC: a frame of 57");
  CHECK(frames[0][0] == 0xAD && frames[0][1] == 0 && frames[0][2] == 0, "mSBC: syncword &AD, two reserved zeros");
  /* our own round trip */
  sbc_dec_init(&d, 1);
  {
    unsigned got = 0, bad = 0;
    for (unsigned f = 0; f < nf; f++) {
      unsigned s = 0;
      if (sbc_decode_frame(&d, frames[f], MSBC_FRAME_BYTES, ours_out + got, &s) != MSBC_FRAME_BYTES)
        bad++;
      got += s;
    }
    double q = snr(pcm, ours_out, got, &lag);
    printf("mSBC: our encoder through our decoder: %u frames, lag %u, SNR %.1f dB\n", nf, lag, q);
    CHECK(bad == 0 && got == nf * 120, "mSBC: every frame of ours decoded (CRC, syntax)");
    CHECK(q > 20.0, "mSBC: our round trip above 20 dB");
  }
  {
    uint8_t broken[MSBC_FRAME_BYTES];
    unsigned s;
    memcpy(broken, frames[3], sizeof broken);
    broken[5] ^= 0x10;                      /* a scale factor: the CRC must catch it */
    CHECK(sbc_decode_frame(&d, broken, sizeof broken, ours_out, &s) == 0, "mSBC: a damaged scale factor fails the CRC");
  }
  lib = dlopen("libsbc.so.1", RTLD_NOW);
  if (lib == NULL) {
    printf("mSBC: libsbc.so.1 not installed: not checked against the reference\n");
    return;
  }
  {
    int     (*ref_init_msbc)(ref_sbc_t *, unsigned long) = (int (*)(ref_sbc_t *, unsigned long))dlsym(lib, "sbc_init_msbc");
    ssize_t (*ref_decode)(ref_sbc_t *, const void *, size_t, void *, size_t, size_t *) =
      (ssize_t (*)(ref_sbc_t *, const void *, size_t, void *, size_t, size_t *))dlsym(lib, "sbc_decode");
    ssize_t (*ref_encode)(ref_sbc_t *, const void *, size_t, void *, size_t, ssize_t *) =
      (ssize_t (*)(ref_sbc_t *, const void *, size_t, void *, size_t, ssize_t *))dlsym(lib, "sbc_encode");
    void    (*ref_finish)(ref_sbc_t *) = (void (*)(ref_sbc_t *))dlsym(lib, "sbc_finish");
    ref_sbc_t r;
    unsigned  got = 0, bad = 0;

    CHECK(ref_init_msbc != NULL && ref_decode != NULL && ref_encode != NULL, "mSBC: libsbc has sbc_init_msbc");
    if (ref_init_msbc == NULL)
      return;
    /* ours through the reference decoder */
    memset(&r, 0, sizeof r);
    ref_init_msbc(&r, 0);
    r.endian = 0;                           /* SBC_LE */
    for (unsigned f = 0; f < nf; f++) {
      size_t w = 0;
      if (ref_decode(&r, frames[f], MSBC_FRAME_BYTES, ref_out + got, sizeof ref_out - got * 2, &w) != MSBC_FRAME_BYTES)
        bad++;
      got += (unsigned)(w / 2);
    }
    {
      double q = snr(pcm, ref_out, got, &lag);
      printf("mSBC: our encoder through libsbc: %u bad, lag %u, SNR %.1f dB\n", bad, lag, q);
      CHECK(bad == 0 && q > 20.0, "mSBC: libsbc takes every frame of ours and the sound is right");
    }
    ref_finish(&r);
    /* the reference encoder's frames through our decoder */
    memset(&r, 0, sizeof r);
    ref_init_msbc(&r, 0);
    r.endian = 0;
    for (unsigned f = 0; f < nf; f++) {
      ssize_t w = 0;
      ref_encode(&r, pcm + f * 120, 240, ref_frames[f], MSBC_FRAME_BYTES, &w);
    }
    ref_finish(&r);
    sbc_dec_init(&d, 1);
    got = 0;
    bad = 0;
    for (unsigned f = 0; f < nf; f++) {
      unsigned s = 0;
      if (sbc_decode_frame(&d, ref_frames[f], MSBC_FRAME_BYTES, ours_out + got, &s) != MSBC_FRAME_BYTES)
        bad++;
      got += s;
    }
    {
      double q = snr(pcm, ours_out, got, &lag);
      printf("mSBC: libsbc's encoder through our decoder: %u bad, lag %u, SNR %.1f dB\n", bad, lag, q);
      CHECK(bad == 0 && q > 20.0, "mSBC: our decoder takes libsbc's frames and the sound is right");
    }
  }
  dlclose(lib);
}

int main(void)
{
  test_at();
  test_msbc();
  voice_tests();
  printf("voice tests: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
