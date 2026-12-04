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

/* sirec: a recording from SoundStream's input, to prove samples come in
 * (Doc.Plans.AudioInput 7).
 *
 *   sirec [-r rate] [-d device] [-f hz] seconds file.wav
 *   sirec -play file.wav
 *
 * The first records from the default input (or device number) at rate
 * (default the device's) to a 16-bit stereo WAV and prints, per channel,
 * the RMS and peak in dBFS and the amplitude at hz (default 1000) by
 * Goertzel, with the stream's counts.  The second plays a WAV of 16-bit
 * stereo back through SoundStream.  Built with the SDK:
 *   aarch64-elf-gcc -B$SDK/ -specs=riscos64.specs -O2 -o sirec sirec.c -lm */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { long r[8]; } regs_t;

static int swi(long number, regs_t *r)
{
  register long x0 __asm__("x0") = r->r[0];
  register long x1 __asm__("x1") = r->r[1];
  register long x2 __asm__("x2") = r->r[2];
  register long x3 __asm__("x3") = r->r[3];
  register long x4 __asm__("x4") = r->r[4];
  register long x5 __asm__("x5") = r->r[5];
  register long x6 __asm__("x6") = r->r[6];
  register long x7 __asm__("x7") = r->r[7];
  register long x10 __asm__("x10") = number | 0x20000;
  long nzcv;

  __asm__ volatile("svc #0\n\tmrs %9, nzcv"
                   : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x6),
                     "+r"(x7), "+r"(x10), "=r"(nzcv)
                   :
                   : "x8", "x9", "memory", "cc");
  r->r[0] = x0; r->r[1] = x1; r->r[2] = x2; r->r[3] = x3;
  r->r[4] = x4; r->r[5] = x5; r->r[6] = x6; r->r[7] = x7;
  return (nzcv & (1L << 28)) ? -1 : 0;
}

#define SoundStream_Open      0x81EC0
#define SoundStream_Close     0x81EC1
#define SoundStream_Write     0x81EC2
#define SoundStream_Info      0x81EC3
#define SoundStream_OpenInput 0x81EC4
#define SoundStream_Read      0x81EC5

static void le32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void le16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }

static void wav_header(uint8_t h[44], uint32_t rate, uint32_t bytes)
{
  memcpy(h, "RIFF", 4);
  le32(h + 4, 36 + bytes);
  memcpy(h + 8, "WAVEfmt ", 8);
  le32(h + 16, 16);
  le16(h + 20, 1);
  le16(h + 22, 2);
  le32(h + 24, rate);
  le32(h + 28, rate * 4);
  le16(h + 32, 4);
  le16(h + 34, 16);
  memcpy(h + 36, "data", 4);
  le32(h + 40, bytes);
}

static double goertzel(const int16_t *x, unsigned n, unsigned stride, double f, double rate)
{
  double k = 2.0 * cos(2.0 * M_PI * f / rate), s1 = 0, s2 = 0;
  for (unsigned i = 0; i < n; i++) {
    double s = x[i * stride] + k * s1 - s2;
    s2 = s1;
    s1 = s;
  }
  return sqrt(fabs(s1 * s1 + s2 * s2 - k * s1 * s2)) / (n / 2.0);
}

static double db(double v)
{
  return v > 0 ? 20.0 * log10(v / 32768.0) : -999.0;
}

static int play(const char *file)
{
  FILE    *f = fopen(file, "rb");
  uint8_t  h[44];
  uint32_t rate;
  regs_t   r = { { 0 } };
  static int16_t buf[4096 * 2];
  size_t   n;

  if (f == NULL || fread(h, 1, 44, f) != 44 || memcmp(h, "RIFF", 4) != 0) {
    fprintf(stderr, "sirec: %s is not a WAV\n", file);
    return 1;
  }
  rate = h[24] | h[25] << 8 | h[26] << 16 | (uint32_t)h[27] << 24;
  r.r[1] = rate;
  r.r[2] = (long)"sirec";
  r.r[3] = 8192;
  if (swi(SoundStream_Open, &r) != 0) {
    fprintf(stderr, "sirec: SoundStream_Open: %s\n", (char *)r.r[0] + 4);
    return 1;
  }
  long handle = r.r[0];
  while ((n = fread(buf, 4, 4096, f)) > 0) {
    regs_t w = { { handle, (long)buf, (long)(n * 4), 1 } };
    if (swi(SoundStream_Write, &w) != 0)
      break;
  }
  regs_t c = { { handle, 0 } };
  (void)swi(SoundStream_Close, &c);
  fclose(f);
  printf("sirec: played %s at %u Hz\n", file, (unsigned)rate);
  return 0;
}

int main(int argc, char **argv)
{
  long     rate = 0, device = -1;
  double   hz = 1000.0, secs;
  int      a = 1;
  regs_t   r = { { 0 } };
  int16_t *data;
  uint32_t frames, got = 0;
  FILE    *f;
  uint8_t  h[44];

  if (argc == 3 && strcmp(argv[1], "-play") == 0)
    return play(argv[2]);
  while (a < argc - 2 && argv[a][0] == '-') {
    if (strcmp(argv[a], "-r") == 0)
      rate = strtol(argv[a + 1], NULL, 10);
    else if (strcmp(argv[a], "-d") == 0)
      device = strtol(argv[a + 1], NULL, 10);
    else if (strcmp(argv[a], "-f") == 0)
      hz = strtod(argv[a + 1], NULL);
    a += 2;
  }
  if (argc - a != 2) {
    fprintf(stderr, "usage: sirec [-r rate] [-d device] [-f hz] seconds file.wav | -play file.wav\n");
    return 2;
  }
  secs = strtod(argv[a], NULL);
  r.r[0] = device >= 0 ? 1 : 0;
  r.r[1] = rate;
  r.r[2] = (long)"sirec";
  r.r[3] = 4096;
  r.r[4] = device;
  if (swi(SoundStream_OpenInput, &r) != 0) {
    fprintf(stderr, "sirec: SoundStream_OpenInput: %s\n", (char *)r.r[0] + 4);
    return 1;
  }
  long handle = r.r[0];
  rate = r.r[1];
  printf("sirec: device %ld at %ld Hz, recording at %ld Hz, ring %ld bytes\n", r.r[4] & 0xFF,
         r.r[3], rate, r.r[2]);
  frames = (uint32_t)(secs * rate);
  data = malloc((size_t)frames * 4);
  if (data == NULL)
    return 1;
  while (got < frames) {
    regs_t rd = { { handle, (long)(data + got * 2), (long)((frames - got) * 4), 1 } };
    if (swi(SoundStream_Read, &rd) != 0) {
      fprintf(stderr, "sirec: SoundStream_Read: %s\n", (char *)rd.r[0] + 4);
      break;
    }
    got += (uint32_t)rd.r[2] / 4;
  }
  regs_t in = { { handle } };
  (void)swi(SoundStream_Info, &in);
  printf("sirec: %u frames read; overruns %ld\n", (unsigned)got, in.r[3]);
  regs_t c = { { handle, 0 } };
  (void)swi(SoundStream_Close, &c);
  /* The first 100 ms left out of the figures: the ADC settling. */
  uint32_t skip = (uint32_t)(rate / 10) < got ? (uint32_t)(rate / 10) : 0, n = got - skip;
  for (int ch = 0; ch < 2; ch++) {
    double sum = 0, mean = 0, peak = 0;
    for (uint32_t i = skip; i < got; i++)
      mean += data[i * 2 + ch];
    mean /= n ? n : 1;
    for (uint32_t i = skip; i < got; i++) {
      double v = data[i * 2 + ch] - mean;
      sum += v * v;
      if (fabs(v) > peak)
        peak = fabs(v);
    }
    double rms = n ? sqrt(sum / n) : 0;
    double g = n ? goertzel(data + skip * 2 + ch, n, 2, hz, (double)rate) : 0;
    printf("sirec: %s: RMS %.1f (%.1f dBFS), peak %.0f (%.1f dBFS), DC %.1f; at %.0f Hz %.1f (%.1f dBFS)\n",
           ch == 0 ? "left " : "right", rms, db(rms), peak, db(peak), mean, hz, g, db(g));
  }
  f = fopen(argv[a + 1], "wb");
  if (f != NULL) {
    wav_header(h, (uint32_t)rate, got * 4);
    fwrite(h, 1, 44, f);
    fwrite(data, 4, got, f);
    fclose(f);
    printf("sirec: wrote %s\n", argv[a + 1]);
  }
  return 0;
}
