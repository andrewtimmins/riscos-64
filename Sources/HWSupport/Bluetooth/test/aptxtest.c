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

/* c.aptx's host tests: every vector of Doc/Plans/aptX-Spec.md section 14
 * (commit a943841c7), bit-exact: the input check values, the first 32
 * periods' words, the CRC-32s over 1024 and 11025 periods for silence,
 * sine and noise in both variants, and the state trace of 14.4; then the
 * streaming entry (any split of the input gives the same bytes), the
 * A2DP entries (spec 13), and the cost of a second of 48 kHz stereo.
 *
 * Clean-room record: written by an agent that did not read any aptX
 * implementation, from that document alone. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "aptx.h"
#include "aptxvectors.h"

static int failures, checks;

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d ", __FILE__, __LINE__); \
                           printf(__VA_ARGS__); printf("\n"); } } while (0)

#define FRAMES  44100u
#define PERIODS (FRAMES / 4)

enum { SILENCE, SINE, NOISE };
static const char *const signal_name[] = { "silence", "1 kHz sine", "white noise" };

static int32_t input[FRAMES * 2];

/* Spec 14.1. */
static void make_input(int sig, bool hd)
{
  uint32_t x = 1;

  for (unsigned n = 0; n < FRAMES; n++) {
    double th = 2 * M_PI * 1000.0 * n / 44100.0;
    switch (sig) {
    case SILENCE:
      input[2 * n] = input[2 * n + 1] = 0;
      break;
    case SINE:
      if (hd) {
        input[2 * n]     = (int32_t)lround(4000000.0 * sin(th));
        input[2 * n + 1] = (int32_t)lround(2000000.0 * cos(th));
      } else {
        input[2 * n]     = 256 * (int32_t)lround(16000.0 * sin(th));
        input[2 * n + 1] = 256 * (int32_t)lround(8000.0 * cos(th));
      }
      break;
    case NOISE:
      for (unsigned c = 0; c < 2; c++) {
        x = 1664525u * x + 1013904223u;
        int32_t v = hd ? (int32_t)(x >> 8) : (int32_t)(x >> 16);
        if (hd && v >= (1 << 23))
          v -= 1 << 24;
        if (!hd && v >= 32768)
          v -= 65536;
        input[2 * n + c] = hd ? v : 256 * v;
      }
      break;
    }
  }
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n)
{
  while (n--) {
    crc ^= *p++;
    for (unsigned k = 0; k < 8; k++)
      crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
  }
  return crc;
}

static uint8_t stream[PERIODS * 6];

static void encode_all(bool hd, aptx_coder_t **keep, unsigned stop)
{
  aptx_coder_t *c  = aptx_new(hd);
  unsigned      pb = aptx_period_bytes(c);

  for (unsigned p = 0; p < stop; p++)
    aptx_encode_period(c, input + 8 * p, stream + p * pb);
  if (keep != NULL)
    *keep = c;
  else
    aptx_free(c);
}

static uint32_t word_at(bool hd, unsigned p, unsigned ch)
{
  const uint8_t *b = stream + p * (hd ? 6 : 4) + ch * (hd ? 3 : 2);

  return hd ? (uint32_t)b[0] << 16 | (uint32_t)b[1] << 8 | b[2] : (uint32_t)b[0] << 8 | b[1];
}

static void vector(int sig, bool hd, const uint32_t *first32, uint32_t crc1024, uint32_t crcall)
{
  const char *var = hd ? "aptX HD" : "aptX";
  unsigned    pb  = hd ? 6 : 4, bad = 0;

  make_input(sig, hd);
  encode_all(hd, NULL, PERIODS);
  for (unsigned p = 0; p < 32; p++)
    for (unsigned ch = 0; ch < 2; ch++)
      if (word_at(hd, p, ch) != first32[2 * p + ch]) {
        if (bad++ < 4)
          printf("  %s %s period %u ch %u: %0*X, want %0*X\n", signal_name[sig], var, p, ch, hd ? 6 : 4,
                 word_at(hd, p, ch), hd ? 6 : 4, first32[2 * p + ch]);
      }
  CHECK(bad == 0, "%s, %s: the first 32 periods (%u words differ)", signal_name[sig], var, bad);

  uint32_t c1 = crc32_update(0xFFFFFFFFu, stream, 1024 * pb) ^ 0xFFFFFFFFu;
  uint32_t c2 = crc32_update(0xFFFFFFFFu, stream, PERIODS * pb) ^ 0xFFFFFFFFu;
  CHECK(c1 == crc1024, "%s, %s: CRC over 1024 periods %08X, want %08X", signal_name[sig], var, c1, crc1024);
  CHECK(c2 == crcall, "%s, %s: CRC over 11025 periods %08X, want %08X", signal_name[sig], var, c2, crcall);
  printf("%-12s %-8s first 32 %s, CRC 1024 %08X %s, CRC 11025 %08X %s\n", signal_name[sig], var,
         bad ? "DIFFER" : "match", c1, c1 == crc1024 ? "match" : "DIFFERS", c2, c2 == crcall ? "match" : "DIFFERS");
}

/* Spec 14.1's check values: the first eight frames. */
static void input_checks(void)
{
  static const int32_t want[4][16] = {
    { 0, 2048000, 581632, 2027264, 1151488, 1965312, 1697792, 1863680, 2210048, 1724416, 2677248, 1549824,
      3090432, 1344256, 3440640, 1111040 },
    { 0, 2000000, 567977, 1979735, 1124444, 1919350, 1658125, 1820070, 2158203, 1683906, 2614545, 1513618,
      3017903, 1312656, 3360104, 1085093 },
    { 3966976, 6195200, -8317440, -4951296, 847872, 6199296, -3779072, -7446016, 276480, -6052608, 4201728,
      7086080, -6867200, -2735872, 3943680, -321536 },
    { 3967065, 6195333, -8317439, -4951238, 847981, 6199489, -3778851, -7445921, 276710, -6052448, 4201872,
      7086323, -6867079, -2735800, 3943919, -321352 },
  };

  for (unsigned v = 0; v < 4; v++) {
    make_input(v < 2 ? SINE : NOISE, v & 1);
    CHECK(memcmp(input, want[v], sizeof want[v]) == 0, "input check values %u", v);
  }
}

/* Spec 14.4: u, D, c, eps, d, Q, F, P, Z, a1, a2 per band. */
typedef struct {
  unsigned period, ch;
  uint32_t v;
  unsigned parity;
  int32_t  row[4][11];
} trace_t;

static const trace_t traces[] = {
  { 0, 0, 0x00000000, 0, { { 0, 0, 63, 0, 0, 130, 522, 0, 0, 0, 0 },
                           { 0, 0, 7, 0, 0, 16, 521, 0, 0, 0, 0 },
                           { 0, 0, 1, 0, 0, 1, 136, 0, 0, 0, 0 },
                           { 0, 0, 3, 0, 0, 4, 262, 0, 0, 0, 0 } } },
  { 0, 1, 0x00000000, 0, { { 0, 0, 63, 0, 0, 130, 522, 0, 0, 0, 0 },
                           { 0, 0, 7, 0, 0, 16, 521, 0, 0, 0, 0 },
                           { 0, 0, 1, 0, 0, 1, 136, 0, 0, 0, 0 },
                           { 0, 0, 3, 0, 0, 4, 262, 0, 0, 0, 0 } } },
  { 1, 0, 0x00000F00, 0, { { 0, (int32_t)0xE6800000, 0, 0, 0, 122, 499, 0, 0, 0, 0 },
                           { 0, (int32_t)0xFF340000, 0, 0, 1, 15, 505, 0, 0, 49152, 32768 },
                           { 0, (int32_t)0x9FF9A000, 0, 0, 0, 1, 102, 0, 0, 0, 0 },
                           { 0, (int32_t)0x14FFCD00, -1, 0, -1, 3, 253, 0, 0, -49152, -32768 } } },
  { 1, 1, 0x00000F00, 0, { { -1, (int32_t)0xE6800000, -1, 0, -2, 122, 499, 0, 0, -49152, -32768 },
                           { -1, (int32_t)0xFF340000, 0, 0, 1, 15, 505, 0, 0, 49152, 32768 },
                           { 2, (int32_t)0x9FF9A000, 0, 0, 0, 1, 102, 0, 0, 0, 0 },
                           { 2, (int32_t)0x14FFCD00, 0, 0, 0, 3, 253, 0, 0, 0, 0 } } },
  { 100, 0, 0xDC884700, 1,
    { { 1457108, (int32_t)0x4D800000, 11, 269, 131817, 547584, 3603, 2364652, 1553892, 2255640, -985573 },
      { 56, (int32_t)0x626C0000, 0, 1, 36, 224, 1492, 12, 2, 775413, -172964 },
      { 96, (int32_t)0x13136000, -1, 1, -34, 189, 1939, 7, -3, 1811105, -449726 },
      { -30, (int32_t)0xA8989B00, -1, 2, -25, 90, 1413, 2, 1, -334273, 205105 } } },
  { 100, 1, 0x0EB90F00, 1,
    { { 1251584, (int32_t)0xA3800000, 14, 789, 97148, 347392, 3433, 619657, 277941, 2202559, -910150 },
      { -38, (int32_t)0xF51C0000, -1, 5, -40, 403, 1706, -4, 0, 439131, 272504 },
      { -30, (int32_t)0x4FA8E000, -1, 3, -17, 206, 1973, -34, -21, 981557, 60364 },
      { -20, (int32_t)0x5A7D4700, -1, 3, -8, 158, 1620, -17, -13, 185550, 332309 } } },
};

static void state_trace(void)
{
  static const char *const col[11] = { "u", "D", "c", "eps", "d", "Q", "F", "P", "Z", "a1", "a2" };
  unsigned bad = 0;

  make_input(SINE, false);
  for (unsigned i = 0; i < sizeof traces / sizeof traces[0]; i++) {
    const trace_t *t = &traces[i];
    aptx_coder_t  *c;
    uint32_t       v;
    unsigned       par;

    encode_all(false, &c, t->period + 1);
    for (unsigned b = 0; b < 4; b++) {
      aptx_band_trace_t got;
      aptx_trace(c, t->ch, b, &got, &v, &par);
      int32_t g[11] = { got.u, got.dither, got.code, got.err, got.diff, got.step, got.factor, got.pred,
                        got.zpred, got.a1, got.a2 };
      for (unsigned k = 0; k < 11; k++)
        if (g[k] != t->row[b][k]) {
          bad++;
          printf("  trace period %u ch %u band %u %s: %d, want %d\n", t->period, t->ch, b, col[k], g[k],
                 t->row[b][k]);
        }
    }
    if (v != t->v || par != t->parity) {
      bad++;
      printf("  trace period %u ch %u: V %08X pi %u, want %08X %u\n", t->period, t->ch, v, par, t->v, t->parity);
    }
    aptx_free(c);
  }
  CHECK(word_at(false, 100, 0) == 0xD80B && word_at(false, 100, 1) == 0xDF8E, "trace: period 100's words");
  CHECK(bad == 0, "state trace (%u values differ)", bad);
  printf("state trace (14.4, periods 0, 1, 100): %s\n", bad ? "DIFFERS" : "match");
}

/* The streaming entry from 16-bit PCM in uneven pieces, and with out
 * filling part way, gives the stream encode_period gives. */
static int16_t pcm16[FRAMES * 2];
static uint8_t chunked[PERIODS * 6];

static void streaming(bool hd)
{
  make_input(SINE, false);
  for (unsigned i = 0; i < FRAMES * 2; i++)
    pcm16[i] = (int16_t)(input[i] / 256);
  encode_all(hd, NULL, PERIODS);

  aptx_coder_t *c = aptx_new(hd);
  size_t        pos = 0, out = 0, pb = aptx_period_bytes(c);
  unsigned      step = 0;
  static const unsigned sizes[] = { 1, 2, 3, 5, 7, 128, 333, 4, 6, 1000 };
  while (pos < FRAMES) {
    size_t n = sizes[step % 10], room = (step % 3) ? 32 * pb : 3 * pb + 1, used = 0;
    if (n > FRAMES - pos)
      n = FRAMES - pos;
    if (room > sizeof chunked - out)
      room = sizeof chunked - out;
    out += aptx_encode16(c, pcm16 + 2 * pos, n, chunked + out, room, &used);
    pos += used;
    step++;
  }
  CHECK(out == PERIODS * pb && memcmp(chunked, stream, out) == 0, "streaming %s: same bytes in pieces",
        hd ? "aptX HD" : "aptX");
  aptx_free(c);
}

/* Spec 13: the A2DP entries. */
static void a2dp(void)
{
  uint8_t cfg[8];
  size_t  n;

  CHECK(aptx_vendor.vendor_id == 0x4F && aptx_vendor.codec_id == 1 && aptx_vendor.seid == A2DP_SEID_APTX,
        "aptX IDs");
  CHECK(aptx_hd_vendor.vendor_id == 0xD7 && aptx_hd_vendor.codec_id == 0x24 &&
        aptx_hd_vendor.seid == A2DP_SEID_APTX_HD, "aptX HD IDs");
  CHECK(aptx_vendor.caps_n == 1 && aptx_vendor.caps[0] == 0x32, "aptX capability &32");
  CHECK(aptx_hd_vendor.caps_n == 5 && aptx_hd_vendor.caps[0] == 0x32 && aptx_hd_vendor.caps[1] == 0 &&
        aptx_hd_vendor.caps[4] == 0, "aptX HD capability &32 0 0 0 0");

  static const uint8_t all[] = { 0xF3 }, only441[] = { 0x22 }, mono[] = { 0x31 }, slow[] = { 0xC2 };
  n = aptx_vendor.choose(all, 1, cfg, sizeof cfg);
  CHECK(n == 1 && cfg[0] == 0x22, "aptX: 44.1 kHz stereo chosen from everything (as SBC, LDAC)");
  static const uint8_t only48[] = { 0x12 };
  n = aptx_vendor.choose(only48, 1, cfg, sizeof cfg);
  CHECK(n == 1 && cfg[0] == 0x12, "aptX: 48 kHz chosen");
  n = aptx_vendor.choose(only441, 1, cfg, sizeof cfg);
  CHECK(n == 1 && cfg[0] == 0x22, "aptX: 44.1 kHz chosen");
  CHECK(aptx_vendor.choose(mono, 1, cfg, sizeof cfg) == 0, "aptX: a mono-only sink is not configured");
  CHECK(aptx_vendor.choose(slow, 1, cfg, sizeof cfg) == 0, "aptX: 16/32 kHz only is not configured");
  CHECK(aptx_vendor.choose(all, 0, cfg, sizeof cfg) == 0, "aptX: no octet, no configuration");
  static const uint8_t hdall[] = { 0x32, 0, 0, 0, 0 };
  n = aptx_hd_vendor.choose(hdall, 5, cfg, sizeof cfg);
  CHECK(n == 5 && cfg[0] == 0x22 && cfg[1] == 0 && cfg[4] == 0, "aptX HD: 44.1 kHz stereo and four zeros");
  CHECK(aptx_hd_vendor.choose(hdall, 1, cfg, sizeof cfg) == 0, "aptX HD: a short offer is refused");

  static const uint8_t c441[] = { 0x22 }, c48[] = { 0x12 }, two[] = { 0x32 };
  CHECK(aptx_vendor.rate_of(c441, 1) == 44100 && aptx_vendor.rate_of(c48, 1) == 48000 &&
        aptx_vendor.rate_of(two, 1) == 0, "aptX: rate of a configuration");

  /* open/encode/close: packets of whole periods within the MTU. */
  void   *e = aptx_vendor.open(c48, 1, 672);
  uint8_t pkt[1024];
  size_t  used = 0, sz;
  CHECK(e != NULL, "aptX opens");
  make_input(SINE, false);
  for (unsigned i = 0; i < FRAMES * 2; i++)
    pcm16[i] = (int16_t)(input[i] / 256);
  sz = aptx_vendor.encode(e, pcm16, 4096, pkt, sizeof pkt, &used);
  CHECK(sz > 0 && sz <= 672 && sz % 4 == 0, "aptX: a packet of whole periods within the MTU (%zu)", sz);
  aptx_vendor.close(e);
  e = aptx_hd_vendor.open(hdall, 5, 672);
  CHECK(e == NULL, "aptX HD: a configuration with two rates is refused");
  static const uint8_t hd48[] = { 0x12, 0, 0, 0, 0 };
  e = aptx_hd_vendor.open(hd48, 5, 672);
  CHECK(e != NULL, "aptX HD opens");
  sz = aptx_hd_vendor.encode(e, pcm16, 4096, pkt, sizeof pkt, &used);
  CHECK(sz > 0 && sz <= 672 && sz % 6 == 0, "aptX HD: a packet of whole periods within the MTU (%zu)", sz);
  aptx_hd_vendor.close(e);
}

/* The cost of a second of 48 kHz stereo. */
static void cost(bool hd)
{
  enum { SECONDS = 20 };
  aptx_coder_t   *c = aptx_new(hd);
  struct timespec a, b;
  size_t          used;
  static uint8_t  out[12000 * 6];

  make_input(NOISE, false);
  for (unsigned i = 0; i < FRAMES * 2; i++)
    pcm16[i] = (int16_t)(input[i] / 256);
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &a);
  for (unsigned s = 0; s < SECONDS; s++)
    aptx_encode16(c, pcm16, 44100, out, sizeof out, &used),
    aptx_encode16(c, pcm16, 3900, out, sizeof out, &used);
  clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &b);
  double ms = ((b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6) / SECONDS;
  printf("cost, %s: %.2f ms of host CPU per second of 48 kHz stereo (%.2f%% of a core)\n",
         hd ? "aptX HD" : "aptX", ms, ms / 10.0);
  aptx_free(c);
}

int main(void)
{
  static const uint32_t crc[6][2] = { { CRC_SILENCE_X }, { CRC_SILENCE_HD }, { CRC_SINE_X },
                                      { CRC_SINE_HD },   { CRC_NOISE_X },    { CRC_NOISE_HD } };
  static const uint32_t *const first[6] = { first32_silence_x, first32_silence_hd, first32_sine_x,
                                            first32_sine_hd,   first32_noise_x,   first32_noise_hd };

  input_checks();
  for (unsigned i = 0; i < 6; i++)
    vector((int)(i / 2), i & 1, first[i], crc[i][0], crc[i][1]);
  state_trace();
  streaming(false);
  streaming(true);
  a2dp();
  cost(false);
  cost(true);
  printf("aptxtest: %d checks, %d failures\n", checks, failures);
  return failures != 0;
}
