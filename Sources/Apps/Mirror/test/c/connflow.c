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

/* connflow.c: c.connect's way to the phone run on this computer, its SWIs
 * answered here (a pretend ADB module and Wimp), the phone thread a
 * pthread and main's poll loop a loop of 10 ms: which window shows, when,
 * on which page and saying what, for each way a start can go (05/12/2026:
 * a remembered phone that did not answer left a black phone window and
 * no way to pair).  Each case runs in its own process (c.connect's state
 * is static). */

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../../c/connect"

/* --- the pretend world ------------------------------------------------------------------ */

static struct {
  bool             remembered, usb;
  long             connect_ms;          /* how long ADB_Connect takes */
  int              connect_err;         /* 0: online, device 1; else this error number */
  int              pair_ok_after;       /* ADB_Pair (QR) succeeds on this call; 0 never */
  char             connect_r0[64];      /* the last ADB_Connect's R0 ("" for 0) */
  int              connects, pairs;
  long             pair_flags;
  bool             open, made;          /* the Connect window */
  int              opens;
  bool             online;              /* bit 16 seen: main would open the phone's window */
  long             shown_cs;            /* when the window first opened (cs from the start) */
  bool             modern;              /* Wimp_ReadSysInfo 64 bit 0 */
  int              rects;               /* OS_Plot 101s in the last redraw */
  long             first[4];            /* the first one (the QR's white square) */
  long             mv[2];
} wd;

static pthread_mutex_t wd_lock = PTHREAD_MUTEX_INITIALIZER;
static long            t0_cs;

static long now_cs(void)
{
  struct timespec ts;

  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long)ts.tv_sec * 100 + ts.tv_nsec / 10000000;
}

static _kernel_oserror err_of(int n)
{
  _kernel_oserror e = { n, "" };

  switch (n) {
  case ADB_ERROR_BASE + 2:
    snprintf(e.errmess, sizeof e.errmess, "The phone could not be found or did not answer on that port");
    break;
  case ADB_ERROR_BASE + 3:
    snprintf(e.errmess, sizeof e.errmess, "No such ADB device");
    break;
  case ADB_ERR_NOT_PAIRED:
    snprintf(e.errmess, sizeof e.errmess, "The phone does not know this computer yet");
    break;
  case ADB_ERR_NO_PORT:
    snprintf(e.errmess, sizeof e.errmess, "The phone did not answer: is Wireless debugging still on?");
    break;
  case ADB_ERR_NONE_YET:
    snprintf(e.errmess, sizeof e.errmess, "No phone has been connected over the network yet: pair one first");
    break;
  default:
    snprintf(e.errmess, sizeof e.errmess, "Error %d", n);
  }
  return e;
}

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _Thread_local _kernel_oserror e;
  long    in[10] = { 0 };
  long   *out[10] = { NULL };
  va_list ap;

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      in[i] = va_arg(ap, long);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i)))
      out[i] = va_arg(ap, long *);
  va_end(ap);
#define OUT(i, v) do { if (out[i] != NULL) *out[i] = (long)(v); } while (0)
  switch (swi) {
  case OS_ReadMonotonicTime:
    OUT(0, now_cs());
    return NULL;
  case OS_ReadModeVariable:
    OUT(2, in[1] == 11 ? 1919 : in[1] == 12 ? 1079 : 1);
    return NULL;
  case OS_File:
    pthread_mutex_lock(&wd_lock);
    OUT(0, (int)in[0] == 17 && wd.remembered ? 1 : 0);
    pthread_mutex_unlock(&wd_lock);
    return NULL;
  case Wimp_ReadSysInfo:
    OUT(0, wd.modern ? 1 : 0);
    return NULL;
  case Wimp_RedrawWindow: {
    /* one rectangle, the whole window: visible 200,100 to 1560,100+900 */
    int32_t *b = (int32_t *)in[1];
    b[1] = 200, b[2] = 100, b[3] = 200 + CN_WIDTH, b[4] = 1000, b[5] = 0, b[6] = 0;
    b[7] = b[1], b[8] = b[2], b[9] = b[3], b[10] = b[4];
    wd.rects = 0;
    OUT(0, 1);
    return NULL;
  }
  case Wimp_GetRectangle:
    OUT(0, 0);
    return NULL;
  case OS_Plot:
    if (in[0] == 4)
      wd.mv[0] = in[1], wd.mv[1] = in[2];
    else if (in[0] == 101 && wd.rects++ == 0)
      wd.first[0] = wd.mv[0], wd.first[1] = wd.mv[1], wd.first[2] = in[1], wd.first[3] = in[2];
    return NULL;
  case Wimp_CreateWindow:
    wd.made = true;
    OUT(0, 0x1000);
    return NULL;
  case Wimp_CreateIcon: {
    static long h;
    OUT(0, h++);
    return NULL;
  }
  case Wimp_GetWindowInfo: {
    int32_t *b = (int32_t *)((uintptr_t)in[1] & ~(uintptr_t)1);
    b[11] = 0, b[12] = -900, b[13] = CN_WIDTH, b[14] = 0;
    return NULL;
  }
  case Wimp_GetWindowState: {
    int32_t *b = (int32_t *)in[1];
    b[8] = wd.open ? 1 << 16 : 0;
    return NULL;
  }
  case Wimp_OpenWindow:
    if ((int32_t)((int32_t *)in[1])[0] == 0x1000) {
      pthread_mutex_lock(&wd_lock);
      if (!wd.open && wd.shown_cs < 0)
        wd.shown_cs = now_cs() - t0_cs;
      wd.open = true;
      wd.opens++;
      pthread_mutex_unlock(&wd_lock);
    }
    return NULL;
  case Wimp_CloseWindow:
    if ((int32_t)((int32_t *)in[1])[0] == 0x1000)
      wd.open = false;
    return NULL;
  case Wimp_TextOp:
    OUT(0, 16 * (long)strlen((const char *)in[1]));
    return NULL;
  case ADB_Devices:
    OUT(0, -1);                          /* none: USB's shown below */
    if (wd.usb && in[0] == 0) {
      uint32_t *info = (uint32_t *)in[1];
      memset(info, 0, 3 * 4 + 48 + 64 + 96);
      info[0] = 1;
      info[2] = 1;
      OUT(0, 1);
    }
    return NULL;
  case ADB_Connect: {
    long ms, err;
    pthread_mutex_lock(&wd_lock);
    wd.connects++;
    if (in[0] == 0 || (unsigned long)in[0] < 16)
      snprintf(wd.connect_r0, sizeof wd.connect_r0, "%ld", in[0]);
    else
      snprintf(wd.connect_r0, sizeof wd.connect_r0, "%s", (const char *)in[0]);
    ms = wd.connect_ms;
    err = wd.connect_err;
    pthread_mutex_unlock(&wd_lock);
    usleep((useconds_t)ms * 1000);
    if (err == 0) {
      OUT(0, 1);
      return NULL;
    }
    e = err_of((int)err);
    return &e;
  }
  case ADB_Pair: {
    int n;
    pthread_mutex_lock(&wd_lock);
    n = ++wd.pairs;
    wd.pair_flags = in[2];
    pthread_mutex_unlock(&wd_lock);
    usleep(20000);                       /* not R3's second: the cases run quicker */
    if (wd.pair_ok_after != 0 && n >= wd.pair_ok_after) {
      snprintf((char *)in[4], 128, "192.168.0.60 adb-TEST-abc123");
      return NULL;
    }
    e = err_of(ADB_ERR_NOT_YET);
    snprintf(e.errmess, sizeof e.errmess, "The phone has not scanned the code yet");
    return &e;
  }
  default:
    return NULL;                         /* plotting, icons, carets: nothing to see here */
  }
}

/* --- main's side ------------------------------------------------------------------------- */

static volatile uint32_t pollword;
static long              result = -2;
static int               failed;

static void status_said(const char *s)
{
  (void)s;
  __atomic_or_fetch(&pollword, 2u, __ATOMIC_RELEASE);
}

static void klog(const char *fmt, ...)
{
  va_list ap;

  if (getenv("CONNFLOW_LOG") == NULL)
    return;
  va_start(ap, fmt);
  printf("    log: ");
  vprintf(fmt, ap);
  printf("\n");
  va_end(ap);
}

static void *phone(void *arg)
{
  (void)arg;
  result = cn_link(status_said);
  return NULL;
}

/* main's poll loop for ms: cn_tick each time, the word's bits to cn_poll. */
static void run(long ms)
{
  long until = now_cs() + ms / 10;

  while (now_cs() < until) {
    uint32_t bits;
    usleep(10000);
    cn_tick();
    bits = __atomic_exchange_n(&pollword, 0u, __ATOMIC_ACQ_REL);
    if (bits & (8u | 16u | 32u))
      cn_poll(bits);
    if (bits & 16u)
      wd.online = true;
  }
}

static void check(bool ok, const char *what)
{
  printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok)
    failed++;
}

static bool says(const char *s)
{
  bool r;

  osmutex_lock(&lock);
  r = strstr(status, s) != NULL;
  osmutex_unlock(&lock);
  if (!r)
    printf("       (status is \"%s\")\n", status);
  return r;
}

static pthread_t start(void)
{
  pthread_t th;

  t0_cs = now_cs();
  wd.shown_cs = -1;
  cn_init(&pollword, 1, klog);
  pthread_create(&th, NULL, phone, NULL);
  return th;
}

static void finish(pthread_t th)
{
  if (!gave_up && result == -2) {
    act(UK_CANCEL);
  }
  pthread_join(th, NULL);
}

/* --- the cases ------------------------------------------------------------------------- */

static void first_run(void)
{
  pthread_t th = start();
  run(300);
  check(wd.open && !other, "the Connect window is open on its QR card");
  check(wd.shown_cs >= 0 && wd.shown_cs < 30, "at once");
  check(says("Waiting for the phone to scan the code"), "saying it waits for the scan");
  check(wd.pairs > 0 && wd.pair_flags == (ADB_PAIR_PASSWORD | ADB_PAIR_FIND), "ADB_Pair looks for the QR's service");
  check(wd.connects == 0, "no connect tried");
  check(cn_qr.size >= 21, "a QR code made");
  act(UK_CANCEL);
  pthread_join(th, NULL);
  check(result == 0 && !wd.open && !wd.online, "Cancel: the window goes, no phone window, cn_link gives 0");
}

static void last_none_remembered(void)
{
  pthread_t th;
  wd.remembered = true;
  wd.connect_err = ADB_ERR_NONE_YET;
  th = start();
  run(300);
  check(wd.connects == 1 && strcmp(wd.connect_r0, "0") == 0, "ADB_Connect 0 (the phone used last) tried once");
  check(wd.open && !other, "the QR card shows");
  check(says("Waiting for the phone to scan the code"), "with the first run's words");
  check(!wd.online, "no phone window");
  finish(th);
}

static void last_old_module(void)
{
  pthread_t th;
  wd.remembered = true;
  wd.connect_err = ADB_ERROR_BASE + 3;  /* "No such ADB device": 05/12/2026's board */
  th = start();
  run(300);
  check(wd.open && !other, "No such ADB device: the QR card shows");
  check(says("Waiting for the phone to scan the code"), "with the first run's words");
  check(!wd.online && wd.pairs > 0, "no phone window; waiting for the scan");
  finish(th);
}

static void last_no_answer_slow(void)
{
  pthread_t th;
  wd.remembered = true;
  wd.connect_ms = 3000;
  wd.connect_err = ADB_ERR_NO_PORT;
  th = start();
  run(500);
  check(!wd.open, "nothing shown in the first half second");
  run(1000);
  check(wd.open && !other, "after a second the QR card");
  check(wd.shown_cs >= 95 && wd.shown_cs <= 140, "at about a second");
  check(says("Connecting to the phone used last"), "saying it is connecting");
  run(2000);
  check(wd.open && !other, "the connect failed: still the QR card");
  check(says("No answer from the phone used last.  Is Wireless debugging on?"), "saying why in plain words");
  check(wd.pairs > 0, "and waiting for the scan");
  check(!wd.online, "no phone window");
  finish(th);
}

static void last_quick(void)
{
  pthread_t th;
  wd.remembered = true;
  wd.connect_ms = 300;
  th = start();
  run(800);
  check(result == 1 && wd.online, "online in 0.3 s: the phone's window");
  check(wd.opens == 0 && !wd.made, "no Connect window at all");
  pthread_join(th, NULL);
}

static void last_slow_ok(void)
{
  pthread_t th;
  wd.remembered = true;
  wd.connect_ms = 2000;
  th = start();
  run(1500);
  check(wd.open && !other && says("Connecting to the phone used last"), "online taking 2 s: the QR card at a second");
  run(1000);
  check(result == 1 && wd.online && !wd.open, "then online: the Connect window gone, the phone's window");
  pthread_join(th, NULL);
}

static void not_paired(void)
{
  pthread_t th;
  wd.remembered = true;
  wd.connect_err = ADB_ERR_NOT_PAIRED;
  th = start();
  run(400);
  check(wd.open && !other, "not paired: the QR card");
  check(says("not paired with the phone yet: scan the code"), "saying so (not overwritten by the waiting line)");
  finish(th);
}

static void address_arg_fails(void)
{
  pthread_t th;
  cn_args("192.168.0.60", NULL, NULL);
  wd.connect_err = ADB_ERROR_BASE + 2;
  th = start();
  run(400);
  check(strcmp(wd.connect_r0, "192.168.0.60") == 0, "-address: ADB_Connect given the address alone");
  check(wd.open && !other && says("No answer from 192.168.0.60"), "failed: the QR card, saying why");
  check(strcmp(f_address, "192.168.0.60") == 0, "the address kept for the other ways");
  finish(th);
}

static void usb_fails(void)
{
  pthread_t th;
  wd.usb = true;
  wd.connect_err = ADB_ERROR_BASE + 4;
  th = start();
  run(400);
  check(strcmp(wd.connect_r0, "1") == 0, "a phone on USB: ADB_Connect its device");
  check(wd.open && !other && says("allow USB debugging"), "failed: the QR card, saying to allow USB debugging");
  check(!wd.online, "no phone window");
  finish(th);
}

static void chosen_connect_fails(void)
{
  pthread_t th = start();
  run(200);
  act(CN_OTHER);
  check(wd.open && other, "Other ways: the other page");
  snprintf(f_address, sizeof f_address, "192.168.0.60");
  wd.connect_err = ADB_ERR_NO_PORT;
  act(CN_CONNECT);
  run(400);
  check(strcmp(wd.connect_r0, "192.168.0.60") == 0, "Connect: ADB_Connect given the typed address");
  check(wd.open && other, "failed: stays on the other page");
  check(says("No answer from 192.168.0.60.  Is Wireless debugging on?"), "saying why");
  act(CN_BACK_QR);
  run(200);
  check(wd.open && !other && says("Waiting for the phone to scan"), "Show the QR code: back to the QR card");
  finish(th);
}

static void qr_pairs(void)
{
  pthread_t th;
  wd.pair_ok_after = 3;
  wd.connect_ms = 100;
  th = start();
  run(600);
  check(wd.pairs == 3, "paired on the third look");
  check(strcmp(wd.connect_r0, "192.168.0.60") == 0, "then ADB_Connect the address pairing gave, no port");
  check(result == 1 && wd.online && !wd.open, "online: the Connect window gone, the phone's window");
  pthread_join(th, NULL);
}

/* Whether any icon is over the QR: the Wimp paints a window's icons over
 * what the task plots (c.redraw wimp_redraw_next), so one there hides it.
 * A Classic group's border icon is not filled: only its title counts. */
static bool qr_under_no_icon(void)
{
  const ui_item_t *q = NULL;

  for (int i = 0; i < nitems; i++)
    if (items[i].role == CN_QR)
      q = &items[i];
  if (q == NULL)
    return false;
  for (int i = 0; i < nitems; i++) {
    const ui_item_t *w = &items[i];
    int              b[4] = { w->box[0], w->box[1], w->box[2], w->box[3] };
    if (w == q)
      continue;
    if (w->kind == UI_GROUP)
      b[1] = b[3] - 20, b[3] += 16;
    if (b[0] < q->box[2] && b[2] > q->box[0] && b[1] < q->box[3] && b[3] > q->box[1]) {
      printf("       (item %d, kind %d \"%s\", %d,%d %d,%d is over the QR %d,%d %d,%d)\n", i, w->kind, w->text, b[0],
             b[1], b[2], b[3], q->box[0], q->box[1], q->box[2], q->box[3]);
      return false;
    }
  }
  return true;
}

static void qr_shows(bool modern)
{
  pthread_t th;
  int32_t   req[11] = { 0x1000 };
  int       side;
  wd.modern = modern;
  th = start();
  run(200);
  check(wd.open && !other, "the QR card is open");
  check(qr_under_no_icon(), "no icon over the QR");
  check(cn_event(1, req), "a Redraw_Window_Request is the Connect window's");
  side = (cn_qr.size + 2 * QR_QUIET) * module;
  check(wd.rects > cn_qr.size, "the QR plotted: its white square, then the modules' runs");
  {
    const ui_item_t *q = NULL;
    for (int i = 0; i < nitems; i++)
      if (items[i].role == CN_QR)
        q = &items[i];
    check(q != NULL && wd.first[0] == 200 + q->box[0] && wd.first[3] == 1000 + q->box[3] - 1 &&
              wd.first[2] - wd.first[0] + 1 == side && wd.first[3] - wd.first[1] + 1 == side,
          "the white square where the QR's box is, its size");
  }
  finish(th);
}

static void qr_shows_classic(void)
{
  qr_shows(false);
}

static void qr_shows_modern(void)
{
  qr_shows(true);
}

static const struct {
  const char *name;
  void (*fn)(void);
} cases[] = {
  { "first run", first_run },
  { "the phone used last: none remembered", last_none_remembered },
  { "the phone used last: an older ADB module", last_old_module },
  { "the phone used last: no answer after 3 s", last_no_answer_slow },
  { "the phone used last: online in 0.3 s", last_quick },
  { "the phone used last: online in 2 s", last_slow_ok },
  { "not paired", not_paired },
  { "-address that does not answer", address_arg_fails },
  { "a phone on USB that refuses", usb_fails },
  { "Connect chosen in the other ways, no answer", chosen_connect_fails },
  { "the QR code scanned", qr_pairs },
  { "Classic: the QR shows", qr_shows_classic },
  { "Modern: the QR shows (no card over it)", qr_shows_modern },
};

int main(void)
{
  int bad = 0;

  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    pid_t pid;
    int   st = 0;
    printf("%s\n", cases[i].name);
    fflush(stdout);
    if ((pid = fork()) == 0) {
      cases[i].fn();
      fflush(stdout);
      _exit(failed > 0 ? 1 : 0);
    }
    waitpid(pid, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0)
      bad++;
  }
  printf("connflow: %zu cases, %d failed\n", sizeof cases / sizeof cases[0], bad);
  return bad != 0;
}
