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
/* clicktest.c: Configure's own window (c.configure) made through c.uipage
 * and c.uikit into a small Wimp here, in Classic and in Modern, and every
 * page icon clicked: the icon the Wimp finds under the pointer is the
 * last made there that is not deleted (Desktop.Wimp c.window
 * wimp_icon_at), a click goes only to one whose button type takes clicks
 * (c.input attributes_of), and the click must start that page with
 * Wimp_StartTask "/<dir>.<page>.!Run -openat x y".  It holds the
 * 05/12/2026 fault: in Classic each group's R4 channel was made after
 * the pages in it, took every click and gave none (nothing started).
 * The window is made twice in each style (a search typed, then cleared)
 * so that icon handles the Wimp reuses are tried too. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define main configure_main
#include "../c/configure"
#undef main

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static int failed, checks;

/* --- a small Wimp ----------------------------------------------------------- */

#define WINDOWS 3
#define SLOTS   1024
#define PAGE_W  1
#define TOOL_W  2

typedef struct {
  int      box[4];
  uint32_t flags;
  bool     deleted;
} fake_icon_t;

static fake_icon_t icons[WINDOWS][SLOTS];
static unsigned    count[WINDOWS];
static long        made[WINDOWS][SLOTS];   /* the handles plugin_icon gave, to clear */
static int         nmade[WINDOWS];
static bool        modern;
static char        started[400];
static int         starts;

static long create(long w, int x0, int y0, int x1, int y1, uint32_t flags)
{
  unsigned i;

  /* "crilp": the first deleted slot first (c.window wimp_win_icon). */
  for (i = 0; i < count[w]; i++)
    if (icons[w][i].deleted)
      break;
  if (i == count[w]) {
    if (count[w] == SLOTS)
      return -1;
    count[w]++;
  }
  icons[w][i] = (fake_icon_t){ { x0, y0, x1, y1 }, flags, false };
  made[w][nmade[w]++] = (long)i;
  return (long)i;
}

static void delete(long w, long i)
{
  icons[w][i].deleted = true;
  /* Deleted from the end: the list shorter by every deleted icon there
   * (c.wimp W_DeleteIcon, s.Wimp02). */
  if ((unsigned)i + 1u == count[w])
    while (count[w] > 0 && icons[w][count[w] - 1].deleted)
      count[w]--;
}

static long icon_at(long w, int x, int y)
{
  for (long i = (long)count[w] - 1; i >= 0; i--) {
    const fake_icon_t *c = &icons[w][i];

    if (!c->deleted && x >= c->box[0] && x < c->box[2] && y >= c->box[1] && y < c->box[3])
      return i;
  }
  return -1;
}

/* The page window: its visible area's left and top, no scroll. */
#define VIS_X0 200
#define VIS_Y1 1000

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror err = { 1, "not here" };
  long    in[10] = { 0 }, out[10] = { 0 };
  long   *to[10] = { 0 };
  va_list ap;
  bool    error = false;

  va_start(ap, mask);
  for (int r = 0; r < 10; r++)
    if (mask & (1u << r))
      in[r] = va_arg(ap, long);
  for (int r = 0; r < 10; r++)
    if (mask & (1u << (31 - r)))
      to[r] = va_arg(ap, long *);
  va_end(ap);

  switch (swi) {
  case Wimp_StartTask:
    snprintf(started, sizeof started, "%s", (const char *)in[0]);
    starts++;
    out[0] = 0x1000 + starts;
    break;
  case Wimp_GetWindowState: {
    int32_t *s = (int32_t *)in[1];

    s[1] = VIS_X0;
    s[2] = VIS_Y1 - 800;
    s[3] = VIS_X0 + 1600;
    s[4] = VIS_Y1;
    s[5] = 0;
    s[6] = 0;
    s[7] = -1;
    s[8] = 1 << 16;
    break;
  }
  case Wimp_GetIconState: {
    int32_t *b = (int32_t *)in[1];

    if (b[0] < 0 || b[0] >= WINDOWS || b[1] < 0 || (unsigned)b[1] >= count[b[0]] || icons[b[0]][b[1]].deleted) {
      error = true;
      break;
    }
    memcpy(&b[2], icons[b[0]][b[1]].box, sizeof icons[0][0].box);
    b[6] = (int32_t)icons[b[0]][b[1]].flags;
    b[7] = b[8] = b[9] = 0;
    break;
  }
  case Wimp_GetCaretPosition: {
    int32_t *c = (int32_t *)in[1];

    c[0] = -1;
    c[1] = -1;
    break;
  }
  case Wimp_TextOp:
    out[0] = 16 * (long)strlen((const char *)in[1]);
    break;
  case OS_ReadModeVariable:
    out[2] = in[1] == 12 ? 1079 : 1;
    break;
  case Territory_Number:
    out[0] = 1;
    break;
  case OS_File:
    /* BootResources:Configure, a directory. */
    out[0] = strcmp((const char *)in[1], "Res:Configure") == 0 ? 2 : 0;
    break;
  case OS_GBPB: {
    /* The plug-ins in it: every one c.configure knows, both Sound pages
     * among them. */
    struct {
      uint32_t load, exec, length, attr, type;
      char     name[64];
    } *e = (void *)in[2];
    long n = sizeof known / sizeof known[0], at = in[4];

    if (at >= n) {
      out[3] = 0;
      out[4] = -1;
      break;
    }
    memset(e, 0, sizeof *e);
    e->type = 2;
    snprintf(e->name, sizeof e->name, "%s", known[at].app);
    out[3] = 1;
    out[4] = at + 1 < n ? at + 1 : -1;
    break;
  }
  case Wimp_GetWindowInfo:
  case MessageTrans_OpenFile:
  case MessageTrans_Lookup:
  case FSLock_Status:
  case TaskManager_EnumerateTasks:
  case Wimp_GetPointerInfo:
    error = true;
    break;
  default:
    break;                      /* done, nothing to say */
  }
  for (int r = 0; r < 10; r++)
    if (to[r] != NULL)
      *to[r] = out[r];
  return error ? &err : NULL;
}

/* --- c.plugin, as much as Configure's window uses ---------------------------- */

static char texts[WINDOWS][SLOTS][64];

bool ui_cards(void) { return modern; }
const char *plugin_message(const char *token)
{
  static char ring[8][64];
  static int  next;

  next = (next + 1) % 8;
  /* The counts are printf formats (Messages Count, Found). */
  if (strcmp(token, "Count") == 0)
    return "%d pages";
  if (strcmp(token, "Found") == 0)
    return "%d of %d";
  snprintf(ring[next], sizeof ring[next], "%s", token);
  return ring[next];
}
long plugin_icon(long window, int x0, int y0, int x1, int y1, uint32_t flags, const char *text,
                 const char *validation)
{
  long h = create(window, x0, y0, x1, y1, flags);

  (void)validation;
  if (h >= 0)
    snprintf(texts[window][h], sizeof texts[0][0], "%s", text);
  return h;
}
long plugin_icon_room(long window, int x0, int y0, int x1, int y1, uint32_t flags, const char *text,
                      const char *validation, size_t room)
{
  (void)room;
  return plugin_icon(window, x0, y0, x1, y1, flags, text, validation);
}
void plugin_icons_clear(long window)
{
  for (int i = 0; i < nmade[window]; i++)
    delete(window, made[window][i]);
  nmade[window] = 0;
}
const char *plugin_get(long window, long icon) { return icon >= 0 ? texts[window][icon] : ""; }
long plugin_window(const char *name) { return strcmp(name, "Toolbar") == 0 ? TOOL_W : -1; }
void plugin_toolbar(long window, long pane, int height) { (void)window; (void)pane; (void)height; }
void plugin_dialogue(long main_window, long dialogue) { (void)main_window; (void)dialogue; }
void plugin_close(long window) { (void)window; }
void plugin_on_resize(void (*resize)(long window, int32_t *open_block)) { (void)resize; }
void plugin_on_key(bool (*k)(long window, long code)) { (void)k; }
void plugin_on_help(const char *(*h)(long window, long icon)) { (void)h; }
void plugin_on_quit(bool (*q)(bool forced)) { (void)q; }
void plugin_on_message(bool (*m)(long reason, int32_t *block)) { (void)m; }
void plugin_on_entering(void (*e)(long window)) { (void)e; }
void plugin_on_front(void (*f)(long window)) { (void)f; }
void plugin_on_idle(void (*i)(void)) { (void)i; }
void plugin_idle_period(int cs) { (void)cs; }
void plugin_also_messages(const int32_t *list, int n) { (void)list; (void)n; }
void plugin_end(void) {}
bool plugin_report(const char *text, bool ask) { (void)text; (void)ask; return false; }
void plugin_inform(const char *text) { (void)text; }
void plugin_set(long window, long icon, const char *text) { (void)window; (void)icon; (void)text; }
void plugin_menu_full(long window, int id, const char *title, const char *const *items, int n, uint32_t shaded,
                      uint32_t ticked, uint32_t dotted, const plugin_submenu_t *subs, int nsubs)
{
  (void)window; (void)id; (void)title; (void)items; (void)n; (void)shaded; (void)ticked; (void)dotted;
  (void)subs; (void)nsubs;
}
_Noreturn void plugin_run(const plugin_t *p, const char *dir_variable, int argc, char *argv[])
{
  (void)p; (void)dir_variable; (void)argc; (void)argv;
  exit(1);
}

/* --- the clicks ---------------------------------------------------------------- */

/* Every icon of a page entry, its middle clicked: the Wimp's icon there
 * must take clicks and be that entry's, and the click must start it. */
static void click_all(const char *style)
{
  int seen[MOST] = { 0 }, clicked = 0;

  for (unsigned i = 0; i < count[PAGE_W]; i++) {
    int  index = 0, at_index = 0, x, y;
    long hit;
    char want[300];

    if (icons[PAGE_W][i].deleted || up_find(PAGE_W, (long)i, &index) != CR_ENTRY)
      continue;
    x = (icons[PAGE_W][i].box[0] + icons[PAGE_W][i].box[2]) / 2;
    y = (icons[PAGE_W][i].box[1] + icons[PAGE_W][i].box[3]) / 2;
    hit = icon_at(PAGE_W, x, y);
    checks++;
    if (hit < 0 || ((icons[PAGE_W][hit].flags >> 12) & 15) == 0 || up_find(PAGE_W, hit, &at_index) != CR_ENTRY ||
        at_index != index) {
      printf("FAIL %s: %s (icon %u) is under icon %ld, which %s\n", style, entries[index].app, i, hit,
             hit < 0 ? "is not there" : ((icons[PAGE_W][hit].flags >> 12) & 15) == 0 ? "takes no clicks"
                                                                                       : "is another's");
      failed++;
      continue;
    }
    starts = 0;
    started[0] = 0;
    (void)click(PAGE_W, hit, 4);
    snprintf(want, sizeof want, "/Res:Configure.%s.!Run -openat ", entries[index].app);
    checks++;
    if (starts != 1 || strncmp(started, want, strlen(want)) != 0) {
      printf("FAIL %s: %s clicked started \"%s\" (%d), not \"%s...\"\n", style, entries[index].app, started,
             starts, want);
      failed++;
      continue;
    }
    seen[index]++;
    clicked++;
  }
  /* Every page listed was clicked (sprite and name: two icons each). */
  for (int k = 0; k < nentries; k++)
    CHECK(seen[k] == 2);
  printf("%s: %d pages, %d icons clicked, each started its page\n", style, nentries, clicked);
}

static bool listed(const char *app)
{
  for (int k = 0; k < nentries; k++)
    if (strcmp(entries[k].app, app) == 0)
      return true;
  return false;
}

static void style(bool cards)
{
  const char *name = cards ? "Modern" : "Classic";

  modern = cards;
  query[0] = 0;
  fill(PAGE_W);
  /* Classic keeps 5.30's Sound page, Modern has the native one. */
  CHECK(listed("!SndSetup") == !cards);
  CHECK(listed("!SoundSetup") == cards);
  CHECK(nentries == (int)(sizeof known / sizeof known[0]) - 1);
  click_all(name);
  /* A search typed and cleared: the window made again over reused
   * handles, and clicked again. */
  snprintf(query, sizeof query, "sound");
  up_show(false);
  CHECK(nshown >= 1 && nshown < nentries);
  query[0] = 0;
  up_show(false);
  CHECK(nshown == nentries);
  click_all(name);
}

int main(void)
{
  setenv("BootResources$Path", "Res:", 1);
  setenv("Configure$Seen", "1", 1);
  style(false);
  style(true);
  style(false);
  printf("clicktest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
