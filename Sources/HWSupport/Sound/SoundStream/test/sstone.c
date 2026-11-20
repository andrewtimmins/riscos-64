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

/* sstone: a quiet tone through the sound path, to prove samples flow
 * (Doc.Plans.Audio 5).
 *
 *   sstone [-sdl] [hz [seconds [amplitude]]]
 *
 * defaults 440 Hz, 2 s, amplitude 2000 of 32767 (about -24 dBFS).  Without
 * -sdl it writes to SoundStream directly (the module alone); with -sdl it
 * plays through SDL2's audio (the riscos driver), as a game does.  It
 * prints the stream's counts (SoundStream_Info) before closing, and the
 * driver SDL chose.  Built on the host with the SDK (CLib work/sdk):
 *   aarch64-elf-gcc -B$SDK/ -specs=riscos64.specs -O2 -o sstone sstone.c -lm
 * and with SDL, from the sdl2-dev package unpacked at $ROOT:
 *   ... -DUSE_SDL -I$ROOT/usr/include/SDL2 sstone.c -L$ROOT/usr/lib -lSDL2
 *       -lwayland-egl -lwayland-client -lwayland-cursor -lxkbcommon -lffi -lm */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef USE_SDL
#include <SDL.h>
#endif

typedef struct { long r[6]; } regs_t;

/* A SWI (Doc.Interface.ABI): SVC #0, the number in X10; V set: X0 is an
 * error block. */
static int swi(long number, regs_t *r)
{
  register long x0 __asm__("x0") = r->r[0];
  register long x1 __asm__("x1") = r->r[1];
  register long x2 __asm__("x2") = r->r[2];
  register long x3 __asm__("x3") = r->r[3];
  register long x4 __asm__("x4") = r->r[4];
  register long x5 __asm__("x5") = r->r[5];
  register long x10 __asm__("x10") = number | 0x20000;
  long nzcv;

  __asm__ volatile("svc #0\n\tmrs %7, nzcv"
                   : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x10),
                     "=r"(nzcv)
                   :
                   : "x6", "x7", "x8", "x9", "memory", "cc");
  r->r[0] = x0; r->r[1] = x1; r->r[2] = x2; r->r[3] = x3; r->r[4] = x4; r->r[5] = x5;
  return (nzcv & (1L << 28)) ? -1 : 0;
}

#define SoundStream_Open  0x81EC0
#define SoundStream_Close 0x81EC1
#define SoundStream_Write 0x81EC2
#define SoundStream_Info  0x81EC3

static double phase, step;
static int amplitude = 2000;

static void make(int16_t *out, int frames)
{
  for (int i = 0; i < frames; i++) {
    int16_t v = (int16_t)(amplitude * sin(phase));
    out[2 * i] = v;
    out[2 * i + 1] = v;
    phase += step;
    if (phase > 2 * M_PI)
      phase -= 2 * M_PI;
  }
}

#ifdef USE_SDL
static void callback(void *user, Uint8 *stream, int len)
{
  (void)user;
  make((int16_t *)stream, len / 4);
}
#endif

int main(int argc, char **argv)
{
  int use_sdl = 0, a = 1;
  double hz = 440, seconds = 2;

  if (a < argc && strcmp(argv[a], "-sdl") == 0) {
    use_sdl = 1;
    a++;
  }
  if (a < argc) hz = atof(argv[a++]);
  if (a < argc) seconds = atof(argv[a++]);
  if (a < argc) amplitude = atoi(argv[a++]);

  if (!use_sdl) {
    regs_t r = { { 0, 0, (long)"sstone", 2048, 0, 0 } };
    long handle, rate, total, done = 0;
    int16_t buf[512 * 2];

    if (swi(SoundStream_Open, &r) != 0) {
      fprintf(stderr, "sstone: SoundStream_Open: %s\n", (char *)(r.r[0] + 4));
      return 1;
    }
    handle = r.r[0];
    rate = r.r[1];
    printf("sstone: stream %lx at %ld Hz, ring %ld bytes, output %ld Hz\n", handle, rate,
           r.r[2], r.r[3]);
    step = 2 * M_PI * hz / rate;
    total = (long)(seconds * rate);
    while (done < total) {
      int n = total - done < 512 ? (int)(total - done) : 512;
      regs_t w = { { handle, (long)buf, n * 4, 1, 0, 0 } };
      make(buf, n);
      if (swi(SoundStream_Write, &w) != 0) {
        fprintf(stderr, "sstone: SoundStream_Write: %s\n", (char *)(w.r[0] + 4));
        return 1;
      }
      done += w.r[2] / 4;
    }
    {
      regs_t i = { { handle, 0, 0, 0, 0, 0 } };
      if (swi(SoundStream_Info, &i) == 0)
        printf("sstone: wrote %ld frames; queued %ld bytes, underruns %ld, played %ld bytes\n",
               done, i.r[1], i.r[3], i.r[4]);
    }
    {
      regs_t c = { { handle, 0, 0, 0, 0, 0 } };
      (void)swi(SoundStream_Close, &c);
    }
    return 0;
  }
#ifdef USE_SDL
  {
    SDL_AudioSpec want, have;
    SDL_AudioDeviceID dev;

    if (SDL_Init(SDL_INIT_AUDIO) != 0) {
      fprintf(stderr, "sstone: SDL_Init: %s\n", SDL_GetError());
      return 1;
    }
    SDL_zero(want);
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = callback;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (dev == 0) {
      fprintf(stderr, "sstone: SDL_OpenAudioDevice: %s\n", SDL_GetError());
      return 1;
    }
    printf("sstone: SDL driver %s, %d Hz, %d channels, %d samples\n",
           SDL_GetCurrentAudioDriver(), have.freq, have.channels, have.samples);
    step = 2 * M_PI * hz / have.freq;
    SDL_PauseAudioDevice(dev, 0);
    SDL_Delay((Uint32)(seconds * 1000));
    SDL_CloseAudioDevice(dev);
    SDL_Quit();
    printf("sstone: done\n");
  }
#else
  fprintf(stderr, "sstone: built without SDL\n");
#endif
  return 0;
}
