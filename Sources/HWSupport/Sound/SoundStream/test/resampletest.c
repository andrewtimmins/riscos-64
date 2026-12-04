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

/* resampletest: c.resample on the host.  Same rate: every frame comes
 * out, one late.  48000 to 44100, 16000 and 96000: the count is right to
 * a frame a second, and a 1 kHz sine stays a 1 kHz sine of the same
 * amplitude (Goertzel), with little at 3 kHz.  Mono made stereo; fed in
 * uneven pieces. */

#define _DEFAULT_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "resample.h"

static int16_t  outl[200000], outr[200000];
static unsigned outn, failures;

static void collect(void *ctx, int16_t l, int16_t r)
{
  (void)ctx;
  if (outn < 200000) {
    outl[outn] = l;
    outr[outn] = r;
  }
  outn++;
}

static void check(int ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAIL", what);
  if (!ok)
    failures++;
}

static double goertzel(const int16_t *x, unsigned n, double f, double rate)
{
  double k = 2.0 * cos(2.0 * M_PI * f / rate), s1 = 0, s2 = 0;
  for (unsigned i = 0; i < n; i++) {
    double s = x[i] + k * s1 - s2;
    s2 = s1;
    s1 = s;
  }
  return sqrt(s1 * s1 + s2 * s2 - k * s1 * s2) / (n / 2.0);
}

static void sine_test(unsigned out_rate, unsigned channels)
{
  static int16_t in[48000 * 2];
  resample_t     r;
  char           what[120];
  unsigned       done = 0, piece = 37;
  double         a1, a3;

  for (unsigned i = 0; i < 48000; i++)
    for (unsigned c = 0; c < channels; c++)
      in[i * channels + c] = (int16_t)lround(10000.0 * sin(2.0 * M_PI * 1000.0 * i / 48000.0));
  outn = 0;
  resample_init(&r, 48000, out_rate);
  while (done < 48000) {
    unsigned n = 48000 - done < piece ? 48000 - done : piece;
    resample_run(&r, in + done * channels, n, channels, collect, NULL);
    done += n;
    piece = piece * 7 % 500 + 1;
  }
  snprintf(what, sizeof what, "48000 to %u, %u channel(s): %u frames for a second", out_rate,
           channels, outn);
  check(abs((int)outn - (int)out_rate) <= 1, what);
  a1 = goertzel(outl + 100, out_rate - 200, 1000.0, out_rate);
  a3 = goertzel(outr + 100, out_rate - 200, 3000.0, out_rate);
  snprintf(what, sizeof what, "  1 kHz at %.0f of 10000, 3 kHz at %.1f", a1, a3);
  check(a1 > 9500 && a1 < 10050 && a3 < 100, what);
}

int main(void)
{
  int16_t    in[8] = { 1, -1, 2, -2, 3, -3, 4, -4 };
  resample_t r;
  int        ok;

  outn = 0;
  resample_init(&r, 48000, 48000);
  resample_run(&r, in, 4, 2, collect, NULL);
  ok = outn == 4 && outl[0] == 0 && outl[1] == 1 && outr[1] == -1 && outl[3] == 3 && outr[3] == -3;
  check(ok, "same rate: every frame, one late");
  sine_test(48000, 2);
  sine_test(44100, 2);
  sine_test(16000, 1);
  sine_test(96000, 1);
  printf("%u failure(s)\n", failures);
  return failures != 0;
}
