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

/* front.c: !Bluetooth, the desktop's front end to the Bluetooth module
 * (Doc.Interface.Bluetooth, "The desktop"), made as Desktop.Demo's
 * !Example and FileSys.ResFiler are made:
 *
 *   - an icon on the left of the icon bar, with the devices, as the
 *     ResourceFS filer's Apps icon is made (s.ResFiler, AllocateIcon:
 *     window -6 with a priority, a sprite with the name under it, flags
 *     &1700310B); its priority is just after Apps
 *     (WimpPriority_ResourceFS - 2, Wi-Fi taking - 1, agreed in the
 *     ledger), and its sprite says off, on or connected;
 *   - Select opens the devices window: what a scan found and what is
 *     paired, a line each with its kind's sprite, name, address and state;
 *     Scan, Pair and Forget along the top;
 *   - Menu: Info (the Program info window), Scan, Pair, Forget, Quit;
 *   - pairing opens a dialogue with the six digits to compare (Yes, No),
 *     or to type on a keyboard;
 *   - interactive help for the icon, the windows' icons and the menu,
 *     from its Messages.
 *
 * It is a native task, so pre-emptive; it does no Bluetooth itself.  It
 * sleeps until the module says something it shows has changed: it
 * watches with Bluetooth_Watch and polls on the word that gives, with
 * no null events, as a RISC OS task waits for a poll word; the module
 * posts Pollword_NonZero when it sets the word (c.watch), and then the
 * front end reads the module with its SWIs once.  Until 16/11/2026 it
 * read them on a null event every quarter of a second.
 *
 * Since 22/12/2026 the icon bar's !Bluetooth is the panel (Desktop.app,
 * made as !WiFi's); this program is its Bluetooth settings, run by it as
 * "Devices -devices" (and so by Configure's Bluetooth entry): a task of
 * its own, "Bluetooth devices", with no icon of its own and no
 * notifications (the panel gives them), its devices window opened at the
 * start with a scan, and the task ended when the window is closed.
 * Without -devices it is what it was. */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "appspace.h"
#include "kernel.h"
#include "messages.h"
#include "stdio.h"
#include "swis.h"

#define TASK_WORD   0x4B534154L
#define DIR         "Resources:$.Resources.!Bluetooth"

#define Bluetooth_State    0x81DC0
#define Bluetooth_Scan     0x81DC1
#define Bluetooth_Devices  0x81DC2
#define Bluetooth_Pair     0x81DC3
#define Bluetooth_Forget   0x81DC4
#define Bluetooth_Confirm  0x81DC5
#define Bluetooth_Pending  0x81DC6
#define Bluetooth_Watch    0x81DC9
#define Bluetooth_OBEX     0x81DD0

#define PollWord_NonZero     13
#define POLLWORD_ENABLE      (1L << 22)   /* Wimp_Poll's mask: R3 is a poll word */
#define NULL_MASKED          (1L << 0)

#define Redraw_Window        1
#define Open_Window_Request  2
#define Close_Window_Request 3
#define Mouse_Click          6
#define Menu_Selection       9
#define User_Message         17
#define User_Message_Recorded 18
#define Message_Quit         0x000u
#define Message_DataLoad     0x003u
#define Message_DataLoadAck  0x004u
/* 5.30's Configure plug-in message (ConfigLib h.misc, ConfigureChunk + 3):
 * Configure's Bluetooth entry (!Boot.RO800Hook.Res.Configure.!BTSetup)
 * sends it to this task, and it does what Select on the icon bar does. */
#define Message_OpenConfigWindow 0x50D83u
#define Message_HelpRequest  0x502u
#define Message_HelpReply    0x503u

#define ICON_BAR_CREATE (-6)
#define ICON_BAR        (-2)
#define WIMP_PRIORITY_RESOURCEFS 0x50000000
#define PRIORITY        (WIMP_PRIORITY_RESOURCEFS - 2)
#define ICON_FLAGS      0x1700310Bu       /* s.ResFiler ic_flags */

/* The devices window's icons (mkres). */
enum { I_SCAN = 0, I_PAIR, I_FORGET, I_STATUS, I_HNAME, I_HADDR, I_HSTATE, I_FIRST_ROW };
/* The pairing dialogue's. */
enum { P_QUESTION = 0, P_DIGITS, P_YES, P_NO };

#define ROWS        24
#define ROW_TOP     0
#define ROW_HEIGHT  44

/* The List pane over the Devices window's frame (mkres: icon 7, on
 * 5.30's grid; mkres prints these), its visible area inside the frame's
 * border and its scroll bar inside the frame's right edge, as !WiFi's
 * (Andy, 08/11/2026). */
#define PANE_X0     56
#define PANE_X1     1076
#define PANE_TOP    (-160)
#define PANE_BOTTOM (-536)
#define ENTRY       64

static messages_t messages = MESSAGES_INIT(DIR ".Messages");

static int32_t task, devices_window, list_window, pair_window, info_window, bar_icon = -1;
static int32_t block[64];
static bool    going = true, devices_open, pair_open;
static bool    devices_only;            /* -devices: the panel's Bluetooth settings */
static int     selected = -1;
/* The chosen device, by its address: the rows are paired devices first,
 * then what the last scan found, so a device moves to another row when it
 * is paired, forgotten or found; the row index alone then pointed at a
 * different device (Andy, 10/11/2026: choosing a device then Forget "gets
 * a bit confused").  selected is worked out again from this at each
 * refresh. */
static uint8_t selected_addr[6];
static bool    have_selection;
static char    icon_text[16] = "Bluetooth";
static char    icon_valid[16] = "Sbt_off";
static int     shown_state = -1;
static int     shown_pending = -1;
static uint32_t shown_number;

/* Entry byte 11 (Doc.Interface.Bluetooth): the link as it is. */
enum { ROW_IDLE, ROW_CONNECTING, ROW_PAIRING, ROW_SETTING_UP, ROW_READY, ROW_FAILED, ROW_LOST };

/* Whether a row may be paired: not paired, or paired here but lost on the
 * device's side. */
#define PAIRABLE(r) (!((r).flags & 1u) || (r).state == ROW_LOST)

typedef struct {
  uint8_t  addr[6], cod[3], flags, state, kept;   /* kept: entry byte 12, bit 0 the person's own */
  int8_t   rssi;
  char     name[48];
  bool     used;
} device_t;

static device_t rows[ROWS];
static int      row_icons[ROWS][4];
static char     row_sprite[ROWS][16], row_name[ROWS][48], row_addr[ROWS][20], row_state[ROWS][32];

static char *text(const char *token_default, char *buf, size_t size, const char *p0)
{
  const char *const params[4] = { p0, NULL, NULL, NULL };
  return messages_text(&messages, token_default, buf, size, params);
}

static void give_up(const char *what, _kernel_oserror *e)
{
  printf("Bluetooth: %s: %s\n", what, e != NULL ? e->errmess : "failed");
  if (task != 0)
    (void)_swix(Wimp_CloseDown, _INR(0, 1), (long)task, TASK_WORD);
  exit(1);
}

/* --- windows -------------------------------------------------------------- */

static int32_t window_from_template(const char *name, bool dialogue)
{
  _kernel_oserror *e;
  long             window_bytes = 0, indirect_bytes = 0, position = 0, handle = 0;
  char            *window, *workspace;
  char             wanted[12];

  snprintf(wanted, sizeof wanted, "%s", name);
  e = _swix(Wimp_LoadTemplate, _INR(1, 6) | _OUT(1) | _OUT(2) | _OUT(6), 0L, 0L, 0L, -1L,
            wanted, 0L, &window_bytes, &indirect_bytes, &position);
  if (e != NULL || window_bytes <= 0)
    give_up("Wimp_LoadTemplate (sizes)", e);
  /* Static program data is below 4 GB, which the icons' 32-bit pointers
   * need; appspace_malloc's heap is too (the program's own slot, h.appspace;
   * malloc's, on CLib, is not: Doc.Plans.SDK, 4). */
  window = appspace_malloc((size_t)window_bytes);
  workspace = indirect_bytes > 0 ? appspace_malloc((size_t)indirect_bytes) : (char *)"";
  if (window == NULL || workspace == NULL || (uintptr_t)workspace > 0xFFFFFFFFu)
    give_up("no memory for a template", NULL);
  position = 0;
  e = _swix(Wimp_LoadTemplate, _INR(1, 6) | _OUT(2) | _OUT(6), window, workspace,
            workspace + indirect_bytes, -1L, wanted, 0L, &indirect_bytes, &position);
  if (e != NULL)
    give_up("Wimp_LoadTemplate", e);
  if (dialogue) {
    uint32_t flags;
    memcpy(&flags, window + 28, sizeof flags);
    flags &= ~(1u << 6);
    memcpy(window + 28, &flags, sizeof flags);
  }
  if ((e = _swix(Wimp_CreateWindow, _IN(1) | _OUT(0), window, &handle)) != NULL)
    give_up("Wimp_CreateWindow", e);
  return (int32_t)handle;
}

/* The pairing dialogue's six digits in an outline font at 32 point, so
 * they can be read from across the desk: the icon made anti-aliased
 * (flag bit 6) with the font's handle in bits 24 to 31 (PRM 3-102), its
 * colours from its validation's F command.  Without the font the icon
 * stays in the desktop font. */
static void big_digits(void)
{
  long    font = 0;
  int32_t st[4];

  if (_swix(Font_FindFont, _INR(1, 5) | _OUT(0), "Homerton.Bold", 32L * 16, 32L * 16, 0L, 0L,
            &font) != NULL || font <= 0 || font > 255)
    return;
  st[0] = pair_window;
  st[1] = P_DIGITS;
  st[2] = (int32_t)(((uint32_t)font << 24) | (1u << 6));
  st[3] = (int32_t)0xFF000040u;
  (void)_swix(Wimp_SetIconState, _IN(1), st);
}

/* An indirected icon's text, changed and redrawn (Wimp_SetIconState with
 * nothing changed redraws it). */
static void set_text(int32_t window, int icon, const char *s)
{
  int32_t st[10];
  char   *buf;

  st[0] = window;
  st[1] = icon;
  if (_swix(Wimp_GetIconState, _IN(1), st) != NULL)
    return;
  buf = (char *)(uintptr_t)(uint32_t)st[7];
  if (buf == NULL || strncmp(buf, s, (size_t)st[9]) == 0)
    return;
  snprintf(buf, (size_t)st[9], "%s", s);
  st[0] = window;
  st[1] = icon;
  st[2] = 0;
  st[3] = 0;
  (void)_swix(Wimp_SetIconState, _IN(1), st);
}

/* Shaded (bit 22) or not. */
static void shade(int32_t window, int icon, bool shaded)
{
  int32_t st[4] = { window, icon, shaded ? (1 << 22) : 0, 1 << 22 };
  (void)_swix(Wimp_SetIconState, _IN(1), st);
}

/* A selected row as the Disc manager's selected volume (Configure
 * c.discmgr): every cell's colours swapped to white on black (Wimp colours
 * 0 on 7), the sprite's cell too, so the sprite keeps its own colours on
 * the black (the selected bit, 21, darkened it); the cells meet, so the
 * bar runs edge to edge of the pane (Andy, 20/11/2026). */
static void select_row(int i, bool on)
{
  for (int k = 0; k < 4; k++) {
    int32_t st[4] = { list_window, row_icons[i][k], (int32_t)(on ? 0x70000000u : 0x07000000u),
                      (int32_t)0xFF000000u };
    (void)_swix(Wimp_SetIconState, _IN(1), st);
  }
}

/* Open the Devices window where s says and the List pane on top of it,
 * over the frame, scrolled where it was: the pane first, behind what the
 * window was to go behind, then the window behind the pane (the PRM's
 * way with panes, 3-104); again if the Wimp kept the window elsewhere. */
static void open_pair(int32_t *s)
{
  int32_t p[9], w[9];

  p[0] = list_window;
  if (_swix(Wimp_GetWindowState, _IN(1), p) != NULL)
    return;
  for (int pass = 0; pass < 2; pass++) {
    p[1] = s[1] - s[5] + PANE_X0;
    p[3] = s[1] - s[5] + PANE_X1;
    p[4] = s[4] - s[6] + PANE_TOP;
    p[2] = s[4] - s[6] + PANE_BOTTOM;
    p[7] = s[7];
    (void)_swix(Wimp_OpenWindow, _IN(1), p);
    s[7] = list_window;
    (void)_swix(Wimp_OpenWindow, _IN(1), s);
    w[0] = devices_window;
    if (_swix(Wimp_GetWindowState, _IN(1), w) != NULL || (w[1] == s[1] && w[4] == s[4]))
      break;
    memcpy(s, w, sizeof w);
  }
}

static void open_front(int32_t window)
{
  block[0] = window;
  if (_swix(Wimp_GetWindowState, _IN(1), block) != NULL)
    return;
  block[7] = -1;
  if (window == devices_window)
    open_pair(block);
  else
    (void)_swix(Wimp_OpenWindow, _IN(1), block);
}

/* The rows' icons, made once: a sprite and three texts each,
 * indirected into this program's own buffers. */
static void make_rows(void)
{
  struct {
    int32_t  window;
    int32_t  box[4];
    uint32_t flags;
    uint32_t data[3];
  } ic;
  /* the columns under mkres's headings, meeting, from the pane's left
   * edge to its right, so that a selected row is one bar as the Disc
   * manager's; each text still starts where its heading does, and the
   * sprite's centre (38) is where it was */
  static const int32_t x0[4] = { 0, 76, 530, 850 }, x1[4] = { 76, 530, 850, PANE_X1 - PANE_X0 };
  int32_t extent[4] = { 0, -ROWS * ROW_HEIGHT - 8, PANE_X1 - PANE_X0, 0 };

  (void)_swix(Wimp_SetExtent, _INR(0, 1), (long)list_window, extent);

  for (int i = 0; i < ROWS; i++) {
    for (int k = 0; k < 4; k++) {
      long out = -1;
      ic.window = list_window;
      ic.box[0] = x0[k];
      ic.box[2] = x1[k];
      ic.box[3] = ROW_TOP - i * ROW_HEIGHT;
      ic.box[1] = ic.box[3] - ROW_HEIGHT;
      if (k == 0) {
        /* sprite, centred, filled (white: the box is cleared before the
         * sprite is plotted, so a device whose kind changes does not keep
         * the old sprite under the new; Andy, 14/11/2026), indirected; one
         * to one: the devices' sprites are the small icon size, 18
         * pixels, 36 OS units, in a row of 44 (Desktop.mkres) */
        snprintf(row_sprite[i], sizeof row_sprite[i], "%s", "");
        ic.flags = (1u << 1) | (1u << 3) | (1u << 4) | (1u << 5) | (1u << 8) |
                   (10u << 12) | (7u << 24);
        ic.data[0] = (uint32_t)(uintptr_t)row_sprite[i];
        ic.data[1] = 1;                     /* the Wimp's sprite pool */
        ic.data[2] = sizeof row_sprite[i];
      } else {
        char *b = k == 1 ? row_name[i] : k == 2 ? row_addr[i] : row_state[i];
        size_t n = k == 1 ? sizeof row_name[i] : k == 2 ? sizeof row_addr[i] : sizeof row_state[i];
        b[0] = '\0';
        /* text, centred vertically, filled white (bit 5, background 0),
         * so that a selected row (select_row: colours 0 on 7) shows white
         * on black; button type 10, as the Disc manager's rows: a click
         * selects, a double-click pairs;
         * unfilled, the inversion painted white text on the white pane
         * and the click showed nothing (Andy, 14/11/2026) */
        ic.flags = 1u | (1u << 4) | (1u << 5) | (1u << 8) | (10u << 12) | (7u << 24);
        ic.data[0] = (uint32_t)(uintptr_t)b;
        ic.data[1] = 0xFFFFFFFFu;
        ic.data[2] = (uint32_t)n;
      }
      (void)_swix(Wimp_CreateIcon, _IN(1) | _OUT(0), &ic, &out);
      row_icons[i][k] = (int)out;
    }
  }
}

/* --- what the module says ------------------------------------------------- */

static const char *kind_sprite(const uint8_t cod[3])
{
  unsigned major = cod[1] & 0x1Fu;
  if (major == 5)
    return (cod[0] & 0x40u) ? "bt_kbd" : (cod[0] & 0x80u) ? "bt_mouse" : "bt_dev";
  if (major == 2) return "bt_phone";
  if (major == 1) return "bt_comp";
  if (major == 4) return "bt_audio";
  return "bt_dev";
}

static void addr_text(const uint8_t a[6], char *out, size_t n)
{
  snprintf(out, n, "%02X:%02X:%02X:%02X:%02X:%02X", a[5], a[4], a[3], a[2], a[1], a[0]);
}

/* The rows: paired devices first, then what the last scan found that is
 * not paired. */
static void refresh_rows(void)
{
  static uint8_t buf[ROWS * ENTRY];
  long           paired = 0, found = 0, busy = 0;
  device_t       now[ROWS];
  int            n = 0;

  memset(now, 0, sizeof now);
  if (_swix(Bluetooth_Devices, _INR(1, 2) | _OUT(0), buf, (long)sizeof buf, &paired) == NULL)
    for (long i = 0; i < paired && n < ROWS; i++, n++) {
      memcpy(now[n].addr, buf + i * ENTRY, 6);
      memcpy(now[n].cod, buf + i * ENTRY + 6, 3);
      now[n].flags = buf[i * ENTRY + 9];
      now[n].state = buf[i * ENTRY + 11];
      now[n].kept = buf[i * ENTRY + 12];
      snprintf(now[n].name, sizeof now[n].name, "%s", (char *)buf + i * ENTRY + 16);
      now[n].used = true;
    }
  if (_swix(Bluetooth_Scan, _INR(0, 2) | _OUT(0) | _OUT(3), 1L, buf, (long)sizeof buf, &found,
            &busy) == NULL)
    for (long i = 0; i < found && n < ROWS; i++) {
      bool dup = false;
      for (int k = 0; k < n; k++)
        if (memcmp(now[k].addr, buf + i * ENTRY, 6) == 0)
          dup = true;
      if (dup)
        continue;
      memcpy(now[n].addr, buf + i * ENTRY, 6);
      memcpy(now[n].cod, buf + i * ENTRY + 6, 3);
      now[n].flags = buf[i * ENTRY + 9];
      now[n].state = buf[i * ENTRY + 11];
      now[n].rssi = (int8_t)buf[i * ENTRY + 10];
      snprintf(now[n].name, sizeof now[n].name, "%s", (char *)buf + i * ENTRY + 16);
      now[n].used = true;
      n++;
    }
  for (int i = 0; i < ROWS; i++) {
    char a[20], st[32], name[48];
    if (!now[i].used) {
      a[0] = st[0] = name[0] = '\0';
      snprintf(row_sprite[i], sizeof row_sprite[i], "%s", "");
    } else {
      addr_text(now[i].addr, a, sizeof a);
      snprintf(name, sizeof name, "%s", now[i].name[0] ? now[i].name : "?");
      /* What the link is, as the module says it is (entry byte 11):
       * "connected" only once the device is in use, never at the click. */
      if (now[i].state == ROW_CONNECTING)
        text("SConnecting:connecting...", st, sizeof st, NULL);
      else if (now[i].state == ROW_PAIRING)
        text("SPairing:pairing...", st, sizeof st, NULL);
      else if (now[i].state == ROW_SETTING_UP)
        text("SSetting:setting up...", st, sizeof st, NULL);
      else if (now[i].state == ROW_FAILED)
        text("SFailed:pairing failed", st, sizeof st, NULL);
      else if (now[i].state == ROW_LOST)
        text("SLost:pairing lost: pair again", st, sizeof st, NULL);
      else if (now[i].flags & 0x10u)
        text("SKeys:keyboard in use", st, sizeof st, NULL);
      else if (now[i].flags & 0x20u)
        text("SMouse:mouse in use", st, sizeof st, NULL);
      else if (now[i].flags & 2u)
        text("SConn:connected", st, sizeof st, NULL);
      else if ((now[i].flags & 1u) && (now[i].kept & 1u))
        text("SPairedU:paired: yours only", st, sizeof st, NULL);
      else if (now[i].flags & 1u)
        text("SPaired:paired", st, sizeof st, NULL);
      else
        text("SFound:found", st, sizeof st, NULL);
    }
    if (strcmp(row_sprite[i], now[i].used ? kind_sprite(now[i].cod) : "") != 0) {
      int32_t s[4] = { list_window, row_icons[i][0], 0, 0 };
      snprintf(row_sprite[i], sizeof row_sprite[i], "%s", now[i].used ? kind_sprite(now[i].cod) : "");
      (void)_swix(Wimp_SetIconState, _IN(1), s);
    }
    set_text(list_window, row_icons[i][1], now[i].used ? name : "");
    set_text(list_window, row_icons[i][2], a);
    set_text(list_window, row_icons[i][3], st);
    rows[i] = now[i];
  }
  {
    int now_at = -1;
    if (have_selection)
      for (int i = 0; i < ROWS; i++)
        if (rows[i].used && memcmp(rows[i].addr, selected_addr, 6) == 0)
          now_at = i;
    if (now_at != selected) {
      if (selected >= 0)
        select_row(selected, false);
      if (now_at >= 0)
        select_row(now_at, true);
      selected = now_at;
    }
    if (now_at < 0)
      have_selection = false;
  }
  shade(devices_window, I_SCAN, busy != 0);
  shade(devices_window, I_PAIR, selected < 0 || !PAIRABLE(rows[selected]));
  shade(devices_window, I_FORGET, selected < 0 || !(rows[selected].flags & 1u));
}

/* A device that has come into use: a notification (Desktop.Notify,
 * Notify_Send &82800).  The devices in use the last time are kept by
 * address; none at the start, so what is already connected is not
 * announced. */
static void notify_connections(void)
{
  static uint8_t was[ROWS][6];
  static int     nwas = -1;
  uint8_t        now[ROWS][6];
  int            n = 0;

  if (devices_only)
    return;                                 /* the panel announces them */
  for (int i = 0; i < ROWS; i++) {
    bool before = false;

    if (!rows[i].used || (rows[i].flags & 2u) == 0)
      continue;
    memcpy(now[n++], rows[i].addr, 6);
    for (int k = 0; k < nwas; k++)
      if (memcmp(was[k], rows[i].addr, 6) == 0)
        before = true;
    if (!before && nwas >= 0) {
      char t[100], b[140];

      text("NConn:%0 connected", t, sizeof t, rows[i].name[0] ? rows[i].name : "A device");
      text("NConnB:%0 is connected over Bluetooth.", b, sizeof b,
           rows[i].name[0] ? rows[i].name : "A device");
      (void)_swix(0x82800, _INR(0, 7), 1L, "Bluetooth", t, b, "bt_conn", -1L, 0L, 0L);
    }
  }
  memcpy(was, now, sizeof now);
  nwas = n;
}

static void refresh_state(void)
{
  long  state = 0, kind = 0, number = 0, job = 0;
  const char *reason = NULL;
  char  line[160], digits[16];
  bool  connected = false;

  if (_swix(Bluetooth_State, _OUT(0), &state) != NULL)
    state = 0;
  /* The rows, and so their connected flags, read every poll and not only
   * while the Devices window is open: until 15/11/2026 the icon bar rune
   * turned blue only after a click had opened the window (Andy). */
  refresh_rows();
  for (int i = 0; i < ROWS; i++)
    if (rows[i].used && (rows[i].flags & 2u))
      connected = true;
  notify_connections();
  {
    const char *want = state != 2 ? "Sbt_off" : connected ? "Sbt_conn" : "Sbt_on";
    if (strcmp(icon_valid, want) != 0 && bar_icon >= 0) {
      int32_t s[4] = { ICON_BAR, bar_icon, 0, 0 };
      snprintf(icon_valid, sizeof icon_valid, "%s", want);
      (void)_swix(Wimp_SetIconState, _IN(1), s);
    }
  }
  if (devices_open) {
    long found = 0, busy = 0;
    static uint8_t one[ENTRY];
    (void)_swix(Bluetooth_Scan, _INR(0, 2) | _OUT(0) | _OUT(3), 1L, one, (long)sizeof one, &found,
                &busy);
    if (state == 0 || state == 1)
      text("TStart:Bluetooth is starting", line, sizeof line, NULL);
    else if (state == 3)
      text("TFail:Bluetooth could not start: see *BTInfo", line, sizeof line, NULL);
    else if (busy)
      text("TScan:Looking for devices nearby...", line, sizeof line, NULL);
    else
      text("TReady:Choose Scan to look for devices, then a device and Pair", line, sizeof line, NULL);
    if (_swix(Bluetooth_Pending, _OUT(0) | _OUT(1) | _OUT(3) | _OUT(4), &kind, &number, &job,
              &reason) == NULL && !busy && state == 2) {
      /* R4: what the pairing is doing, or why it failed. */
      const char *why = reason != NULL && reason[0] != '\0' ? reason : "?";
      if (job == 1 && kind == 0)
        text("TPairing:Pairing: %0", line, sizeof line, why);
      else if (job == 2)
        text("TPaired:Paired. A keyboard or mouse can be used now", line, sizeof line, NULL);
      else if (job == 3)
        text("TPairFail:Pairing failed: %0", line, sizeof line, why);
    }
    set_text(devices_window, I_STATUS, line);
    refresh_rows();
  }
  shown_state = (int)state;

  /* The pairing dialogue: open while something is asked. */
  if (_swix(Bluetooth_Pending, _OUT(0) | _OUT(1) | _OUT(3), &kind, &number, &job) != NULL)
    return;
  if (kind != shown_pending || (uint32_t)number != shown_number) {
    shown_pending = (int)kind;
    shown_number = (uint32_t)number;
    if (kind == 0) {
      if (pair_open) {
        block[0] = pair_window;
        (void)_swix(Wimp_CloseWindow, _IN(1), block);
        pair_open = false;
      }
      return;
    }
    snprintf(digits, sizeof digits, "%06u", (unsigned)number);
    if (kind == 1)
      text("QCompare:Does the device show this number?", line, sizeof line, NULL);
    else
      text("QType:Type this number on the keyboard, then press Return", line, sizeof line, NULL);
    set_text(pair_window, P_QUESTION, line);
    set_text(pair_window, P_DIGITS, digits);
    shade(pair_window, P_YES, kind != 1);
    open_front(pair_window);
    pair_open = true;
  }
}

/* The List pane has no auto-redraw (mkres WF_PANE, as !WiFi's), so the
 * Wimp asks this task to redraw it: Wimp_RedrawWindow, then
 * Wimp_GetRectangle until none is left, the Wimp drawing the icons in
 * each (PRM 3-115; !WiFi's c.app does the same).  Left unanswered, the
 * request is given again at every poll ahead of every other event, so
 * no click and no null event ever reached this task: Scan did nothing. */
static void redraw(void)
{
  long more = 0;

  (void)_swix(Wimp_RedrawWindow, _IN(1) | _OUT(0), block, &more);
  while (more != 0)
    if (_swix(Wimp_GetRectangle, _IN(1) | _OUT(0), block, &more) != NULL)
      break;
}

/* --- actions -------------------------------------------------------------- */

static void scan(void)
{
  _kernel_oserror *e = _swix(Bluetooth_Scan, _INR(0, 1), 0L, 10L);
  if (e != NULL)
    (void)_swix(Wimp_ReportError, _INR(0, 2), e, 1L, "Bluetooth");
}

static void pair(void)
{
  _kernel_oserror *e;
  if (selected < 0 || !rows[selected].used || !PAIRABLE(rows[selected]))
    return;                                 /* shaded: none chosen, or paired already */
  if ((e = _swix(Bluetooth_Pair, _IN(0), rows[selected].addr)) != NULL)
    (void)_swix(Wimp_ReportError, _INR(0, 2), e, 1L, "Bluetooth");
}

static void forget(void)
{
  if (selected < 0 || !rows[selected].used || !(rows[selected].flags & 1u))
    return;
  (void)_swix(Bluetooth_Forget, _IN(0), rows[selected].addr);
}

/* --- the menu ------------------------------------------------------------- */

typedef struct {
  char     title[12];
  uint8_t  title_fg, title_bg, work_fg, work_bg;
  int32_t  width, height, gap;
  struct {
    uint32_t flags;
    int32_t  submenu;
    uint32_t icon_flags;
    char     text[12];
  } item[5];
} menu_t;

static menu_t menu;
static int    menu_x;

static void make_menu(void)
{
  static const char *const tokens[5] = { "MInfo:Info", "MScan:Scan", "MPair:Pair",
                                          "MForget:Forget", "MQuit:Quit" };
  memset(&menu, 0, sizeof menu);
  text("MTitle:Bluetooth", menu.title, sizeof menu.title, NULL);
  menu.title_fg = 7;
  menu.title_bg = 2;
  menu.work_fg = 7;
  menu.work_bg = 0;
  menu.width = 160;
  menu.height = 44;
  for (int i = 0; i < 5; i++) {
    text(tokens[i], menu.item[i].text, sizeof menu.item[i].text, NULL);
    menu.item[i].submenu = i == 0 ? info_window : -1;
    menu.item[i].icon_flags = 0x07000021u;
  }
  menu.item[3].flags = 1u << 1;             /* a dotted line after Forget */
  menu.item[4].flags = 1u << 7;
}

static void open_menu(int x)
{
  bool can_pair = selected >= 0 && rows[selected].used && PAIRABLE(rows[selected]);
  bool can_forget = selected >= 0 && rows[selected].used && (rows[selected].flags & 1u);

  menu.item[2].icon_flags = 0x07000021u | (can_pair ? 0u : 1u << 22);
  menu.item[3].icon_flags = 0x07000021u | (can_forget ? 0u : 1u << 22);
  menu_x = x;
  (void)_swix(Wimp_CreateMenu, _INR(1, 3), &menu, (long)(x - 64), 96L + 5 * 44L);
}

static void menu_selection(void)
{
  int32_t pointer[5];

  switch (block[0]) {
  case 1: scan(); open_front(devices_window); devices_open = true; break;
  case 2: pair(); break;
  case 3: forget(); break;
  case 4: going = false; return;
  default: break;
  }
  if (_swix(Wimp_GetPointerInfo, _IN(1), pointer) == NULL && (pointer[2] & 1))
    open_menu(menu_x);                      /* Adjust keeps the menu open */
}

/* --- clicks --------------------------------------------------------------- */

/* A file dropped on a device (its row, or the window with one chosen):
 * sent to it by Object Push (Bluetooth_OBEX 2, in the module's worker:
 * this task goes on at once). */
static void data_load(void)
{
  int32_t          window = block[5], icon = block[6];
  int              row = -1;
  const char      *path = (const char *)&block[11];
  _kernel_oserror *e;

  if (window != list_window && window != devices_window)
    return;
  for (int i = 0; i < ROWS && window == list_window; i++)
    for (int k = 0; k < 4; k++)
      if (row_icons[i][k] == icon && rows[i].used)
        row = i;
  if (row < 0)
    row = selected;
  if (block[10] == 0x1000 || block[10] == 0x2000)
    return;                                 /* a directory or application: not sent */
  block[3] = block[2];                      /* acknowledged: the file is read, not taken away */
  block[4] = (int32_t)Message_DataLoadAck;
  (void)_swix(Wimp_SendMessage, _INR(0, 2), (long)User_Message, block, (long)block[1]);
  if (row < 0 || !rows[row].used) {
    static _kernel_oserror none = { 0, "Drop the file on the device to send it to." };
    (void)_swix(Wimp_ReportError, _INR(0, 2), &none, 1L, "Bluetooth");
    return;
  }
  if ((e = _swix(Bluetooth_OBEX, _INR(0, 2), 2L, rows[row].addr, path)) != NULL)
    (void)_swix(Wimp_ReportError, _INR(0, 2), e, 1L, "Bluetooth");
}

static void mouse_click(void)
{
  int32_t x = block[0], buttons = block[2], window = block[3], icon = block[4];

  if (window == ICON_BAR && icon == bar_icon) {
    if (buttons & 5) {                      /* Select or Adjust: open and scan, as !WiFi (Andy, 10/11/2026) */
      open_front(devices_window);
      devices_open = true;
      refresh_state();
      scan();
    } else if (buttons & 2) {
      open_menu(x);
    }
    return;
  }
  if (window == devices_window || window == list_window) {
    if (buttons & 2) {
      open_menu(x);
      return;
    }
    if (window == devices_window) {
      if (icon == I_SCAN)
        scan();
      else if (icon == I_PAIR)
        pair();
      else if (icon == I_FORGET)
        forget();
    } else {
      /* As the Disc manager's list (button type 10 on the rows and the
       * pane, mkres): a click (Select &400, Adjust &100) selects the row
       * under it, Adjust on the selected row or a click off the rows
       * clears it; a Select double-click (4) on a device pairs it. */
      int row = -1;
      for (int i = 0; i < ROWS; i++)
        for (int k = 0; k < 4; k++)
          if (row_icons[i][k] == icon && rows[i].used)
            row = i;
      if ((buttons & 0x500) != 0 && (buttons & 0x100) != 0 && row == selected)
        row = -1;
      if ((buttons & 0x504) != 0 && row != selected) {
        if (selected >= 0)
          select_row(selected, false);
        selected = row;
        have_selection = row >= 0;
        if (row >= 0) {
          memcpy(selected_addr, rows[row].addr, 6);
          select_row(row, true);
        }
      }
      if ((buttons & 4) != 0 && row >= 0)
        pair();
    }
    refresh_rows();
    return;
  }
  if (window == pair_window) {
    if (icon == P_YES)
      (void)_swix(Bluetooth_Confirm, _IN(0), 1L);
    else if (icon == P_NO)
      (void)_swix(Bluetooth_Confirm, _IN(0), shown_pending == 1 ? 0L : 3L);
    if (icon == P_YES || icon == P_NO) {
      block[0] = pair_window;
      (void)_swix(Wimp_CloseWindow, _IN(1), block);
      pair_open = false;
    }
  }
}

/* --- interactive help ----------------------------------------------------- */

static void help_request(void)
{
  struct {
    uint32_t size, sender, my_ref, your_ref, action;
    char     text[236];
  } reply;
  int32_t window = block[8], icon = block[9];
  char    line[236];
  const char *token = NULL;

  if (window == ICON_BAR && icon == bar_icon)
    token = "HBar:This is the Bluetooth icon.|M\\Sopen the devices window and look for devices.|M\\Mopen the Bluetooth menu.";
  else if (window == list_window)
    token = "HList:This window lists the devices this machine is paired with, and what the last scan found.|M\\Schoose a device.";
  else if (window == devices_window) {
    if (icon == I_SCAN) token = "HScan:\\Slook for Bluetooth devices nearby, for about ten seconds.";
    else if (icon == I_PAIR) token = "HPair:\\Spair with the chosen device. A keyboard or mouse is then used as the USB ones are.";
    else if (icon == I_FORGET) token = "HForget:\\Sforget the chosen device's pairing.";
    else token = "HList:This window lists the devices this machine is paired with, and what the last scan found.|M\\Schoose a device.";
  } else if (window == pair_window) {
    if (icon == P_YES) token = "HYes:\\Ssay the numbers match.";
    else if (icon == P_NO) token = "HNo:\\Ssay they do not, and stop pairing.";
    else token = "HPairBox:Compare this number with the one the device shows, or type it on the keyboard you are pairing.";
  } else {
    int32_t state[10];
    if (_swix(Wimp_GetMenuState, _INR(0, 3), 1L, state, (long)window, (long)icon) == NULL &&
        state[0] >= 0) {
      static const char *const items[5] = {
        "HMInfo:\\Rsee information about this program.", "HMScan:\\Slook for devices nearby.",
        "HMPair:\\Spair with the device chosen in the devices window.",
        "HMForget:\\Sforget the chosen device's pairing.", "HMQuit:\\Sstop !Bluetooth." };
      if (state[0] < 5)
        token = items[state[0]];
    }
  }
  if (token == NULL)
    return;
  text(token, line, sizeof line, NULL);
  memset(&reply, 0, sizeof reply);
  reply.action = Message_HelpReply;
  snprintf(reply.text, sizeof reply.text, "%s", line);
  reply.size = (uint32_t)((20 + strlen(reply.text) + 4) & ~3u);
  reply.your_ref = (uint32_t)block[2];
  (void)_swix(Wimp_SendMessage, _INR(0, 2), (long)User_Message, &reply, (long)block[1]);
}

/* --- the task ------------------------------------------------------------- */

static void put_on_bar(void)
{
  struct {
    int32_t  window;
    int32_t  x0, y0, x1, y1;
    uint32_t flags;
    uint32_t data[3];
  } ic;
  long wide = 0, tall = 0, out = -1;
  _kernel_oserror *e;

  /* Classic's size, 34 pixels, as the drives' (c.binicon): not read from
   * the pool, where the Modern theme's layer answers with its own 44
   * pixel symbol, and an icon made in Modern then stood 20 units too
   * tall, its sprite ten pixels above the drives', in Classic (Andy,
   * 22/12/2026: "bluetooth doesn't look right").  The Modern panel lays
   * status items out itself, whatever the box. */
  wide = tall = 34;
  text("Bar:Bluetooth", icon_text, sizeof icon_text, NULL);
  ic.window = ICON_BAR_CREATE;
  ic.x0 = 0;
  ic.y0 = -16;
  ic.x1 = (int32_t)wide * 2;
  if ((int32_t)strlen(icon_text) * 16 > ic.x1)
    ic.x1 = (int32_t)strlen(icon_text) * 16;
  ic.y1 = 20 + (int32_t)tall * 2;
  ic.flags = ICON_FLAGS;
  ic.data[0] = (uint32_t)(uintptr_t)icon_text;
  ic.data[1] = (uint32_t)(uintptr_t)icon_valid;
  ic.data[2] = sizeof icon_text;
  if ((e = _swix(Wimp_CreateIcon, _INR(0, 1) | _OUT(0), (long)PRIORITY, &ic, &out)) != NULL)
    give_up("Wimp_CreateIcon", e);
  bar_icon = (int32_t)out;
  /* A status item in the Modern panel, after Wi-Fi (Wimp_Extend 67,
   * Desktop.Wimp c.panel); Classic ignores it. */
  (void)_swix(Wimp_Extend, _INR(0, 2), 67L, out, 20L);
}

int main(int argc, char *argv[])
{
  _kernel_oserror *e;
  long             watched = 0;           /* Bluetooth_Watch's word */
  long             version = 0, handle = 0;
  static const int32_t wanted[] = { Message_HelpRequest, (int32_t)Message_OpenConfigWindow, Message_DataLoad,
                                    Message_Quit };
  char             name[32];

  (void)_swix(OS_CLI, _IN(0), "IconSprites " DIR ".!Sprites");
  devices_only = argc > 1 && strcmp(argv[1], "-devices") == 0;
  if (devices_only)
    text("TaskDev:Bluetooth devices", name, sizeof name, NULL);
  else
    text("Task:Bluetooth", name, sizeof name, NULL);
  e = _swix(Wimp_Initialise, _INR(0, 3) | _OUTR(0, 1), 380L, TASK_WORD, name, wanted, &version,
            &handle);
  if (e != NULL)
    give_up("Wimp_Initialise", e);
  task = (int32_t)handle;
  if ((e = _swix(Wimp_OpenTemplate, _IN(1), DIR ".Templates")) != NULL)
    give_up("Wimp_OpenTemplate", e);
  devices_window = window_from_template("Devices", false);
  list_window = window_from_template("List", false);
  pair_window = window_from_template("Pair", true);
  big_digits();
  info_window = window_from_template("ProgInfo", true);
  (void)_swix(Wimp_CloseTemplate, 0);
  make_rows();
  make_menu();
  if (!devices_only)
    put_on_bar();
  if ((e = _swix(Bluetooth_Watch, _INR(0, 1) | _OUT(0), 0L, (long)task, &watched)) != NULL)
    give_up("Bluetooth_Watch", e);
  if (watched == 0)
    give_up("Bluetooth_Watch", NULL);
  refresh_state();
  if (devices_only) {
    open_front(devices_window);
    devices_open = true;
    refresh_state();
    scan();
  }

  while (going) {
    long reason = 0;

    if ((e = _swix(Wimp_Poll, _INR(0, 1) | _IN(3) | _OUT(0), NULL_MASKED | POLLWORD_ENABLE,
                   block, watched, &reason)) != NULL)
      give_up("Wimp_Poll", e);
    switch (reason) {
    case PollWord_NonZero:
      /* Taken to 0 before reading, so that a change while it reads
       * sets it again and is posted again. */
      (void)__atomic_exchange_n((uint32_t *)(uintptr_t)watched, 0u, __ATOMIC_ACQ_REL);
      refresh_state();
      break;
    case Redraw_Window:
      redraw();
      break;
    case Open_Window_Request:
      if (block[0] == devices_window)
        open_pair(block);
      else
        (void)_swix(Wimp_OpenWindow, _IN(1), block);
      break;
    case Close_Window_Request:
      if (block[0] == devices_window) {
        int32_t c[1] = { list_window };
        devices_open = false;
        (void)_swix(Wimp_CloseWindow, _IN(1), c);
        if (devices_only)
          going = false;                    /* the settings closed: the task ends */
      }
      if (block[0] == pair_window) {
        pair_open = false;
        (void)_swix(Bluetooth_Confirm, _IN(0), shown_pending == 1 ? 0L : 3L);
      }
      (void)_swix(Wimp_CloseWindow, _IN(1), block);
      break;
    case Mouse_Click:
      mouse_click();
      break;
    case Menu_Selection:
      menu_selection();
      break;
    case User_Message:
    case User_Message_Recorded:
      if ((uint32_t)block[4] == Message_Quit)
        going = false;
      else if ((uint32_t)block[4] == Message_HelpRequest)
        help_request();
      else if ((uint32_t)block[4] == Message_DataLoad)
        data_load();
      else if ((uint32_t)block[4] == Message_OpenConfigWindow) {
        open_front(devices_window);
        devices_open = true;
        refresh_state();
        scan();
      }
      break;
    default:
      break;
    }
  }
  (void)_swix(Bluetooth_Watch, _INR(0, 1), 1L, (long)task);
  (void)_swix(Wimp_CloseDown, _INR(0, 1), (long)task, TASK_WORD);
  return 0;
}
