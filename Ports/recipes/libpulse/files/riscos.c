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

/* The SWIs libpulse uses: SharedSound's rate, and SoundControl's system
 * mixer for the one sink's volume and mute, so a program's volume slider
 * is the machine's volume (the same control as the volume keys and
 * Configure's), never a second one in front of it. */

#include <math.h>
#include "pulse.h"

#define SharedSound_SampleRate   (0x20000L | 0x4B446L)
#define SoundCtrl_SetMix         (0x20000L | 0x50001L)
#define SoundCtrl_GetMix         (0x20000L | 0x50002L)
#define MIXER_SYSTEM             0L
#define GAIN_FLOOR               (-96 * 16)   /* dB x 16: below this is silence */

/* A SWI with eight registers in and out, x10 the number (X form); the V
 * flag set means x0 is an error block.  Returns 0 or 1 for an error. */
int pa__swi(long number, long r[8])
{
  register long x0 __asm__("x0") = r[0];
  register long x1 __asm__("x1") = r[1];
  register long x2 __asm__("x2") = r[2];
  register long x3 __asm__("x3") = r[3];
  register long x4 __asm__("x4") = r[4];
  register long x5 __asm__("x5") = r[5];
  register long x6 __asm__("x6") = r[6];
  register long x7 __asm__("x7") = r[7];
  register long x10 __asm__("x10") = number;
  long nzcv;

  __asm__ volatile("svc #0\n\tmrs %9, nzcv"
                   : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x6),
                     "+r"(x7), "+r"(x10), "=r"(nzcv)
                   :
                   : "memory", "cc", "x8", "x9", "x11", "x12", "x13", "x14", "x15", "x16", "x17");
  r[0] = x0; r[1] = x1; r[2] = x2; r[3] = x3;
  r[4] = x4; r[5] = x5; r[6] = x6; r[7] = x7;
  return (int)((nzcv >> 28) & 1);
}

uint32_t pa__output_rate(void)
{
  long r[8] = { 0, 0 };

  if (pa__swi(SharedSound_SampleRate, r))
    return 0;
  return (uint32_t)((unsigned long)r[1] / 1024u);
}

int pa__system_volume(pa_volume_t *v, int *mute)
{
  long r[8] = { 0, MIXER_SYSTEM, 0 };

  if (pa__swi(SoundCtrl_GetMix, r))
    return -1;
  if (mute != NULL)
    *mute = (int)(r[3] & 1);
  if (v != NULL) {
    int gain = (int)r[4];
    *v = gain <= GAIN_FLOOR ? PA_VOLUME_MUTED : pa_sw_volume_from_dB(gain / 16.0);
    if (*v > PA_VOLUME_NORM)
      *v = PA_VOLUME_NORM;
  }
  return 0;
}

int pa__set_system_volume(pa_volume_t v, int mute, int set_volume, int set_mute)
{
  long r[8] = { 0, MIXER_SYSTEM, 0 };
  long gain, m;

  if (pa__swi(SoundCtrl_GetMix, r))
    return -1;
  m = r[3] & 1;
  gain = r[4];
  if (set_mute)
    m = mute ? 1 : 0;
  if (set_volume) {
    double db = pa_sw_volume_to_dB(v > PA_VOLUME_NORM ? PA_VOLUME_NORM : v);
    gain = isfinite(db) ? lround(db * 16.0) : GAIN_FLOOR;
    if (gain < GAIN_FLOOR)
      gain = GAIN_FLOOR;
    if (gain > 0)
      gain = 0;
  }
  r[0] = 0; r[1] = MIXER_SYSTEM; r[2] = 0; r[3] = m; r[4] = gain;
  return pa__swi(SoundCtrl_SetMix, r) ? -1 : 0;
}
