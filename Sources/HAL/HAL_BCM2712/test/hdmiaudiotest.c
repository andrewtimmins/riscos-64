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

/* hdmiaudiotest.c: c.hdmiaudio's N and CTS on this computer, against
 * memory standing in for the display block: from the HAL's own TMDS rate
 * when its display driver set the mode (display_tmds), set again at once
 * when the mode changes under playing sound (hdmiaudio_mode_changed), and
 * measured from the port's timings when the firmware has the port. */

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../c/hdmiaudio"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

board_t board;
static uint8_t mem_disp[DISP_SIZE], mem_hd[HD_SIZE], mem_dma[DMA40_SIZE];
static bool    hal_drives;
static uint32_t hal_khz;
static unsigned logs;

void hlog(const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  logs++;
  va_end(ap);
}

void HAL_CounterDelay(uint32_t us)
{
  /* Frames go by at 60 Hz while the measurement waits. */
  uint32_t *f = (uint32_t *)(mem_hd + frames_at[0]);
  *f += (uint32_t)((uint64_t)us * 60u / 1000000u);
}

bool display_tmds(unsigned which, uint32_t *khz, uint32_t *changes)
{
  *changes = 0;
  if (!hal_drives || which != 0)
    return false;
  *khz = hal_khz;
  return true;
}

static void *map(unsigned flags, uint64_t address, uint64_t size)
{
  (void)flags;
  (void)size;
  return address == PHYS_DISP ? (void *)mem_disp : address == PHYS_HD ? (void *)mem_hd : (void *)mem_dma;
}

static uint32_t reg(uint32_t at)
{
  uint32_t v;
  memcpy(&v, mem_disp + at, 4);
  return v;
}

static void set(uint8_t *m, uint32_t at, uint32_t v)
{
  memcpy(m + at, &v, 4);
}

int main(void)
{
  hal_hdmi_audio_t info;
  uint32_t         n, cts;

  hdmiaudio_n_cts(148500000u, 48000u, &n, &cts);
  CHECK(n == 6144u && cts == 148500u);
  hdmiaudio_n_cts(297000000u, 44100u, &n, &cts);
  CHECK(n == 5644u && cts == 296957u);     /* 297e6 x 5644 / 5644800, rounded down */

  hdmiaudio_start(map);
  set(mem_disp, core_at[0] + H_SCHEDULER_CONTROL, SCHED_MODE_HDMI | SCHED_HDMI_ACTIVE);
  memset(&info, 0, sizeof info);
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_INFO, (uintptr_t)&info, 0) == 1 && port == 0);
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_STARTUP, 0, 0) == 1);

  /* The HAL drives HDMI 0 at 1080p60: N and CTS from its rate, nothing measured. */
  hal_drives = true;
  hal_khz = 148500u;
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_PREPARE, 48000u, 2u) == 1);
  CHECK(reg(core_at[0] + H_CRP_CFG) == (CRP_EXTERNAL_CTS | 6144u));
  CHECK(reg(core_at[0] + H_CTS_0) == 148500u && reg(core_at[0] + H_CTS_1) == 148500u);
  CHECK(*(uint32_t *)(mem_hd + frames_at[0]) == 0);   /* no 200 ms wait */

  /* A mode change to 4K30 (297 MHz) while playing: CTS follows at once. */
  hal_khz = 297000u;
  hdmiaudio_mode_changed(0, 297000u);
  CHECK(reg(core_at[0] + H_CTS_0) == 297000u && reg(core_at[0] + H_CTS_1) == 297000u);
  CHECK(reg(core_at[0] + H_CRP_CFG) == (CRP_EXTERNAL_CTS | 6144u));

  /* HDMI 1's change leaves HDMI 0 alone. */
  hdmiaudio_mode_changed(1, 74250u);
  CHECK(reg(core_at[0] + H_CTS_0) == 297000u);

  /* Stopped: a change writes nothing; the next Prepare reads the new rate. */
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_SHUTDOWN, 0, 0) == 1);
  hdmiaudio_mode_changed(0, 74250u);
  CHECK(reg(core_at[0] + H_CTS_0) == 297000u);
  hal_khz = 74250u;
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_STARTUP, 0, 0) == 1);
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_PREPARE, 48000u, 2u) == 1);
  CHECK(reg(core_at[0] + H_CTS_0) == 74250u);

  /* The firmware has the port: measured from 1080p60's totals as before. */
  hal_drives = false;
  set(mem_disp, core_at[0] + H_HORZA, 1920u);
  set(mem_disp, core_at[0] + H_HORZB, 88u | 192u << 16);
  set(mem_disp, core_at[0] + H_VERTA0, 1080u | 4u << 16 | 5u << 24);
  set(mem_disp, core_at[0] + H_VERTB0, 36u);
  CHECK(HAL_HDMIAudio(HAL_HDMI_AUDIO_PREPARE, 48000u, 2u) == 1);
  CHECK(reg(core_at[0] + H_CTS_0) == 148500u);

  printf("hdmiaudiotest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
