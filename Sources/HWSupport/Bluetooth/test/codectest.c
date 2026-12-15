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

/* The codecs' host tests (Doc.Plans.BluetoothFull 5.2, 5.3): c.ldacenc
 * over the vendored libldac, and (when it is in) c.lc3codec over liblc3.
 * There is no Apache LDAC decoder, so LDAC is checked by what the
 * transport sees: every packet within the MTU, made of whole frames that
 * each start with LDAC's syncword &AA and are the same length, and the
 * bit rate each quality should give. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ldacenc.h"
#ifdef WITH_LC3
#include "lc3codec.h"
#endif

static int failures, checks;

#define CHECK(c, what) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, what); } } while (0)

static int16_t pcm[48000 * 2];

static void tone(unsigned hz)
{
  for (unsigned i = 0; i < hz; i++) {
    double t = (double)i / hz;
    pcm[2 * i] = (int16_t)(14000.0 * sin(2 * M_PI * 1000.0 * t) + 2000.0 * sin(2 * M_PI * 9000.0 * t));
    pcm[2 * i + 1] = (int16_t)(12000.0 * sin(2 * M_PI * 440.0 * t));
  }
}

/* A second of stereo through the encoder: packets, bytes, worst cases. */
static void ldac_second(uint8_t freq, unsigned hz, unsigned quality, unsigned mtu, unsigned expect_kbps,
                        const char *what)
{
  static uint8_t out[1100];
  unsigned       packets = 0, bytes = 0, bad_sync = 0, too_big = 0, uneven = 0, frames_total = 0;
  char           line[160];

  CHECK(ldacenc_open(freq, LDAC_MODE_STEREO, mtu, quality), "LDAC: the encoder opens");
  for (unsigned i = 0; i + LDAC_BLOCK <= hz; i += LDAC_BLOCK) {
    unsigned nf = 0;
    int      n = ldacenc_encode(pcm + 2 * i, out, sizeof out, &nf);
    if (n < 0) {
      CHECK(0, "LDAC: encode never fails");
      break;
    }
    if (n == 0)
      continue;
    packets++;
    bytes += (unsigned)n;
    frames_total += nf;
    if ((unsigned)n > mtu - 18u)
      too_big++;
    if (nf == 0 || nf > 15 || (unsigned)n % nf != 0) {
      uneven++;
      continue;
    }
    for (unsigned f = 0; f < nf; f++)
      if (out[f * ((unsigned)n / nf)] != 0xAA)
        bad_sync++;
  }
  printf("LDAC %s: %u packets, %u frames, %u bytes in a second: %u kbit/s (library says %u)\n", what, packets,
         frames_total, bytes, bytes * 8u / 1000u, ldacenc_kbps());
  snprintf(line, sizeof line, "LDAC %s: packets within the MTU less 18 bytes of headers", what);
  CHECK(packets > 0 && too_big == 0, line);
  snprintf(line, sizeof line, "LDAC %s: whole frames, 1 to 15 a packet, every one starting &AA", what);
  CHECK(uneven == 0 && bad_sync == 0, line);
  snprintf(line, sizeof line, "LDAC %s: about %u kbit/s", what, expect_kbps);
  CHECK(bytes * 8u / 1000u > expect_kbps * 85u / 100u && bytes * 8u / 1000u < expect_kbps * 110u / 100u, line);
  ldacenc_close();
}

static void test_ldac(void)
{
  static const uint8_t info[] = { 0x2D, 0x01, 0x00, 0x00, 0xAA, 0x00, 0x30, 0x07 };
  static const uint8_t aptx[] = { 0x4F, 0x00, 0x00, 0x00, 0x01, 0x00, 0x30, 0x07 };

  CHECK(ldacenc_is_ldac(info, sizeof info), "LDAC: Sony's vendor ID &0000012D and codec ID &00AA, little-endian");
  CHECK(!ldacenc_is_ldac(aptx, sizeof aptx), "LDAC: another vendor's codec is not LDAC");
  CHECK(!ldacenc_is_ldac(info, 6), "LDAC: too short is not LDAC");
  CHECK(ldacenc_rate_of(LDAC_FREQ_44100) == 44100 && ldacenc_rate_of(LDAC_FREQ_96000) == 96000 &&
        ldacenc_rate_of(0x30) == 0, "LDAC: one frequency bit to its rate, two bits none");
  CHECK(!ldacenc_open(LDAC_FREQ_44100, LDAC_MODE_STEREO, 600, AUDIO_LDAC_990),
        "LDAC: a transport MTU under 679 is refused (LDACBT_MTU_REQUIRED)");
  tone(44100);
  /* the library's own table (ldacBT.h): 909, 606 and 303 kbit/s at 44.1 kHz */
  ldac_second(LDAC_FREQ_44100, 44100, AUDIO_LDAC_990, 895, 909, "44.1 kHz 990");
  ldac_second(LDAC_FREQ_44100, 44100, AUDIO_LDAC_660, 895, 606, "44.1 kHz 660");
  ldac_second(LDAC_FREQ_44100, 44100, AUDIO_LDAC_330, 895, 303, "44.1 kHz 330");
  tone(48000);
  ldac_second(LDAC_FREQ_48000, 48000, AUDIO_LDAC_990, 1005, 990, "48 kHz 990");
  /* Adaptive: starts at 660; a full queue moves it down */
  CHECK(ldacenc_open(LDAC_FREQ_48000, LDAC_MODE_STEREO, 1005, AUDIO_LDAC_ADAPTIVE), "LDAC Adaptive: opens");
  {
    unsigned first = ldacenc_kbps(), later;
    static uint8_t out[1100];
    for (unsigned k = 0; k < 400; k++) {
      unsigned nf;
      (void)ldacenc_encode(pcm + 2 * ((k * LDAC_BLOCK) % 40000u), out, sizeof out, &nf);
      ldacenc_queue(8, 6);
    }
    later = ldacenc_kbps();
    printf("LDAC Adaptive: %u kbit/s at the start, %u after the queue stayed full\n", first, later);
    CHECK(first == 660 && later < first, "LDAC Adaptive: 660 at the start, lower when the queue stays full");
  }
  ldacenc_close();
}

#ifdef WITH_LC3
/* LC3: a round trip per channel, the best lag, signal to noise; at BAP's
 * 48_4 (10 ms, 48 kHz, 120 octets, 96 kbit/s) and 16_2 (10 ms, 16 kHz,
 * 40 octets), and 7.5 ms at 24 kHz; and a lost frame concealed. */
static double lc3_trip(unsigned dt_us, unsigned hz, unsigned octets)
{
  static int16_t out[48000 * 2];
  lc3codec_t    *e = lc3codec_encoder(dt_us, hz), *d = lc3codec_decoder(dt_us, hz);
  unsigned       per = lc3codec_samples(e), frames = 0;
  uint8_t        frame[400];
  double         best = -100;

  tone(hz);
  if (e == NULL || d == NULL || per == 0)
    return -100;
  memset(out, 0, sizeof out);
  for (unsigned i = 0; i + per <= hz; i += per, frames++)
    for (unsigned ch = 0; ch < 2; ch++) {
      if (lc3codec_encode(e, pcm + 2 * i + ch, 2, octets, frame) != 0 ||
          lc3codec_decode(d, frame, octets, out + 2 * i + ch, 2) != 0)
        return -100;
    }
  /* one coder each way for both channels is wrong for real streams (the
   * state is per channel); here the left is judged, coded alone below */
  lc3codec_free(e);
  lc3codec_free(d);
  e = lc3codec_encoder(dt_us, hz);
  d = lc3codec_decoder(dt_us, hz);
  for (unsigned i = 0; i + per <= hz; i += per) {
    (void)lc3codec_encode(e, pcm + 2 * i, 2, octets, frame);
    (void)lc3codec_decode(d, frame, octets, out + 2 * i, 2);
  }
  for (unsigned lag = 0; lag < 400; lag++) {
    double sig = 0, noise = 0;
    for (unsigned i = hz / 10; i + lag + hz / 10 < hz; i++) {
      double a = pcm[2 * i], b = out[2 * (i + lag)];
      sig += a * a;
      noise += (a - b) * (a - b);
    }
    if (noise > 0 && 10 * log10(sig / noise) > best)
      best = 10 * log10(sig / noise);
  }
  {
    int16_t lost[480];
    CHECK(lc3codec_decode(d, NULL, octets, lost, 1) == 0, "LC3: a lost frame is concealed (PLC)");
  }
  lc3codec_free(e);
  lc3codec_free(d);
  (void)frames;
  return best;
}

static void test_lc3(void)
{
  double a, b, c;
  CHECK(lc3codec_octets(10000, 96000) == 120 && lc3codec_octets(10000, 32000) == 40 &&
        lc3codec_octets(7500, 64000) == 60, "LC3: octets for a bit rate (10 ms 96k 120, 32k 40; 7.5 ms 64k 60)");
  a = lc3_trip(10000, 48000, 120);
  b = lc3_trip(10000, 16000, 40);
  c = lc3_trip(7500, 24000, 60);
  printf("LC3: round trip SNR 48 kHz/10 ms/120 octets %.1f dB, 16 kHz/10 ms/40 %.1f dB, 24 kHz/7.5 ms/60 %.1f dB\n", a, b, c);
  CHECK(a > 20.0, "LC3: 48 kHz 96 kbit/s round trip above 20 dB");
  CHECK(b > 12.0, "LC3: 16 kHz 32 kbit/s round trip above 12 dB");
  CHECK(c > 15.0, "LC3: 24 kHz 7.5 ms 64 kbit/s round trip above 15 dB");
}
#endif

int main(void)
{
  test_ldac();
#ifdef WITH_LC3
  test_lc3();
#endif
  printf("Codec host tests: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
