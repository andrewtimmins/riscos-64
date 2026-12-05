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

/* connshots.c: !Mirror's Connect window (c.connect cn_layout, Configure's
 * c.uikit and uk_cards) laid out on this computer, as Configure's test.
 * pageshots lays out its pages: "connshots <dir>" writes <dir>/connect-
 * {qr,other}-{classic,modern}.txt, a line an icon in test.netrender's
 * form, and <dir>/qr.txt, the QR shown (a row a line); test.connrender
 * draws them, Classic, Modern light and Modern dark. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "connect.h"
#include "qrcode.h"
#include "uipage.h"

extern qr_t cn_qr;

#define MOST 200
static ui_item_t items[MOST];
static int       n;
static int       cards;

void ui_icon(ui_kind_t kind, int x0, int y0, int x1, int y1, const char *text, unsigned fg, unsigned bg, bool on,
             bool shaded, unsigned room, const char *extra, int role, int index)
{
  ui_item_t *w;

  if (n >= MOST)
    return;
  w = &items[n++];
  memset(w, 0, sizeof *w);
  w->kind = (int)kind;
  w->box[0] = x0;
  w->box[1] = y0;
  w->box[2] = x1;
  w->box[3] = y1;
  w->fg = fg;
  w->bg = bg;
  w->on = on;
  w->shaded = shaded;
  w->room = room;
  w->role = role;
  w->index = index;
  snprintf(w->text, sizeof w->text, "%s", text != NULL ? text : "");
  snprintf(w->extra, sizeof w->extra, "%s", extra != NULL ? extra : "");
}

void ui_target(int which)
{
  (void)which;
}

const char *uk_msg(const char *token)
{
  return token;
}

bool ui_cards(void)
{
  return cards;
}

static void shot(const char *dir, const char *name, bool other, const char *status)
{
  char  path[512];
  FILE *f;
  int   h;

  n = 0;
  h = cn_layout(other, 12, status, other ? "504210" : "", "");
  if (cards)
    h += uk_cards(items, &n, MOST);
  snprintf(path, sizeof path, "%s/%s.txt", dir, name);
  if ((f = fopen(path, "w")) == NULL)
    exit(1);
  for (int i = 0; i < n; i++)
    fprintf(f, "%d %d %d %d %d %u %u %d %d %d|%s|%s\n", items[i].kind, items[i].box[0], items[i].box[1],
            items[i].box[2], items[i].box[3], items[i].fg, items[i].bg, items[i].on, items[i].shaded, items[i].role,
            items[i].text, items[i].extra);
  fprintf(f, "foot %d %d\n", h, CN_WIDTH);
  fclose(f);
}

int main(int argc, char *argv[])
{
  static const char text[] = "WIFI:T:ADB;S:studio-K7mQ2vXa9P;P:h4Tz8wRbN3;;";
  char              path[512];
  FILE             *f;

  if (argc < 2)
    return 2;
  if (!qr_encode((const unsigned char *)text, strlen(text), -1, &cn_qr))
    return 1;
  snprintf(path, sizeof path, "%s/qr.txt", argv[1]);
  if ((f = fopen(path, "w")) == NULL)
    return 1;
  for (int y = 0; y < cn_qr.size; y++) {
    for (int x = 0; x < cn_qr.size; x++)
      fputc(cn_qr.dark[y][x] ? '1' : '0', f);
    fputc('\n', f);
  }
  fclose(f);
  for (cards = 0; cards < 2; cards++) {
    shot(argv[1], cards ? "connect-qr-modern" : "connect-qr-classic", false,
         "Waiting for the phone to scan the code...");
    shot(argv[1], cards ? "connect-other-modern" : "connect-other-classic", true, "Choose a way to connect.");
  }
  return 0;
}
