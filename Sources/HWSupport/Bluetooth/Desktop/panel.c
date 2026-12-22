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
/* panel.c: !Bluetooth's panel (h.panel), no OS calls, laid out as
 * !WiFi's (Networking.WiFi c.panel, the Wi-Fi redesign Andy approved on
 * 22/12/2026): each part a white card (Modern) or a labelled box
 * (Classic), the same widths, margins, row heights and buttons, so that
 * the two panels side by side are one family. */

#include <stdio.h>
#include <string.h>

#include "panel.h"

const char *(*bp_msg)(const char *token);
int (*bp_width)(const char *text);

#define X0 16
#define X1 (BP_WIDTH - 16)
#define ROW_H 88                           /* a device's two lines, as a network's */
#define CARD_H 104                         /* a connected device's card, as the joined network's */

static const char *msg(const char *t)
{
  return bp_msg != NULL ? bp_msg(t) : t;
}

static int tw(const char *t)
{
  return bp_width != NULL ? bp_width(t) : 16 * (int)strlen(t);
}

static int button_width(const char *words)
{
  int w = tw(words) + 48;

  return w < 112 ? 112 : w;
}

static void label(int x0, int y0, int x1, int y1, const char *t, unsigned fg, unsigned bg)
{
  if (t != NULL && t[0] != 0 && x1 > x0)
    ui_icon(UI_LABEL, x0, y0, x1, y1, t, fg, bg, false, false, 0, NULL, UK_NONE, 0);
}

/* A part: a card (Modern) or a labelled box (Classic), h high, with its
 * title over it if there is one; returns the top of its inside. */
static int part(bool modern, int y, int h, const char *title)
{
  int ct = title != NULL ? y - 40 : y;

  if (modern) {
    ui_icon(UI_CARD, X0, ct - h, X1, ct, "", 7, 0, false, false, 0, NULL, UK_NONE, 0);
    if (title != NULL)
      ui_icon(UI_LABEL, X0 + 8, ct + 4, X1 - 8, ct + 40, title, 5, 1, false, false, 0, NULL, UK_NONE, 0);
    return ct;
  }
  if (title == NULL)
    title = "";
  uk_group(X0, X1, ct + 36, ct - h, title);
  return ct;
}

static void rule(bool modern, int x0, int x1, int y)
{
  if (modern)
    ui_icon(UI_RULE, x0, y - 2, x1, y, "", 7, 2, false, false, 0, NULL, UK_NONE, 0);
}

/* Two buttons at x1, from top (!WiFi's foot, c.uikit uk_dialogue_foot's
 * shapes: the left one 52 high 8 down, the right one the default, 68 with
 * its ring, if def; else both plain); left may be NULL.  Returns the next
 * row's top. */
static int foot(int x1, int top, const char *left, int role_left, const char *right, int role_right, bool def,
                bool shaded)
{
  int wo = button_width(right) + (def ? 16 : 0), wc = left != NULL ? button_width(left) : 0;

  if (left != NULL)
    ui_icon(UI_BUTTON, x1 - wo - 16 - wc, top - 60, x1 - wo - 16, top - 8, left, 7, 1, false, false, 0, NULL,
            role_left, 0);
  if (def)
    ui_icon(UI_DEFAULT, x1 - wo, top - 68, x1, top, right, 7, 1, false, shaded, 0, NULL, role_right, 0);
  else
    ui_icon(UI_BUTTON, x1 - wo, top - 60, x1, top - 8, right, 7, 1, false, shaded, 0, NULL, role_right, 0);
  return top - 68 - 12;
}

/* How the pairing is going, a line each, a tick before what is done (the
 * Wimp's tick), as !WiFi says how a join is going; with the buttons the
 * step wants (No and Yes, or Cancel).  Returns the height. */
static int steps(const bp_model_t *m, int x0, int x1, int top, unsigned bg)
{
  char t[160];
  int  y = top;

  if (m->step == BS_NONE)
    return 0;
#define LINE(fg_, text_) (label(x0, y - 36, x1, y, (text_), (fg_), bg), y -= 36)
#define TICKED(text_)                                                                              \
  (ui_icon(UI_SPRITE, x0, y - 36, x0 + 32, y, "", 7, bg, false, false, 0, "\x80", UK_NONE, 0),     \
   label(x0 + 36, y - 36, x1, y, (text_), 7, bg), y -= 36)
  switch (m->step) {
  case BS_CONNECTING:
    snprintf(t, sizeof t, msg("StPairing"), m->target_name);
    LINE(7, t);
    LINE(5, m->why[0] != 0 ? m->why : msg("StConnecting"));
    y -= 8;
    y = foot(x1, y, NULL, 0, msg("BCancel"), BR_CANCEL, false, false);
    break;
  case BS_COMPARE:
    snprintf(t, sizeof t, msg("StCompare"), m->target_name);
    LINE(7, t);
    snprintf(t, sizeof t, "%.3s %.3s", m->digits, m->digits + 3);
    label(x0, y - 52, x1, y, t, 8, bg);
    y -= 56;
    LINE(5, msg("StCompareB"));
    y -= 8;
    y = foot(x1, y, msg("BNo"), BR_NO, msg("BYes"), BR_YES, true, false);
    break;
  case BS_TYPE:
    snprintf(t, sizeof t, msg("StType"), m->target_name);
    LINE(7, t);
    snprintf(t, sizeof t, "%.3s %.3s", m->digits, m->digits + 3);
    label(x0, y - 52, x1, y, t, 8, bg);
    y -= 56;
    y -= 8;
    y = foot(x1, y, NULL, 0, msg("BCancel"), BR_CANCEL, false, false);
    break;
  case BS_PAIRED:
    snprintf(t, sizeof t, msg("StPaired"), m->target_name);
    TICKED(t);
    LINE(5, msg("StPairedB"));
    break;
  case BS_FAILED:
    snprintf(t, sizeof t, msg("StFailed"), m->target_name);
    LINE(11, t);
    LINE(5, m->why[0] != 0 ? m->why : msg("StFailedB"));
    break;
  default:
    break;
  }
#undef LINE
#undef TICKED
  return top - y;
}

static bool is_target(const bp_model_t *m, const bp_dev_t *d)
{
  return m->step != BS_NONE && memcmp(m->target, d->addr, 6) == 0;
}

static bool is_link_target(const bp_model_t *m, const bp_dev_t *d)
{
  return m->link != BL_NONE && memcmp(m->link_target, d->addr, 6) == 0;
}

/* How a connection or disconnection is going, as steps() says a pairing's:
 * a line, a tick before what is done.  Returns the height. */
static int link_steps(const bp_model_t *m, int x0, int x1, int top, unsigned bg)
{
  char t[160];
  int  y = top;

  switch (m->link) {
  case BL_CONNECTING:
    label(x0, y - 36, x1, y, msg("LkConnecting"), 5, bg), y -= 36;
    break;
  case BL_DISCONNECTING:
    label(x0, y - 36, x1, y, msg("LkDisconnecting"), 5, bg), y -= 36;
    break;
  case BL_CONNECTED:
  case BL_DISCONNECTED:
    ui_icon(UI_SPRITE, x0, y - 36, x0 + 32, y, "", 7, bg, false, false, 0, "\x80", UK_NONE, 0);
    label(x0 + 36, y - 36, x1, y, msg(m->link == BL_CONNECTED ? "LkConnected" : "LkDisconnected"), 7, bg);
    y -= 36;
    break;
  case BL_FAILED:
  case BL_DFAILED:
    snprintf(t, sizeof t, msg(m->link == BL_FAILED ? "LkFailed" : "LkDFailed"),
             m->link_why[0] != 0 ? m->link_why : msg("LkNoWhy"));
    if (tw(t) <= x1 - x0) {
      label(x0, y - 36, x1, y, t, 11, bg), y -= 36;
      break;
    }
    /* too long for the line: the words, then why under them */
    snprintf(t, sizeof t, msg(m->link == BL_FAILED ? "LkFailed" : "LkDFailed"), "");
    label(x0, y - 36, x1, y, t, 11, bg), y -= 36;
    label(x0, y - 36, x1, y, m->link_why[0] != 0 ? m->link_why : msg("LkNoWhy"), 5, bg), y -= 36;
    break;
  default:
    break;
  }
  return top - y;
}

/* The open device's controls, from top down, x0 to x1; returns the height. */
static int opened(const bp_model_t *m, const bp_dev_t *d, int x0, int x1, int top, unsigned bg)
{
  int  y = top;
  bool asking = is_target(m, d) && (m->step == BS_CONNECTING || m->step == BS_COMPARE || m->step == BS_TYPE);

  if (asking) {
    y -= steps(m, x0, x1, y, bg) + 4;
    return top - y;
  }
  if (d->where == BP_CONNECTED) {
    label(x0, y - 40, x1, y, msg("DropToSend"), 5, bg), y -= 44;
    y = foot(x1, y, msg("BForget"), BR_FORGET, msg("BDisconnect"), BR_DISCONNECT, false,
             is_link_target(m, d) && m->link == BL_DISCONNECTING);
  } else if (d->where == BP_MINE && d->lost) {
    label(x0, y - 40, x1, y, msg("LostB"), 5, bg), y -= 44;
    y = foot(x1, y, msg("BForget"), BR_FORGET, msg("BPairAgain"), BR_PAIR, true, false);
  } else if (d->where == BP_MINE) {
    label(x0, y - 40, x1, y, msg("MineB"), 5, bg), y -= 44;
    y = foot(x1, y, msg("BForget"), BR_FORGET, msg("BConnect"), BR_CONNECT, true,
             is_link_target(m, d) && m->link == BL_CONNECTING);
  } else {
    label(x0, y - 40, x1, y, msg("NearbyB"), 5, bg), y -= 44;
    y = foot(x1, y, msg("BCancel"), BR_CANCEL, msg("BPair"), BR_PAIR, true, m->step == BS_CONNECTING);
  }
  if (is_target(m, d))
    y -= steps(m, x0, x1, y, bg) + 8;
  if (is_link_target(m, d) && d->where != BP_NEARBY)
    y -= link_steps(m, x0, x1, y, bg) + 8;
  return top - y;
}

/* The open device's controls' height, from a dry run. */
static int opened_height(const bp_model_t *m, const bp_dev_t *d, unsigned bg)
{
  ui_item_t dry[64];
  int       n = 0, h;

  up_collect(dry, &n, 64);
  h = opened(m, d, X0 + 88, X1 - 24, 0, bg);
  up_collect(NULL, NULL, 0);
  return h;
}

/* A device's two lines and its picture, clickable (role BR_ROW, its index). */
static void device(const bp_dev_t *d, int i, int rt, int h, unsigned bg)
{
  ui_icon(UI_SPRITE, X0 + 16, rt - h + 14, X0 + 72, rt - 14, "", 7, bg, false, false, 0, d->sprite, BR_ROW, i);
  ui_icon(UI_CELL, X0 + 88, rt - 46 - (h - ROW_H) / 2, X1 - 24, rt - 8 - (h - ROW_H) / 2, d->name, 7, bg, false,
          false, 0, NULL, BR_ROW, i);
  ui_icon(UI_CELL, X0 + 88, rt - 82 - (h - ROW_H) / 2, X1 - 24, rt - 46 - (h - ROW_H) / 2, d->detail, 5, bg, false,
          false, 0, NULL, BR_ROW, i);
}

/* The devices of one part (where), in rows, as !WiFi's networks in range. */
static int rows(const bp_model_t *m, int where, int y, const char *title, const char *none)
{
  bool     modern = m->modern;
  unsigned g = modern ? 0u : 1u;
  int      rows_h = 0, n = 0, ct, first = 1;

  for (int i = 0; i < m->ndevs; i++)
    if (m->devs[i].where == where) {
      rows_h += ROW_H;
      if (i == m->open)
        rows_h += opened_height(m, &m->devs[i], modern ? 2u : g) + 4;
      n++;
    }
  if (n == 0 && none == NULL)
    return y;
  if (n == 0)
    rows_h = 72;
  ct = part(modern, y, rows_h, title);
  if (n == 0)
    label(X0 + 24, ct - 56, X1 - 24, ct - 16, none, 5, g);
  y = ct;
  for (int i = 0, prev_open = 0; i < m->ndevs; i++) {
    const bp_dev_t *d = &m->devs[i];
    bool            open = i == m->open;
    unsigned        bg = open && modern ? 2u : g;
    int             rt = y, oh = 0;

    if (d->where != where)
      continue;
    if (open) {
      oh = opened_height(m, d, bg) + 4;
      /* the open row's ground, under its words (!WiFi's) */
      if (modern)
        ui_icon(UI_RULE, X0 + 8, rt - ROW_H - oh, X1 - 8, rt - 2, "", 7, bg, false, false, 0, NULL, UK_NONE, 0);
    }
    if (!first && !open && !prev_open)
      rule(modern, X0 + 88, X1 - 16, rt);
    device(d, i, rt, ROW_H, bg);
    y = rt - ROW_H;
    if (open) {
      (void)opened(m, d, X0 + 88, X1 - 24, y, bg);
      y -= oh;
    }
    first = 0;
    prev_open = open;
  }
  return ct - rows_h - 16;
}

int bp_layout(const bp_model_t *m)
{
  bool     modern = m->modern;
  unsigned g = modern ? 0u : 1u;          /* what a card's contents sit on */
  int      y = -12, ct, h;
  bool     ready = m->module && m->on && m->state == 2;

  /* Bluetooth, and its switch. */
  h = 76;
  ct = part(modern, y, h, NULL);
  label(X0 + 24, ct - 58, X0 + 400, ct - 18, msg("Title"), 7, g);
  ui_icon(UI_OPTION, X1 - 24 - 112, ct - 60, X1 - 24, ct - 16, msg("On"), 7, g, m->on, !m->module, 0, NULL, BR_ON,
          0);
  y = ct - h - 16;

  if (!ready) {
    const char *a = !m->module ? "NoModule" : !m->on ? "IsOff" : m->state == 3 ? "Failed" : "Starting";
    char        b[16];

    snprintf(b, sizeof b, "%sB", a);
    h = 88;
    ct = part(modern, y, h, NULL);
    label(X0 + 24, ct - 48, X1 - 24, ct - 12, msg(a), 7, g);
    label(X0 + 24, ct - 80, X1 - 24, ct - 44, msg(b), 5, g);
    y = ct - h - 16;
  } else {
    bool any = false, shown = false;

    /* A pairing of a device not opened (asked by the device, or started
     * from Bluetooth settings), said under the switch. */
    for (int i = 0; i < m->ndevs; i++)
      shown = shown || (i == m->open && is_target(m, &m->devs[i]));
    if (m->step != BS_NONE && !shown) {
      ui_item_t dry[64];
      int       n = 0, sh;

      up_collect(dry, &n, 64);
      sh = steps(m, X0 + 24, X1 - 24, 0, g);
      up_collect(NULL, NULL, 0);
      ct = part(modern, y, sh + 24, NULL);
      (void)steps(m, X0 + 24, X1 - 24, ct - 12, g);
      y = ct - sh - 24 - 16;
    }

    /* A card each for the connected devices, as !WiFi's joined network. */
    for (int i = 0; i < m->ndevs; i++) {
      const bp_dev_t *d = &m->devs[i];
      bool            open = i == m->open;
      int             oh = 0;

      if (d->where != BP_CONNECTED)
        continue;
      any = true;
      if (open)
        oh = opened_height(m, d, g) + 4;
      ct = part(modern, y, CARD_H + oh, NULL);
      device(d, i, ct, CARD_H, g);
      if (open)
        (void)opened(m, d, X0 + 88, X1 - 24, ct - CARD_H, g);
      y = ct - CARD_H - oh - 16;
    }
    if (!any) {
      h = 88;
      ct = part(modern, y, h, NULL);
      ui_icon(UI_SPRITE, X0 + 16, ct - h + 16, X0 + 72, ct - 16, "", 7, g, false, false, 0, "bk_none", UK_NONE, 0);
      label(X0 + 88, ct - 48, X1 - 24, ct - 12, msg("NotConnected"), 7, g);
      label(X0 + 88, ct - 80, X1 - 24, ct - 44, msg("NotConnectedB"), 5, g);
      y = ct - h - 16;
    }

    y = rows(m, BP_MINE, y, msg("Mine"), NULL);
    y = rows(m, BP_NEARBY, y, msg(m->scanning ? "Scanning" : "Nearby"),
             msg(m->scanning ? "Scanning" : "NoneNearby"));
  }

  /* The foot: look again, and the Bluetooth settings. */
  {
    int wh = button_width(msg("BScan")), ws = button_width(msg("BSettings"));

    ui_icon(UI_BUTTON, X0, y - 52, X0 + wh, y, msg("BScan"), 7, 1, false, !ready || m->scanning, 0, NULL, BR_SCAN,
            0);
    ui_icon(UI_BUTTON, X1 - ws, y - 52, X1, y, msg("BSettings"), 7, 1, false, false, 0, NULL, BR_SETTINGS, 0);
    y -= 52 + 16;
  }
  return -y;
}
