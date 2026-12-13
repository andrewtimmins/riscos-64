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

/* platform.c: what mbedTLS asks of the system, for RiscOS-64's modules
 * (riscos64_config.h): entropy, the time, and mutexes. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fcntl.h"
#include "kernel.h"
#include "unistd.h"
#include "swis.h"
#include "string.h"
#include "threads.h"
#include "time.h"

#include "mbedtls/entropy.h"
#include "mbedtls/platform_time.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/threading.h"
#include "psa/crypto.h"

#include "mbedtls_riscos64.h"

#define HAL_RANDOM 135L                /* EntryNo_HAL_Random (h.halapi) */

/* The HAL's generator first, taking what it gives (an RNG200 hands over
 * what its FIFO holds, often fewer than asked: 12/12/2026 on the Pi 5,
 * AcornSSL would not start, "no random source", because a short answer
 * was taken as none), asked again while it keeps giving.  What it cannot
 * give comes from the kernel's /dev/urandom (Kernel c.random: ChaCha20
 * seeded from the HAL where there is one, from timing jitter where there
 * is not), so every board has a source. */
static bool from_urandom(unsigned char *out, size_t length)
{
  int    fd = open("/dev/urandom", O_RDONLY);
  size_t done = 0;

  if (fd < 0)
    return false;
  while (done < length) {
    ssize_t n = read(fd, out + done, length - done);
    if (n <= 0)
      break;
    done += (size_t)n;
  }
  (void)close(fd);
  return done == length;
}

bool mbedtls_riscos64_random(unsigned char *out, size_t length)
{
  uint32_t words[8];
  size_t   done = 0;
  unsigned dry = 0;

  while (done < length && dry < 20u) {
    long   got = 0;
    size_t want = (length - done + 3u) / 4u, take;

    if (want > 8u)
      want = 8u;
    if (_swix(OS_Hardware, _INR(0, 1) | _INR(8, 9) | _OUT(0), words, (long)want, 0L, HAL_RANDOM,
              &got) != NULL || got <= 0) {
      dry++;
      continue;
    }
    if ((size_t)got > want)
      got = (long)want;
    take = (size_t)got * 4u;
    if (take > length - done)
      take = length - done;
    memcpy(out + done, words, take);
    done += take;
    dry = 0;
  }
  memset(words, 0, sizeof words);
  return done == length || from_urandom(out + done, length - done);
}

/* MBEDTLS_ENTROPY_HARDWARE_ALT: the HAL's generator, a strong source. */
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen);
int mbedtls_hardware_poll(void *data, unsigned char *output, size_t len, size_t *olen)
{
  (void)data;
  *olen = 0;
  if (!mbedtls_riscos64_random(output, len))
    return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
  *olen = len;
  return 0;
}

/* MBEDTLS_PLATFORM_MS_TIME_ALT: milliseconds from the monotonic clock
 * (centiseconds), for TLS 1.3's ticket ages. */
mbedtls_ms_time_t mbedtls_ms_time(void)
{
  unsigned long cs = 0;

  (void)_swix(OS_ReadMonotonicTime, _OUT(0), &cs);
  return (mbedtls_ms_time_t)cs * 10;
}

/* MBEDTLS_PLATFORM_GMTIME_R_ALT: UTC from seconds since 1970 (the civil
 * calendar from a day count, valid for every date a certificate has). */
struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *tt, struct tm *tm_buf)
{
  int64_t  t = (int64_t)*tt, days = t / 86400, secs = t % 86400;
  int64_t  era, doe, yoe, doy, mp, y;
  unsigned d, m;

  if (secs < 0) {
    secs += 86400;
    days--;
  }
  memset(tm_buf, 0, sizeof *tm_buf);
  tm_buf->tm_hour = (int)(secs / 3600);
  tm_buf->tm_min = (int)(secs / 60 % 60);
  tm_buf->tm_sec = (int)(secs % 60);
  tm_buf->tm_wday = (int)((days % 7 + 11) % 7);     /* 1/1/1970 was a Thursday */
  days += 719468;
  era = (days >= 0 ? days : days - 146096) / 146097;
  doe = days - era * 146097;
  yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = yoe + era * 400;
  doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  mp = (5 * doy + 2) / 153;
  d = (unsigned)(doy - (153 * mp + 2) / 5 + 1);
  m = (unsigned)(mp < 10 ? mp + 3 : mp - 9);
  if (m <= 2)
    y++;
  tm_buf->tm_year = (int)(y - 1900);
  tm_buf->tm_mon = (int)m - 1;
  tm_buf->tm_mday = (int)d;
  return tm_buf;
}

/* MBEDTLS_THREADING_ALT */
static void r_init(mbedtls_threading_mutex_t *m)
{
  m->is_valid = mtx_init(&m->m, mtx_plain) == thrd_success;
}

static void r_free(mbedtls_threading_mutex_t *m)
{
  if (m->is_valid)
    mtx_destroy(&m->m);
  m->is_valid = 0;
}

static int r_lock(mbedtls_threading_mutex_t *m)
{
  if (!m->is_valid)
    return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
  return mtx_lock(&m->m) == thrd_success ? 0 : MBEDTLS_ERR_THREADING_MUTEX_ERROR;
}

static int r_unlock(mbedtls_threading_mutex_t *m)
{
  if (!m->is_valid)
    return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA;
  return mtx_unlock(&m->m) == thrd_success ? 0 : MBEDTLS_ERR_THREADING_MUTEX_ERROR;
}

bool mbedtls_riscos64_init(void)
{
  mbedtls_threading_set_alt(r_init, r_free, r_lock, r_unlock);
  return psa_crypto_init() == PSA_SUCCESS;
}

void mbedtls_riscos64_final(void)
{
  mbedtls_psa_crypto_free();
  mbedtls_threading_free_alt();
}
