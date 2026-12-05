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
/* sendshots.c: !PhoneLink's Send window (App c.sendlayout) laid out on
 * this computer and written as Configure's test.netrender reads a page
 * (work/shots/<name>.txt), Modern and Classic, with a few checks: every
 * icon inside the window, the buttons there and shaded as they should
 * be, each row's words. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phonelinkapi.h"
#include "sendpage.h"

static FILE *out;
static int   checks, failed, icons;
static char  texts[16384];
static int   shaded_cancel = -1, shaded_clear = -1;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static void emit(ui_kind_t kind, int x0, int y0, int x1, int y1, const char *text, unsigned fg, unsigned bg,
                 bool on, bool shaded, const char *extra, int role, int index)
{
  (void)index;
  icons++;
  if (x0 < 0 || x1 > SP_WIDTH || y1 > 0 || x1 <= x0 || y1 <= y0) {
    printf("FAIL icon outside the window or empty: %d %d %d %d [%s]\n", x0, y0, x1, y1, text);
    failed++;
  }
  if (text != NULL && strlen(texts) + strlen(text) + 2 < sizeof texts) {
    strcat(texts, text);
    strcat(texts, "\n");
  }
  if (role == SP_CANCEL)
    shaded_cancel = shaded;
  if (role == SP_CLEAR)
    shaded_clear = shaded;
  if (out != NULL)
    fprintf(out, "%d %d %d %d %d %u %u %d %d|%s|%s\n", (int)kind, x0, y0, x1, y1, fg, bg, on ? 1 : 0, shaded ? 1 : 0,
            text != NULL ? text : "", extra != NULL && strcmp(extra, "centre") != 0 ? extra : "");
}

static void shot(const char *name, const sp_model_t *m)
{
  char path[200];
  int  h;

  snprintf(path, sizeof path, "work/shots/%s.txt", name);
  out = fopen(path, "w");
  CHECK(out != NULL);
  texts[0] = 0;
  icons = 0;
  h = sp_layout(m);
  if (out != NULL) {
    fprintf(out, "# %d %d\n", h, SP_WIDTH);
    fclose(out);
  }
  out = NULL;
  CHECK(h > 200 && h < 2000);
  CHECK(icons > 10 && icons < 120);
  CHECK(strstr(texts, m->phone) != NULL);
  CHECK(strstr(texts, "Open home folder") != NULL);   /* no Close: the window's close icon */
  printf("sendshots: %s: %d icons, %d high\n", name, icons, h);
}

static void row(sp_model_t *m, const char *name, uint32_t flags, int64_t size, int64_t done, const char *reason)
{
  int r = m->nrows++;

  snprintf(m->rows[r].name, sizeof m->rows[r].name, "%s", name);
  m->rows[r].out = (flags & PLT_OUT) != 0;
  m->rows[r].finished = (flags & PLT_DONE) != 0;
  m->rows[r].failed = (flags & PLT_FAILED) != 0;
  sp_describe(flags, size, done, reason, m->rows[r].size, sizeof m->rows[r].size, m->rows[r].state,
              sizeof m->rows[r].state);
  snprintf(m->rows[r].why, sizeof m->rows[r].why, "%s", reason != NULL ? reason : "");
}

int main(void)
{
  static sp_model_t m;

  sp_emit = emit;
  memset(&m, 0, sizeof m);
  snprintf(m.phone, sizeof m.phone, "HONOR Magic V5");
  m.connected = true;
  m.selected = 0;
  row(&m, "IMG_20261205_191204.jpg", PLT_OUT, 3570000, 1606600, NULL);
  row(&m, "Holiday notes.txt", PLT_OUT | PLT_DONE, 12288, 12288, NULL);
  row(&m, "Recording 12.m4a", PLT_DONE, 2202009, 2202009, NULL);
  row(&m, "Poster.pdf", PLT_OUT | PLT_FAILED, 901120, 450560, "The transfer stopped part way.");
  row(&m, "Invoice 1182.pdf", PLT_OUT | PLT_WAITING, 70000, 0, NULL);
  CHECK(strcmp(m.rows[0].state, "45% (1.5 MB)") == 0);
  CHECK(strcmp(m.rows[1].state, "Sent") == 0 && strcmp(m.rows[2].state, "Received") == 0);
  CHECK(strcmp(m.rows[4].state, "Waiting for the phone") == 0);
  CHECK(strcmp(m.rows[0].size, "3.4 MB") == 0 && strcmp(m.rows[1].size, "12 KB") == 0);
  m.modern = true;
  shot("send-modern", &m);
  CHECK(shaded_cancel == 0 && shaded_clear == 0);     /* a file going chosen; finished ones to clear */
  m.modern = false;
  shot("send-classic", &m);
  CHECK(strstr(texts, "45% (1.5 MB)") != NULL && strstr(texts, "Failed (click for why)") != NULL);
  m.selected = 3;                                     /* a failed one chosen: why, under the list */
  shot("send-failed-classic", &m);
  CHECK(strstr(texts, "The transfer stopped part way.") != NULL && shaded_cancel == 1);
  m.selected = 0;
  /* nothing yet, the phone gone: Cancel and Clear shaded */
  m.nrows = 0;
  m.selected = -1;
  m.connected = false;
  m.modern = true;
  shot("send-empty-modern", &m);
  CHECK(shaded_cancel == 1 && shaded_clear == 1);
  CHECK(strstr(texts, "Not connected") != NULL && strstr(texts, "Nothing sent or received yet.") != NULL);
  printf("sendshots: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
