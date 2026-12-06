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

/* phonestest.c: the ADB module's phones remembered (HWSupport.ADB
 * c.adbfind, <Boot$ChoicesRW>.ADB.Phones) on this computer, OS_File
 * answered from a directory here: what a connect writes is what
 * ADB_Connect 0 and the no-port search read after a reboot (the module
 * keeps nothing of it in memory, so a fresh read is a reboot's).
 * 05/12/2026: after a reboot "No phone has been connected over the
 * network yet", a phone connected with its port never having been
 * written. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "../../../../HWSupport/ADB/c/adbfind"

static char dir[256];
static int  failed, checks, written, fail_writes;

static void path_of(const char *riscos, char *out, size_t size)
{
  const char *leaf = strrchr(riscos, '.');

  snprintf(out, size, "%s/%s", dir, leaf != NULL ? leaf + 1 : riscos);
}

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror e = { 0x20E00 + 2, "No such file" };
  long    in[10] = { 0 };
  long   *out[10] = { NULL };
  va_list ap;
  char    p[400];

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      in[i] = va_arg(ap, long);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i)))
      out[i] = va_arg(ap, long *);
  va_end(ap);
  if (swi != OS_File)
    return &e;                           /* no Resolver, no sockets here */
  path_of((const char *)in[1], p, sizeof p);
  switch (in[0]) {
  case 8:                                /* a directory: this one */
    return NULL;
  case 10: {                             /* save */
    FILE *f;
    if (fail_writes)
      return &e;
    if ((f = fopen(p, "wb")) == NULL)
      return &e;
    fwrite((const void *)in[4], 1, (size_t)(in[5] - in[4]), f);
    fclose(f);
    written++;
    return NULL;
  }
  case 16: {                             /* load at R2 */
    FILE *f = fopen(p, "rb");
    long  n;
    if (f == NULL)
      return &e;
    n = (long)fread((void *)in[2], 1, 65536, f);
    fclose(f);
    (void)n;
    return NULL;
  }
  case 17: {                             /* object type R0, length R4 */
    FILE *f = fopen(p, "rb");
    long  n = 0;
    if (f != NULL) {
      fseek(f, 0, SEEK_END);
      n = ftell(f);
      fclose(f);
    }
    if (out[0] != NULL)
      *out[0] = f != NULL ? 1 : 0;
    if (out[4] != NULL)
      *out[4] = n;
    return NULL;
  }
  }
  return &e;
}

void adbm_log(const char *fmt, ...)
{
  va_list ap;

  if (getenv("PHONES_LOG") == NULL)
    return;
  va_start(ap, fmt);
  printf("    log: ");
  vprintf(fmt, ap);
  printf("\n");
  va_end(ap);
}

unsigned long adbm_now_cs(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (unsigned long)ts.tv_sec * 100 + (unsigned long)ts.tv_nsec / 10000000;
}

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("  FAIL %s\n", what);
  }
}

#define IP(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

static char *file_text(void)
{
  static char buf[4096];
  char        p[400];
  FILE       *f;
  size_t      n = 0;

  path_of(PHONES_FILE, p, sizeof p);
  buf[0] = 0;
  if ((f = fopen(p, "rb")) != NULL) {
    n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
  }
  buf[n] = 0;
  return buf;
}

int main(void)
{
  uint32_t ip = 0;
  unsigned port = 0;
  char     guid[64], p[400];

  snprintf(dir, sizeof dir, "/tmp/phonestest-%d", (int)getpid());
  snprintf(p, sizeof p, "mkdir -p %s", dir);
  if (system(p) != 0)
    return 2;

  /* a first run: nothing remembered (ADB_Connect 0: ADB_ERROR_NONE_YET) */
  check(!adbf_recall(0, NULL, &ip, &port, guid, sizeof guid), "nothing remembered at first");

  /* a phone connected with its port, as PhoneLink and *ADBConnect a:p do:
   * online, so remembered (it was not, before) */
  check(adbf_remember_where("192.168.0.60:40005"), "a.b.c.d:port online: remembered");
  check(strcmp(file_text(), "192.168.0.60 40005 -\n") == 0, "the file says \"192.168.0.60 40005 -\"");
  /* a reboot: nothing in memory, the file read again */
  ip = 0, port = 0;
  check(adbf_recall(0, NULL, &ip, &port, guid, sizeof guid) && ip == IP(192, 168, 0, 60) && port == 40005,
        "after a reboot: the phone used last is 192.168.0.60, port 40005");
  check(adbf_recall(IP(192, 168, 0, 60), NULL, NULL, &port, NULL, 0) && port == 40005,
        "the no-port search's last port for 192.168.0.60 is 40005");

  /* paired by the QR code: its GUID kept with the address, the port kept */
  adbf_remember(IP(192, 168, 0, 60), 0, "adb-ABC123-xyz789");
  check(adbf_recall(0, NULL, &ip, &port, guid, sizeof guid) && port == 40005 &&
            strcmp(guid, "adb-ABC123-xyz789") == 0,
        "pairing keeps the port and adds the GUID");
  /* the phone's port changed (Wireless debugging off and on): the new one */
  check(adbf_remember_where("192.168.0.60:41237"), "a new port online: remembered");
  check(adbf_recall(0, NULL, &ip, &port, guid, sizeof guid) && port == 41237 &&
            strcmp(guid, "adb-ABC123-xyz789") == 0,
        "the new port, the GUID kept");

  /* a second phone: the last used first; the first still known */
  check(adbf_remember_where("192.168.0.77:5555"), "another phone online: remembered");
  check(adbf_recall(0, NULL, &ip, &port, NULL, 0) && ip == IP(192, 168, 0, 77) && port == 5555,
        "the phone used last is the newest");
  check(adbf_recall(IP(192, 168, 0, 60), NULL, NULL, &port, guid, sizeof guid) && port == 41237,
        "the first phone's port still known");
  check(adbf_recall(0, "adb-ABC123-xyz789", &ip, NULL, NULL, 0) && ip == IP(192, 168, 0, 60),
        "and found by its GUID");
  check(strncmp(file_text(), "192.168.0.77 5555 -\n192.168.0.60 41237 adb-ABC123-xyz789\n", 58) == 0,
        "the file: the newest first, one line each");

  /* not addresses with ports: nothing written */
  written = 0;
  check(!adbf_remember_where("192.168.0.60"), "no port: not remembered");
  check(!adbf_remember_where("phone.local:5555"), "a name the Resolver does not know: not remembered");
  check(!adbf_remember_where("192.168.0.60:0"), "port 0: not remembered");
  check(written == 0, "nothing written for them");

  /* a write that fails is said (adbm_log) and reported */
  fail_writes = 1;
  check(!adbf_remember_where("192.168.0.90:5555"), "a write that fails: false");
  fail_writes = 0;
  check(adbf_recall(0, NULL, &ip, NULL, NULL, 0) && ip == IP(192, 168, 0, 77), "and the file as it was");

  snprintf(p, sizeof p, "rm -rf %s", dir);
  (void)system(p);
  printf("phonestest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
