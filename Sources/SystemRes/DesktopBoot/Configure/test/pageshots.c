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
/* pageshots.c: the pages made in the Network page's manner (h.uipage:
 * Scheduled jobs, Firewall, Desktops, Filer, Pinboard), laid out here from
 * models like Andy's machines, with each page's own Messages, and written
 * as icon lists work/shots/<name>.txt that test.netrender draws to PNG
 * files to be looked at beside the Network page's.  It checks what can be
 * checked without eyes: every icon inside its window, every message token
 * found, the lists' rows, and each page's plain C (the job rules, the
 * firewall's rules and commands, the boot files). */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uipage.h"
#include "jobpage.h"
#include "raidpage.h"
#include "firepage.h"
#include "deskpage.h"
#include "timepage.h"
#include "filerpage.h"
#include "pinpage.h"
#include "binpage.h"
#include "syspage.h"
#include "phonepage.h"
#include "castpage.h"
#include "barpage.h"
#include "devpage.h"
#include "themepage.h"
#include "sndpage.h"
#include "prntpage.h"
#include "qpage.h"
#include "secpage.h"

static FILE *out;
static ui_item_t items[512];
static int       nitems;
static int   failed, checks, icons, width = 1600;
static char  messages[64 * 1024];
static char  texts[64 * 1024];
static size_t ntexts;

#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failed++; } } while (0)

static void load_messages(const char *page)
{
  char   path[200];
  FILE  *f;
  size_t n;

  snprintf(path, sizeof path, "../%s/Messages", page);
  f = fopen(path, "rb");
  messages[0] = '\n';
  n = f != NULL ? fread(messages + 1, 1, sizeof messages - 2, f) : 0;
  messages[n + 1] = 0;
  if (f != NULL)
    fclose(f);
  CHECK(n > 0);
}

const char *uk_msg(const char *token)
{
  static char ring[24][256];
  static int  next;
  char        want[80];
  const char *p;

  snprintf(want, sizeof want, "\n%s:", token);
  p = strstr(messages, want);
  if (p == NULL) {
    printf("FAIL no message %s\n", token);
    failed++;
    return token;
  }
  p += strlen(want);
  next = (next + 1) % 24;
  snprintf(ring[next], sizeof ring[next], "%.*s", (int)strcspn(p, "\n"), p);
  return ring[next];
}

void ui_icon(ui_kind_t kind, int x0, int y0, int x1, int y1, const char *text, unsigned fg, unsigned bg,
             bool on, bool shaded, unsigned room, const char *extra, int role, int index)
{
  (void)room;
  icons++;
  checks++;
  if (x0 < 0 || x1 > width || y1 > 0 || x1 <= x0 || y1 <= y0) {
    printf("FAIL icon outside the window or empty: %d %d %d %d [%s]\n", x0, y0, x1, y1, text);
    failed++;
  }
  if (text != NULL && ntexts + strlen(text) + 2 < sizeof texts)
    ntexts += (size_t)sprintf(texts + ntexts, "%s\n", text);
  if (out == NULL || nitems >= 512)
    return;
  {
    ui_item_t *i = &items[nitems++];

    memset(i, 0, sizeof *i);
    i->kind = (int)kind;
    i->box[0] = x0;
    i->box[1] = y0;
    i->box[2] = x1;
    i->box[3] = y1;
    i->fg = fg;
    i->bg = bg;
    i->on = on;
    i->shaded = shaded;
    i->role = role;
    i->index = index;
    snprintf(i->text, sizeof i->text, "%s", text != NULL ? text : "");
    snprintf(i->extra, sizeof i->extra, "%s", extra != NULL ? extra : "");
  }
}

/* The Modern style's cards (CARDS=1 in the environment), as c.uipage
 * makes them. */
bool ui_cards(void)
{
  const char *c = getenv("CARDS");

  return c != NULL && c[0] == '1';
}

/* The card's colour, as c.plugin gives it: 12 on the dark variant
 * (DARK=1 as well), white otherwise. */
unsigned ui_card_colour(void)
{
  const char *d = getenv("DARK");

  return ui_cards() && d != NULL && d[0] == '1' ? 12u : 0u;
}

void ui_target(int which)
{
  (void)which;                     /* the toolbar is drawn over the window's top */
}

static bool showed(const char *want)
{
  return strstr(texts, want) != NULL;
}

/* A window's icons into work/shots/<name>.txt (name NULL: not written). */
static void shot(const char *name, int w, void (*toolbar)(const void *), int (*layout)(const void *),
                 const void *model)
{
  char path[256];
  int  h;

  out = NULL;
  if (name != NULL) {
    snprintf(path, sizeof path, "work/shots/%s.txt", name);
    if ((out = fopen(path, "w")) == NULL) {
      printf("FAIL cannot write %s\n", path);
      failed++;
      return;
    }
  }
  width = w;
  icons = 0;
  ntexts = 0;
  texts[0] = 0;
  nitems = 0;
  if (toolbar != NULL)
    toolbar(model);
  h = layout(model);
  if (out != NULL) {
    if (ui_cards()) {
      h += uk_cards(items, &nitems, 512);
      /* The page's grey behind the cards, first (c.uipage). */
      if (nitems < 512) {
        memmove(&items[1], &items[0], sizeof items[0] * (size_t)nitems);
        nitems++;
        memset(&items[0], 0, sizeof items[0]);
        items[0].kind = UI_RULE;
        items[0].box[1] = -h - 4000;
        items[0].box[2] = w;
        items[0].fg = 7;
        items[0].bg = 2;
      }
    }
    for (int k = 0; k < nitems; k++)
      fprintf(out, "%d %d %d %d %d %u %u %d %d|%s|%s\n", items[k].kind, items[k].box[0], items[k].box[1],
              items[k].box[2], items[k].box[3], items[k].fg, items[k].bg, items[k].on ? 1 : 0,
              items[k].shaded ? 1 : 0, items[k].text, items[k].extra);
    fprintf(out, "# %d %d\n", h, w);
    fclose(out);
    out = NULL;
  }
  CHECK(h > 0 && h < 4000);
  CHECK(icons >= 5 && icons < 320);                    /* c.uipage ICONS */
  if (name != NULL)
    printf("pageshots: %s: %d icons, %d high\n", name, icons, h);
}

/* --- Scheduled jobs ---------------------------------------------------------- */

static void jp_toolbar_v(const void *m) { jp_toolbar(m); }
static int  jp_layout_v(const void *m) { return jp_layout(m); }
static int  jp_dialogue_v(const void *m) { return jp_dialogue(m); }

static void add_job(jp_model_t *m, unsigned id, bool on, const char *as, const char *when, const char *next,
                    const char *last, const char *command)
{
  jp_job_t *j = &m->jobs[m->njobs++];

  memset(j, 0, sizeof *j);
  j->id = id;
  j->on = on;
  snprintf(j->as, sizeof j->as, "%s", as);
  snprintf(j->when, sizeof j->when, "%s", when);
  jp_describe(when, j->when_text, sizeof j->when_text);
  snprintf(j->next_text, sizeof j->next_text, "%s", next);
  snprintf(j->last_text, sizeof j->last_text, "%s", last);
  snprintf(j->command, sizeof j->command, "%s", command);
}

static void jobs(void)
{
  static jp_model_t m;
  jp_edit_t         e;
  char              rule[80];
  const char       *why;

  load_messages("JobSetup");
  memset(&m, 0, sizeof m);
  m.module = true;
  m.admin = true;
  m.selected = 1;
  add_job(&m, 1, true, "andy", "daily 07:30", "05/12/2026 07:30", "04/12/2026 07:30",
          "Run <Choices$Write>.Backup.Nightly");
  add_job(&m, 2, true, "andy", "weekly Mon,Tue,Wed,Thu,Fri 09:00", "07/12/2026 09:00", "",
          "Filer_OpenDir ADFS::HardDisc.$.Home.andy.Work");
  add_job(&m, 3, false, "andy", "every 15", "Off", "03/12/2026 22:15", "Wget -q https://example.org/feed");
  add_job(&m, 4, true, "andy", "login", "At the next log-in", "04/12/2026 08:02", "Desktop_Remind");
  shot("jobs-mine", JP_WIDTH, jp_toolbar_v, jp_layout_v, &m);
  CHECK(showed("Every day at 07:30") && showed("Weekdays at 09:00") && showed("Every 15 minutes") && showed("At log-in"));
  CHECK(showed("Add...") && showed("Edit...") && showed("Remove") && showed("Run now"));

  m.section = JP_MACHINE;
  m.njobs = 0;
  m.selected = 0;
  add_job(&m, 1, true, "root", "daily 03:00", "05/12/2026 03:00", "04/12/2026 03:00", "PkgUpdate -quiet");
  add_job(&m, 2, true, "root", "every 120", "04/12/2026 12:00", "04/12/2026 10:00", "NTP_Sync");
  shot("jobs-machine", JP_WIDTH, jp_toolbar_v, jp_layout_v, &m);
  CHECK(showed("Every 2 hours"));
  m.admin = false;
  shot("jobs-machine-notadmin", JP_WIDTH, jp_toolbar_v, jp_layout_v, &m);
  CHECK(showed("Only an administrator"));
  m.admin = true;

  m.njobs = 0;
  m.section = JP_MINE;
  m.selected = -1;
  shot("jobs-empty", JP_WIDTH, jp_toolbar_v, jp_layout_v, &m);

  /* History, from a log as the module writes it. */
  m.section = JP_HISTORY;
  snprintf(m.log_name, sizeof m.log_name, "ADFS::HardDisc.$.Home.andy.Choices.Scheduler.Log");
  jp_log(&m, "03/12/2026 07:30:00 job 1 (due) started as andy, task 412: Run <Choices$Write>.Backup.Nightly\n"
             "04/12/2026 07:30:01 job 1 (due) started as andy, task 977: Run <Choices$Write>.Backup.Nightly\n"
             "04/12/2026 08:02:13 job 4 (log-in) started as andy, task 1022: Desktop_Remind\n"
             "04/12/2026 09:00:00 job 2 missed: due 75 minutes ago (the machine was off, or its clock moved)\n");
  CHECK(m.nlog == 4);
  CHECK(strcmp(m.log_time[0], "04/12/2026 09:00:00") == 0);
  CHECK(strncmp(m.log_text[0], "job 2 missed", 12) == 0);
  CHECK(strcmp(m.log_time[3], "03/12/2026 07:30:00") == 0);
  shot("jobs-history", JP_WIDTH, jp_toolbar_v, jp_layout_v, &m);

  /* The dialogue's rules, both ways. */
  jp_defaults(&e, 1796382000);                       /* 04/12/2026 11:00 local */
  CHECK(e.kind == JK_DAILY && strcmp(e.time, "11:05") == 0 && strcmp(e.date, "04/12/2026") == 0);
  CHECK(e.days == 0x1F && e.on);
  CHECK(!jp_rule(&e, rule, sizeof rule, &why) && strcmp(why, "NoCommand") == 0);
  snprintf(e.command, sizeof e.command, "Echo hello");
  CHECK(jp_rule(&e, rule, sizeof rule, &why) && strcmp(rule, "daily 11:05") == 0);
  e.kind = JK_WEEKLY;
  e.days = 0x11;
  CHECK(jp_rule(&e, rule, sizeof rule, &why) && strcmp(rule, "weekly Mon,Fri 11:05") == 0);
  e.days = 0;
  CHECK(!jp_rule(&e, rule, sizeof rule, &why) && strcmp(why, "NoDays") == 0);
  e.kind = JK_EVERY;
  snprintf(e.minutes, sizeof e.minutes, "0");
  CHECK(!jp_rule(&e, rule, sizeof rule, &why) && strcmp(why, "BadWhen") == 0);
  snprintf(e.minutes, sizeof e.minutes, "15");
  CHECK(jp_rule(&e, rule, sizeof rule, &why) && strcmp(rule, "every 15") == 0);
  e.kind = JK_ONCE;
  snprintf(e.time, sizeof e.time, "25:00");
  CHECK(!jp_rule(&e, rule, sizeof rule, &why));
  snprintf(e.time, sizeof e.time, "02:30");
  CHECK(jp_rule(&e, rule, sizeof rule, &why) && strcmp(rule, "once 04/12/2026 02:30") == 0);
  e.kind = JK_LOGIN;
  CHECK(jp_rule(&e, rule, sizeof rule, &why) && strcmp(rule, "login") == 0);
  memset(&e, 0, sizeof e);
  CHECK(jp_from_rule("weekly Sat,Sun 10:15", &e) && e.kind == JK_WEEKLY && e.days == 0x60 &&
        strcmp(e.time, "10:15") == 0);
  CHECK(jp_from_rule("once 25/12/2026 08:00", &e) && e.kind == JK_ONCE && strcmp(e.date, "25/12/2026") == 0);
  CHECK(jp_from_rule("every 45", &e) && e.kind == JK_EVERY && strcmp(e.minutes, "45") == 0);
  CHECK(!jp_from_rule("sometimes", &e));

  /* The dialogue, adding to one's own and editing a machine job. */
  m.section = JP_MINE;
  m.editing = m.adding = true;
  jp_defaults(&m.ed, 1796382000);
  shot("jobs-add", JP_DWIDTH, NULL, jp_dialogue_v, &m);
  CHECK(showed("Every day") && showed("Add job"));
  m.section = JP_MACHINE;
  m.adding = false;
  m.ed.kind = JK_WEEKLY;
  m.ed.days = 0x41;
  snprintf(m.ed.command, sizeof m.ed.command, "PkgUpdate -quiet");
  snprintf(m.ed.as, sizeof m.ed.as, "root");
  snprintf(m.ed_error, sizeof m.ed_error, "%s", uk_msg("NoDays"));
  shot("jobs-edit-machine", JP_DWIDTH, NULL, jp_dialogue_v, &m);
  CHECK(showed("Save"));
}

/* --- Firewall ----------------------------------------------------------------- */

static void fp_toolbar_v(const void *m) { fp_toolbar(m); }
static int  fp_layout_v(const void *m) { return fp_layout(m); }
static int  fp_dialogue_v(const void *m) { return fp_dialogue(m); }

static void firewall(void)
{
  static fp_model_t m;
  static char       text[4096];
  fp_set_t          std, s;
  fp_rule_t         r;
  const char       *why;
  /* The module's table on the Pi, 04/12/2026 (*Firewall): the standard
   * rules, SSH from anywhere, 8080 from the local network, 5353/udp any. */
  inetstat_fw_t     head = { FW_ON, 0, 120344, 41, 18, { 0 } };
  inetstat_fwrule_t rules[] = {
    { "ShareFS", 32770, 32771, FWR_UDP, 0, { 0 } }, { "ShareFS", 49171, 49171, FWR_UDP, 0, { 0 } },
    { "SSH", 22, 22, FWR_TCP | FWR_ANY, 0, { 0 } },  { "VNC", 5900, 5901, FWR_TCP, 0, { 0 } },
    { "SMB", 445, 445, FWR_TCP, 0, { 0 } },          { "SMB", 5357, 5357, FWR_TCP, 0, { 0 } },
    { "SMB", 3702, 3702, FWR_UDP, 0, { 0 } },        { "Remote", 5400, 5400, FWR_TCP, 0, { 0 } },
    { "Phone", 1714, 1764, FWR_TCP | FWR_UDP, 0, { 0 } }, { "Cast", 7236, 7243, FWR_TCP, 0, { 0 } },
    { "", 8080, 8080, FWR_TCP | FWR_UDP, 0, { 0 } }, { "", 5353, 5353, FWR_UDP | FWR_ANY, 0, { 0 } },
  };

  load_messages("FireSetup");
  fp_standard(&std);
  CHECK(std.on && std.n == FP_SERVICES && std.rules[0].allow && !std.rules[0].any);
  fp_from_table(&head, rules, sizeof rules / sizeof rules[0], &s);
  CHECK(s.on && !s.log && s.n == FP_SERVICES + 2);
  CHECK(s.rules[1].allow && s.rules[1].any);                    /* SSH from anywhere */
  CHECK(!s.rules[4].allow);                                     /* NFS: no rule, blocked */
  CHECK(s.rules[FP_SERVICES].first == 8080 && s.rules[FP_SERVICES].protocols == (FWR_TCP | FWR_UDP) && !s.rules[FP_SERVICES].any);
  CHECK(s.rules[FP_SERVICES + 1].first == 5353 && s.rules[FP_SERVICES + 1].protocols == FWR_UDP && s.rules[FP_SERVICES + 1].any);
  CHECK(!fp_same(&s, &std));
  /* From the standard rules to the Pi's, and back: only what differs. */
  CHECK(fp_commands(&std, &s, text, sizeof text) == 5);
  CHECK(strcmp(text, "Firewall deny SSH\nFirewall allow SSH any\nFirewall deny NFS\n"
                     "Firewall allow 8080 local\nFirewall allow 5353/udp any\n") == 0);
  CHECK(fp_commands(&s, &std, text, sizeof text) == 5);
  CHECK(strstr(text, "Firewall allow NFS local\n") != NULL && strstr(text, "Firewall deny 5353/udp\n") != NULL);
  CHECK(fp_commands(&s, &s, text, sizeof text) == 0 && text[0] == 0);
  /* Off: off first; on: on last, after its rules are open. */
  std.on = false;
  CHECK(fp_commands(&s, &std, text, sizeof text) == 6 && strncmp(text, "Firewall off\n", 13) == 0);
  CHECK(fp_commands(&std, &s, text, sizeof text) == 6 && strstr(text, "Firewall on\n") != NULL &&
        strcmp(strstr(text, "Firewall on\n"), "Firewall on\n") == 0);
  fp_boot(&s, text, sizeof text);
  CHECK(strstr(text, "X Firewall reset\nX Firewall allow SSH any\nX Firewall deny NFS\n"
                     "X Firewall allow 8080 local\nX Firewall allow 5353/udp any\n") != NULL);
  CHECK(strstr(text, "Firewall off") == NULL && strstr(text, "log on") == NULL);
  /* Ports, and putting a rule in. */
  memset(&r, 0, sizeof r);
  r.service = -1;
  CHECK(fp_parse_ports("6000-6010", &r) && r.first == 6000 && r.last == 6010);
  CHECK(fp_parse_ports(" 8080 ", &r) && r.first == 8080 && r.last == 8080);
  CHECK(!fp_parse_ports("0", &r) && !fp_parse_ports("70000", &r) && !fp_parse_ports("10-5", &r) &&
        !fp_parse_ports("http", &r));
  r.protocols = FWR_TCP;
  fp_from_table(&head, rules, sizeof rules / sizeof rules[0], &s);
  r.protocols = FWR_TCP | FWR_UDP;
  CHECK(!fp_put(&s, &r, true, -1, &why) && strcmp(why, "Already") == 0);
  r.protocols = 0;
  CHECK(!fp_put(&s, &r, true, -1, &why) && strcmp(why, "BadProtocol") == 0);
  r.first = r.last = 6000;
  r.protocols = FWR_TCP;
  CHECK(fp_put(&s, &r, true, -1, &why) && s.n == FP_SERVICES + 3);
  r.service = 4;                                                /* NFS allowed again, from anywhere */
  r.allow = true;
  r.any = true;
  CHECK(fp_put(&s, &r, true, -1, &why) && s.rules[4].allow && s.rules[4].any && s.n == FP_SERVICES + 3);

  memset(&m, 0, sizeof m);
  m.admin = m.available = true;
  fp_from_table(&head, rules, sizeof rules / sizeof rules[0], &m.now);
  m.page = m.now;
  m.passed = 120344;
  m.dropped = 41;
  m.flows = 18;
  m.selected = 1;
  shot("firewall-rules", FP_WIDTH, fp_toolbar_v, fp_layout_v, &m);
  CHECK(showed("Firewall on") && showed("ShareFS") && showed("5353") && showed("Anywhere") && showed("Block"));
  m.page.rules[2].allow = false;
  shot("firewall-rules-changed", FP_WIDTH, fp_toolbar_v, fp_layout_v, &m);
  CHECK(showed("Changes are used when you click Set."));
  m.page = m.now;
  m.section = FP_SEC_STATUS;
  shot("firewall-status", FP_WIDTH, fp_toolbar_v, fp_layout_v, &m);
  CHECK(showed("120344") && showed("Log what is dropped"));
  m.section = FP_SEC_RULES;
  m.admin = false;
  m.page.on = false;
  shot("firewall-off-notadmin", FP_WIDTH, fp_toolbar_v, fp_layout_v, &m);
  CHECK(showed("The firewall is off"));
  m.admin = true;
  m.page.on = true;
  m.available = false;
  shot("firewall-none", FP_WIDTH, fp_toolbar_v, fp_layout_v, &m);
  m.available = true;

  /* The dialogue: new ports; a service being blocked. */
  m.editing = m.adding = true;
  memset(&m.ed, 0, sizeof m.ed);
  m.ed.service = -1;
  m.ed.protocols = FWR_TCP;
  m.ed.allow = true;
  snprintf(m.ed_ports, sizeof m.ed_ports, "6000-6010");
  shot("firewall-add", FP_DWIDTH, NULL, fp_dialogue_v, &m);
  CHECK(showed("Add rule") && showed("Both"));
  m.adding = false;
  m.ed = m.page.rules[4];
  m.ed_ports[0] = 0;
  shot("firewall-edit-service", FP_DWIDTH, NULL, fp_dialogue_v, &m);
  CHECK(showed("NFS") && showed("The service's own"));
}

/* --- Desktops ------------------------------------------------------------------- */

static void dp_toolbar_v(const void *m) { dp_toolbar(m); }
static int  dp_layout_v(const void *m) { return dp_layout(m); }

static void desktops(void)
{
  static dp_model_t m;
  char              text[2400];

  load_messages("DeskSetup");
  memset(&m, 0, sizeof m);
  m.have = true;
  m.now_count = m.count = 4;
  m.now_showing = 2;
  m.selected = 1;
  m.now_snap = m.snap = true;
  m.now_keys = m.keys = true;
  snprintf(m.count_text, sizeof m.count_text, "4");
  CHECK(!dp_changed(&m));
  shot("desks", DP_WIDTH, dp_toolbar_v, dp_layout_v, &m);
  CHECK(showed("Desktop 2") && showed("Showing now") && showed("Win+Ctrl+4") && showed("Showing desktop 2 of 4"));
  m.count = 6;
  snprintf(m.count_text, sizeof m.count_text, "6");
  CHECK(dp_changed(&m));
  shot("desks-more", DP_WIDTH, dp_toolbar_v, dp_layout_v, &m);
  CHECK(showed("When you click Set") && showed("Changes are used when you click Set."));
  dp_command(&m, text, sizeof text);
  CHECK(strcmp(text, "WimpDesktops 6 Snap On Keys On") == 0);
  m.snap = false;
  dp_boot(&m, text, sizeof text);
  CHECK(strstr(text, "\nX WimpDesktops 6 Snap Off Keys On\n") != NULL);
  m.section = DP_SEC_SNAP;
  shot("desks-snap", DP_WIDTH, dp_toolbar_v, dp_layout_v, &m);
  CHECK(showed("Win+Ctrl+Shift+Left or Right") && showed("Snap windows dragged"));
  /* Notifications (Doc.Plans.Notifications): the section, the command and
   * the boot file's line. */
  m.note_have = true;
  m.now_toasts = m.toasts = true;
  m.now_pos = m.pos = 0;
  m.apps = 2;
  snprintf(m.app[0].name, sizeof m.app[0].name, "Wi-Fi");
  m.app[0].on = m.app[0].now_on = true;
  snprintf(m.app[1].name, sizeof m.app[1].name, "Recorder");
  m.app[1].on = m.app[1].now_on = true;
  m.app_selected = 1;
  m.snap = true;
  m.count = m.now_count;
  CHECK(!dp_changed(&m) && !dp_note_changed(&m));
  m.section = DP_SEC_NOTE;
  shot("desks-notify", DP_WIDTH, dp_toolbar_v, dp_layout_v, &m);
  CHECK(showed("Show notifications as pop-ups") && showed("Top right") && showed("Recorder") &&
        showed("Do not disturb") && showed("Turn off"));
  m.app[1].on = false;
  m.dnd = true;
  m.pos = 1;
  CHECK(dp_note_changed(&m) && dp_changed(&m));
  dp_note_command(&m, text, sizeof text);
  CHECK(strcmp(text, "NotifyConfig -toasts on -position br -dnd on -app \"Wi-Fi\" on -app \"Recorder\" off") == 0);
  dp_boot(&m, text, sizeof text);
  CHECK(strstr(text, "\nX NotifyConfig -toasts on -position br -dnd on") != NULL);
  shot("desks-notify-off", DP_WIDTH, dp_toolbar_v, dp_layout_v, &m);
  CHECK(showed("Turn on"));
  m.note_have = false;
  m.have = false;
  m.section = DP_SEC_DESKS;
  shot("desks-none", DP_WIDTH, dp_toolbar_v, dp_layout_v, &m);
  /* The Windows page's old line taken out, the rest kept. */
  CHECK(dp_strip("| x\nX WimpEffects Shadows On\nX WimpDesktops 4 Snap On Keys On\nX WimpCompose Engine Default\n",
                 text, sizeof text));
  CHECK(strcmp(text, "| x\nX WimpEffects Shadows On\nX WimpCompose Engine Default\n") == 0);
  CHECK(!dp_strip("X WimpEffects Shadows On\n", text, sizeof text) && strcmp(text, "X WimpEffects Shadows On\n") == 0);
}

/* --- Filer ------------------------------------------------------------------------ */

static void fl_toolbar_v(const void *m) { fl_toolbar(m); }
static int  fl_layout_v(const void *m) { return fl_layout(m); }
static int  fl_dialogue_v(const void *m) { return fl_dialogue(m); }

static void filer(void)
{
  static fl_model_t    m;
  static char          text[4096];
  fl_settings_t        s;
  const char          *why;
  /* A FlrSetup as 5.30's page writes it, with a line of the person's own. */
  static const char old[] =
    "Filer_Options -ConfirmDeletes -Verbose -Newer\n"
    "Filer_Truncation -LargeIconDisplay 300 -SmallIconDisplay 400 -FullInfoDisplay 4096\n"
    "Filer_Layout -SmallIcons -SortByDate -ReverseSort\n"
    "Filer_DClickHold 30\n"
    "Filer_Visibility -ExcludeOS\n"
    "Echo mine\n";

  load_messages("FilerSetup");
  fl_defaults(&s);
  CHECK(s.display == FL_LARGE && s.sort == FL_BY_NAME && s.multitask && s.verbose && s.newer && !s.confirm);
  CHECK(s.large_width == 256 && s.small_width == 256 && s.full_width == 4096 && s.dclick_secs == 2);
  fl_read_filer(old, &s);
  CHECK(s.confirm && s.confirm_deletes && s.verbose && s.newer && !s.force && !s.faster);
  CHECK(s.large_width == 300 && s.small_width == 400);
  CHECK(s.display == FL_SMALL && s.sort == FL_BY_DATE && s.reverse && !s.numerical);
  CHECK(s.dclick && s.dclick_secs == 3 && s.hide_os);
  fl_read_filer("Filer_Layout -FI -SBS -NS\n", &s);              /* the abbreviations */
  CHECK(s.display == FL_FULL && s.sort == FL_BY_SIZE && s.numerical && !s.reverse);
  fl_read_filer(old, &s);
  fl_write_filer(&s, old, text, sizeof text);
  CHECK(strcmp(text, "Filer_Options -ConfirmDeletes -Verbose -Newer\n"
                     "Filer_Truncation -LargeIconDisplay 300 -SmallIconDisplay 400 -FullInfoDisplay 4096\n"
                     "Filer_Layout -SmallIcons -SortByDate -ReverseSort\n"
                     "Filer_DClickHold 30\n"
                     "Filer_Visibility -ExcludeOS -HideSystem -DiscBadges\n"
                     "Echo mine\n") == 0);
  /* Show system folders (RemovedInUse at a disc's root): kept through a read and a write. */
  CHECK(!s.show_system);
  fl_read_filer("Filer_Visibility -IncludeOS -ShowSystem\n", &s);
  CHECK(s.show_system && !s.hide_os);
  fl_filer_commands(&s, text, sizeof text);
  CHECK(strstr(text, "Filer_Visibility -IncludeOS -ShowSystem -DiscBadges\n") != NULL);
  /* The icon bar discs' filing system circles (Doc.Plans.FSBadge): on by
   * default and with neither switch, off only with -NoDiscBadges. */
  CHECK(s.disc_badges);
  fl_read_filer("Filer_Visibility -IncludeOS -NoDiscBadges\n", &s);
  CHECK(!s.disc_badges);
  fl_filer_commands(&s, text, sizeof text);
  CHECK(strstr(text, "-HideSystem -NoDiscBadges\n") != NULL);
  fl_read_filer("Filer_Visibility -IncludeOS -ShowSystem\n", &s);
  fl_read_filer(old, &s);
  CHECK(!s.show_system && s.hide_os);
  s.dclick = false;
  s.confirm = false;
  fl_filer_commands(&s, text, sizeof text);
  CHECK(strstr(text, "Filer_DClickHold 0\n") != NULL && strstr(text, "Filer_Options -Verbose -Newer\n") != NULL);
  /* CMOS &1C: bit 2 set is not multitasking, bit 1 solid drags. */
  s.multitask = true;
  s.solid = true;
  CHECK(fl_cmos(&s, 0x84) == 0x82);
  s.multitask = false;
  s.solid = false;
  CHECK(fl_cmos(&s, 0x02) == 0x04);
  fl_from_cmos(&s, 0x02);
  CHECK(s.multitask && s.solid);
  /* Choices:FileIndex, the HotKey line kept. */
  fl_read_index("Root ADFS::HardDisc.$.Projects\nExclude ADFS::HardDisc.$.Home.andy.Mail\nContent off\n"
                "HotKey &1EB\n", &s);
  CHECK(s.nroots == 1 && s.nexcludes == 1 && !s.content && !s.hidden && s.hotkey == 0x1EB);
  CHECK(fl_add_dir(s.roots, &s.nroots, "SDFS::Card.$.Photos", &why) && s.nroots == 2);
  CHECK(!fl_add_dir(s.roots, &s.nroots, "sdfs::card.$.photos", &why) && strcmp(why, "Already") == 0);
  CHECK(!fl_add_dir(s.roots, &s.nroots, "", &why) && strcmp(why, "NoFolder") == 0);
  fl_write_index(&s, "Root old\nHotKey &1EB\nContent on\n", text, sizeof text);
  CHECK(strcmp(text, "Root ADFS::HardDisc.$.Projects\nRoot SDFS::Card.$.Photos\n"
                     "Exclude ADFS::HardDisc.$.Home.andy.Mail\nScope disc\nContent off\nHidden off\nHotKey &1EB\n") == 0);
  fl_remove_dir(s.roots, &s.nroots, 0);
  CHECK(s.nroots == 1 && strcmp(s.roots[0], "SDFS::Card.$.Photos") == 0);
  fl_key_name(0x1EB, text, sizeof text);
  CHECK(strcmp(text, "Ctrl+F11") == 0);
  fl_key_name(0x1DC, text, sizeof text);
  CHECK(strcmp(text, "Shift+F12") == 0);
  fl_from_thumb_vars(&s, 1, 128);
  fl_thumbs_command(&s, text, sizeof text);
  CHECK(strcmp(text, "Filer_Thumbnails -On -Limit 128 -NoVideo") == 0);

  memset(&m, 0, sizeof m);
  fl_defaults(&m.now);
  fl_read_filer(old, &m.now);
  fl_read_index("Root ADFS::HardDisc.$.Projects\nExclude ADFS::HardDisc.$.Home.andy.Mail\nHotKey &1EB\n", &m.now);
  m.page = m.now;
  m.archivefs = m.indexer = true;
  snprintf(m.index_state, sizeof m.index_state, "40512 objects in 3208 directories; the indexer is up to date");
  snprintf(m.large_text, sizeof m.large_text, "300");
  snprintf(m.small_text, sizeof m.small_text, "400");
  snprintf(m.secs_text, sizeof m.secs_text, "3");
  snprintf(m.limit_text, sizeof m.limit_text, "64");
  m.archive_selected = 6;
  m.root_selected = m.exclude_selected = -1;
  m.page.archive[6] = false;
  shot("filer-windows", FL_WIDTH, fl_toolbar_v, fl_layout_v, &m);
  CHECK(showed("Small icons") && showed("Date") && showed("Changes are used when you click Set."));
  m.section = FL_SEC_OPS;
  shot("filer-ops", FL_WIDTH, fl_toolbar_v, fl_layout_v, &m);
  CHECK(showed("only deletes") && showed("Make file operations multitask"));
  m.section = FL_SEC_ARCHIVES;
  shot("filer-archives", FL_WIDTH, fl_toolbar_v, fl_layout_v, &m);
  CHECK(showed("RAR (read only)") && showed("A file") && showed("Zip (&A91)"));
  m.section = FL_SEC_SEARCH;
  m.root_selected = 0;
  shot("filer-search", FL_WIDTH, fl_toolbar_v, fl_layout_v, &m);
  CHECK(showed("Your home directory (always)") && showed("Ctrl+F11") && showed("ADFS::HardDisc.$.Projects"));
  m.section = FL_SEC_THUMBS;
  m.page = m.now;
  shot("filer-thumbs", FL_WIDTH, fl_toolbar_v, fl_layout_v, &m);
  CHECK(showed("Clear the cache"));
  m.editing = true;
  m.adding_exclude = true;
  snprintf(m.ed_dir, sizeof m.ed_dir, "ADFS::HardDisc.$.Home.andy.Scratch");
  shot("filer-add-folder", FL_DWIDTH, NULL, fl_dialogue_v, &m);
}

/* --- Pinboard ------------------------------------------------------------------- */

static void pp_toolbar_v(const void *m) { pp_toolbar(m); }
static int  pp_layout_v(const void *m) { return pp_layout(m); }
static int  pp_dialogue_v(const void *m) { return pp_dialogue(m); }

static void pinboard(void)
{
  static pp_model_t m;
  static char       text[1200];
  pp_settings_t     s;
  /* The Pi's files, 04/12/2026: PinSetup's texture 1, then the Modern
   * theme's ThemeWall over it. */
  static const char pinsetup[] =
    "PinboardOptions -G -ITBR -ISV -TTBR -TSV\n"
    "Backdrop -T BootResources:Configure.Textures.T1 -Colour &77777700  -TextColour &ffffff00\n";
  static const char wall[] =
    "| Written by Configure's Theme page (!ThmeSetup): the Modern theme's wallpaper.\n"
    "X Backdrop -Scale BootResources:!ThemeDefs.Themes.Modern.Backdrop\n";

  load_messages("PinSetup");
  memset(&m, 0, sizeof m);
  m.panel_sel = -1;
  snprintf(m.theme_leaf[0], 32, "Modern.Backdrop");
  snprintf(m.theme_name[0], 48, "Modern (light)");
  snprintf(m.theme_leaf[1], 32, "ModernDark.Backdrop");
  snprintf(m.theme_name[1], 48, "Modern (dark)");
  snprintf(m.theme_leaf[2], 32, "Modern.Pastel");
  snprintf(m.theme_name[2], 48, "Modern (light): Pastel");
  m.nthemes = 3;
  /* Then the rest of Themes.Modern and Themes.ModernDark (Desktop Boot
   * Themes: eight each), as c.pinsetup finds them. */
  {
    static const char *const more[] = { "Aurora", "Contour", "Dunes", "Horizon", "Petals", "Prism" };

    snprintf(m.theme_leaf[m.nthemes++], 32, "ModernDark.Pastel");
    for (int i = 0; i < 6; i++) {
      snprintf(m.theme_leaf[m.nthemes++], 32, "Modern.%s", more[i]);
      snprintf(m.theme_leaf[m.nthemes++], 32, "ModernDark.%s", more[i]);
    }
  }
  m.ntiles = 7;
  pp_pictures(&m);
  CHECK(m.npics == 8 && strcmp(m.pic_name[0], "Waves") == 0 && m.pic_light[1] && m.pic_dark[1]);
  snprintf(m.theme_picture, sizeof m.theme_picture, "Backdrop");
  m.displays = 1;
  pp_defaults(&s);
  pp_read(pinsetup, &s, m.theme_leaf, m.nthemes);
  CHECK(s.kind == PK_TILE && s.index == 1 && !s.lighter && s.colour == 0x77777700u && s.text == 0xffffff00u);
  CHECK(s.grid && s.iconise_to == 5 && s.iconise_vertical && s.tidy_to == 3 && s.tidy_vertical);
  pp_commands(&s, &m, text, sizeof text);
  CHECK(strcmp(text, pinsetup) == 0);                       /* 5.30's own lines, byte for byte */
  CHECK(pp_read_wall(wall, &s, m.theme_leaf, m.nthemes));
  CHECK(s.kind == PK_THEME && s.index == 0 && s.fit == PF_SCALE);
  CHECK(pp_row_of(&m, &s) == 0);
  /* The Theme page's other picture, written in ThemeWall, is found and in use. */
  CHECK(pp_read_wall("X Backdrop -Scale BootResources:!ThemeDefs.Themes.Modern.Pastel\n", &s, m.theme_leaf,
                     m.nthemes));
  CHECK(s.kind == PK_THEME && s.index == 2 && pp_row_of(&m, &s) == 2);
  pp_read("Backdrop -T BootResources:Configure.Textures.T4L\n", &s, m.theme_leaf, m.nthemes);
  CHECK(s.kind == PK_TILE && s.index == 4 && s.lighter && pp_row_of(&m, &s) == m.nthemes + 3);
  pp_read("Backdrop -C ADFS::HardDisc.$.Home.andy.Pictures.Hills -Colour &00000000\n", &s, m.theme_leaf,
          m.nthemes);
  CHECK(s.kind == PK_OWN && s.fit == PF_CENTRE && strcmp(s.own, "ADFS::HardDisc.$.Home.andy.Pictures.Hills") == 0);
  CHECK(pp_row_of(&m, &s) == pp_rows(&m) - 1);
  pp_read("Backdrop -Remove -Colour &99440000\n", &s, m.theme_leaf, m.nthemes);
  CHECK(s.kind == PK_COLOUR && s.colour == 0x99440000u);
  s.kind = PK_THEME;
  s.index = 1;
  s.fit = PF_SCALE;
  pp_commands(&s, &m, text, sizeof text);
  CHECK(strstr(text, "\nBackdrop -S BootResources:!ThemeDefs.Themes.ModernDark.Backdrop -Colour &99440000 ") != NULL);

  pp_defaults(&m.now);
  pp_read(pinsetup, &m.now, m.theme_leaf, m.nthemes);
  (void)pp_read_wall(wall, &m.now, m.theme_leaf, m.nthemes);
  m.page = m.now;
  /* The Background section (Doc.Plans.PinboardPage): the Pi's files,
   * Classic's texture 1 under the Modern theme's picture. */
  m.page.modern = m.now.modern = true;
  pp_desk_defaults(&m.now, true);
  m.page = m.now;
  {
    int kind = -1, which = -1;

    CHECK(pp_bg_mode(&m.page) == PB_PICTURE && pp_tile_of(&m, &m.page, &kind, &which) && kind == PT_THEME &&
          which == 0);
    pp_choose_tile(&m, &m.page, PT_THEME, 4);                 /* Dunes: the pair */
    CHECK(m.page.wall == PW_PAIR && strcmp(m.page.light, PP_THEME_DIR "Modern.Dunes") == 0 &&
          strcmp(m.page.dark, PP_THEME_DIR "ModernDark.Dunes") == 0 && m.page.kind == PK_THEME);
    CHECK(pp_tile_of(&m, &m.page, &kind, &which) && kind == PT_THEME && which == 4);
    pp_commands(&m.page, &m, text, sizeof text);
    CHECK(strstr(text, "Backdrop -S " PP_THEME_DIR "Modern.Dunes ") != NULL);
    shot("pinboard-background", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Dunes") && showed("Waves") && showed("Texture 7") && showed("Add picture..."));
    pp_choose_tile(&m, &m.page, PT_TEXTURE, 3);
    CHECK(m.page.wall == PW_BACKDROP && m.page.kind == PK_TILE && m.page.index == 3);
    m.page.wfit = PF_SCALE;
    shot("pinboard-texture", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Changes are used when you click Set."));
    CHECK(showed("Tiled") && !showed("Scaled"));          /* a texture always tiles */
    snprintf(m.page.own, sizeof m.page.own, "ADFS::SD.$.Home.andy.Pictures.Hills");
    pp_choose_tile(&m, &m.page, PT_OWN, 0);
    snprintf(m.page.dark, sizeof m.page.dark, "ADFS::SD.$.Home.andy.Pictures.HillsNight");
    CHECK(m.page.wall == PW_PAIR && pp_tile_of(&m, &m.page, &kind, &which) && kind == PT_OWN);
    shot("pinboard-own-picture", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Hills") && showed("In dark mode"));
    pp_choose_mode(&m, &m.page, PB_COLOUR);
    pp_choose_colour(&m.page, PC_FILL, 0x6B4A3B00u);
    CHECK(pp_bg_mode(&m.page) == PB_COLOUR && m.page.colour == 0x6B4A3B00u);
    shot("pinboard-colour", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    pp_choose_colour(&m.page, PC_FILL, 0x40206000u);          /* none of the presets: the custom swatch */
    shot("pinboard-colour-custom", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    pp_choose_mode(&m, &m.page, PB_GRADIENT);
    pp_choose_colour(&m.page, PC_FILL, 0x6B4A3B00u);
    shot("pinboard-gradient", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    pp_choose_mode(&m, &m.page, PB_SLIDES);
    snprintf(m.page.slides, sizeof m.page.slides, "ADFS::SD.$.Home.andy.Pictures.Holiday");
    shot("pinboard-slideshow", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Holiday") && showed("30 minutes"));
    pp_choose_mode(&m, &m.page, PB_PICTURE);
    CHECK(pp_bg_mode(&m.page) == PB_PICTURE && pp_tile_of(&m, &m.page, &kind, &which) && kind == PT_OWN);
    /* Classic: 5.30's texture 1, its own section of the desktop's file. */
    m.page = m.now;
    m.page.modern = false;
    pp_desk_defaults(&m.page, false);
    pp_read(pinsetup, &m.page, m.theme_leaf, m.nthemes);
    CHECK(pp_tile_of(&m, &m.page, &kind, &which) && kind == PT_TEXTURE && which == 1);
    shot("pinboard-background-classic", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    m.page = m.now;
  }
  m.section = PP_SEC_ICONS;
  shot("pinboard-icons", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
  CHECK(showed("The bottom right corner") && showed("Colour of icons' names"));
  m.editing = true;
  shot("pinboard-own", PP_DWIDTH, NULL, pp_dialogue_v, &m);
  m.editing = false;

  /* The desktop's settings (tpin0512): Classic's defaults are 5.30's,
   * Modern's the modern desktop; each style keeps its own section, and
   * the widgets keep their places. */
  {
    static char   desk[4096], wid[1024];
    pp_settings_t c, d;

    memset(&c, 0, sizeof c);
    pp_defaults(&c);
    CHECK(!c.modern && !c.folder && !c.stacks && !c.menu && !c.list_min && c.wall == PW_BACKDROP && c.sort == PS_NONE);
    d = c;
    d.modern = true;
    pp_defaults(&d);
    CHECK(d.modern && d.folder && d.list_min && d.wall == PW_THEME && d.sort == PS_NAME && d.grid);
    d.stacks = true;
    d.wall = PW_PAIR;
    snprintf(d.light, sizeof d.light, "ADFS::HardDisc.$.Pictures.Day");
    snprintf(d.dark, sizeof d.dark, "ADFS::HardDisc.$.Pictures.Night");
    pp_panels_builtin(&m);
    d.panel_on[0] = true;
    pp_desk_file("[Classic]\nFolder 1\nMenu 1\n[Modern]\nStacks 0\n", &d, desk, sizeof desk);
    CHECK(strstr(desk, "[Classic]\nFolder 1\nMenu 1\n") != NULL && strstr(desk, "Stacks 0") == NULL);
    CHECK(strstr(desk, "[Modern]\n") != NULL && strstr(desk, "Stacks 1\n") != NULL &&
          strstr(desk, "Wallpaper Pair\n") != NULL && strstr(desk, "Dark ADFS::HardDisc.$.Pictures.Night\n") != NULL);
    memset(&c, 0, sizeof c);
    c.modern = true;
    pp_defaults(&c);
    pp_desk_read(desk, &c);
    CHECK(c.stacks && c.wall == PW_PAIR && strcmp(c.dark, d.dark) == 0 && c.folder);
    memset(&c, 0, sizeof c);
    pp_defaults(&c);
    pp_desk_read(desk, &c);
    CHECK(!c.modern && c.folder && c.menu && !c.stacks && c.wall == PW_BACKDROP);
    /* The placement file (Doc.Plans.PinboardPanels 11): this style's
     * section written in the panels' form, the other kept as it was;
     * today's lines read as Pinboard.<name>, so nobody's layout moves. */
    pp_widgets_file("[Classic]\nNotes 1 5 6\n[Modern]\nClock 0 900 1000\nNotes 1 10 20\n", &m, &d, wid, sizeof wid);
    CHECK(strstr(wid, "[Classic]\nNotes 1 5 6\n") != NULL);
    CHECK(strstr(wid, "[Modern]\nPinboard.Clock 1 1 primary 900 1000 - -\n") != NULL &&
          strstr(wid, "Pinboard.Notes 1 0 primary 10 20 - -\n") != NULL && strstr(wid, "Pinboard.Weather") == NULL);
    c.modern = true;
    pp_widgets_read(wid, &m, &c);
    CHECK(c.panel_on[0] && !c.panel_on[6]);
    c.modern = false;
    pp_widgets_read(wid, &m, &c);
    CHECK(!c.panel_on[0] && c.panel_on[6]);
    /* The one Battery and network card ("Status", until 07/12/2026) is
     * the Battery, System and Network cards, the battery where it was. */
    memset(&c, 0, sizeof c);
    c.modern = true;
    pp_widgets_read("[Modern]\nClock 1 -1 -1\nStatus 1 300 400\nNotes 0 -1 -1\n", &m, &c);
    CHECK(c.panel_on[0] && c.panel_on[2] && c.panel_on[3] && c.panel_on[4] && !c.panel_on[6]);
    pp_widgets_file("[Modern]\nClock 1 -1 -1\nStatus 1 300 400\nNotes 0 -1 -1\n", &m, &c, wid, sizeof wid);
    CHECK(strstr(wid, "Pinboard.Battery 1 1 primary 300 400 - -\n") != NULL &&
          strstr(wid, "Pinboard.System 1 1 primary - - - -\n") != NULL &&
          strstr(wid, "Pinboard.Network 1 1 primary - - - -\n") != NULL && strstr(wid, "Status") == NULL);
    pp_widgets_read("[Modern]\nStatus 1 300 400\nBattery 0 -1 -1\n", &m, &c);
    CHECK(!c.panel_on[2] && !c.panel_on[3]);
    /* Another provider's types (from the Pinboard, Pinboard_PanelEnumerate):
     * a second instance of a type with Multiple, and an instance of a type
     * the page has no row for kept as it was. */
    {
      int row = pp_panel_add(&m, "PanelDemo.Status", "Demo status", "PanelDemo", 1,
                             PINPANEL_INFO_RUNNING | PINPANEL_INFO_SETTINGS, 2);
      int clock = pp_panel_add(&m, "PanelDemo.Clock", "Demo clock", "PanelDemo", 1,
                               PINPANEL_INFO_RUNNING | PINPANEL_INFO_DRAWN | PINPANEL_INFO_MULTIPLE | PINPANEL_INFO_SETTINGS,
                               3);
      int again;

      memset(&c, 0, sizeof c);
      c.modern = true;
      pp_widgets_read("[Modern]\nPinboard.Clock 1 1 primary - - - -\nPanelDemo.Clock 1 1 primary 100 900 400 400\n"
                      "Other.Thing 1 1 primary 5 6 - -\n", &m, &c);
      CHECK(c.panel_on[0] && c.panel_on[clock] && !c.panel_on[row] && pp_panel_row(&m, "Other.Thing", 1) < 0);
      again = pp_panel_more(&m, &c, clock);
      CHECK(again == clock + 1 && m.panels[again].number == 2 && c.panel_on[again]);
      CHECK(pp_panel_more(&m, &c, row) == row && c.panel_on[row] && pp_panel_more(&m, &c, row) < 0);
      pp_widgets_file("[Modern]\nPinboard.Clock 1 1 primary - - - -\nPanelDemo.Clock 1 1 primary 100 900 400 400\n"
                      "Other.Thing 1 1 primary 5 6 - -\n", &m, &c, wid, sizeof wid);
      CHECK(strstr(wid, "PanelDemo.Clock 1 1 primary 100 900 400 400\n") != NULL &&
            strstr(wid, "Other.Thing 1 1 primary 5 6 - -\n") != NULL &&
            strstr(wid, "PanelDemo.Clock 2 1 primary - - - -\n") != NULL &&
            strstr(wid, "PanelDemo.Status 1 1 primary - - - -\n") != NULL);
    }
    {
      uint32_t rgb = 0;
      char     t[16];

      CHECK(pp_rgb_of("&3B4A6B", &rgb) && rgb == 0x6B4A3B00u);
      pp_rgb_text(rgb, t, sizeof t);
      CHECK(strcmp(t, "&3B4A6B") == 0);
    }
    m.page = d;
    m.now = d;
    m.section = PP_SEC_DESKTOP;
    shot("pinboard-desktop", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Show the files in my Desktop folder") && showed("Keep them arranged"));
    m.section = PP_SEC_WIDGETS;
    /* The mock-up's state (Doc.Plans.PinboardPanels 10): the clock, the
     * weather and the system card on, PanelDemo's status card on and two
     * of its clocks, the second clock selected. */
    for (int i = 0; i < m.npanels; i++)
      m.page.panel_on[i] = false;
    m.page.panel_on[0] = m.page.panel_on[1] = m.page.panel_on[3] = true;
    m.page.panel_on[pp_panel_row(&m, "PanelDemo.Status", 1)] = true;
    m.page.panel_on[pp_panel_row(&m, "PanelDemo.Clock", 1)] = true;
    m.page.panel_on[pp_panel_row(&m, "PanelDemo.Clock", 2)] = true;
    m.now = m.page;
    m.panel_sel = pp_panel_row(&m, "PanelDemo.Clock", 2);
    m.panels[m.panel_sel].handle = 7;
    shot("pinboard-widgets", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Clock and calendar") && showed("Weather for") && showed("Celsius") && !showed("Found:"));
    CHECK(showed("Demo clock 2") && showed("PanelDemo") && showed("The desktop") && showed("Settings..."));
    m.panel_sel = -1;
    /* The weather card's place as a name, its units, and the place the
     * Pinboard found for it (Choices:Pinboard.Weather; Andy, 06/12/2026:
     * the card did nothing, and wanted two numbers for its place). */
    {
      static char   again[4096];
      pp_settings_t w = d;

      w.panel_on[1] = true;
      snprintf(w.place, sizeof w.place, "Leeds, UK");
      w.fahrenheit = true;
      pp_desk_file(NULL, &w, desk, sizeof desk);
      CHECK(strstr(desk, "Place Leeds, UK\n") != NULL && strstr(desk, "Units F\n") != NULL);
      memset(&c, 0, sizeof c);
      c.modern = true;
      pp_defaults(&c);
      CHECK(!c.fahrenheit && c.place[0] == 0);
      pp_desk_read(desk, &c);
      CHECK(c.fahrenheit && strcmp(c.place, "Leeds, UK") == 0);
      w.fahrenheit = false;
      pp_desk_file(desk, &w, again, sizeof again);
      CHECK(strstr(again, "Units C\n") != NULL && strstr(again, "Units F\n") == NULL);
      m.page = w;
      m.now = w;
      snprintf(m.wx_cache, sizeof m.wx_cache, "| The weather's places\nBristol\t51.4552\t-2.5967\tBristol\tEngland\t"
               "United Kingdom\nleeds, uk\t53.7965\t-1.5479\tLeeds\tEngland\tUnited Kingdom\n");
      m.section = PP_SEC_WIDGETS;
      shot("pinboard-weather", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
      CHECK(showed("Found: Leeds, England, United Kingdom") && showed("Fahrenheit") &&
            showed("Only the place you type and its rounded position are sent, to Open-Meteo."));
      snprintf(m.page.place, sizeof m.page.place, "51.45,-2.59");
      shot(NULL, PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
      CHECK(!showed("Found:"));
      m.wx_cache[0] = 0;
    }
    m.section = PP_SEC_ICONS;
    shot("pinboard-icons-modern", PP_WIDTH, pp_toolbar_v, pp_layout_v, &m);
    CHECK(showed("Send minimised windows to the window list and Alt+Tab"));
  }
}

/* --- System ------------------------------------------------------------------------ */

static void sy_toolbar_v(const void *m) { sy_toolbar(m); }
static int  sy_layout_v(const void *m) { return sy_layout(m); }

static void sys(void)
{
  static sy_model_t m;
  char              line[64];

  load_messages("SystemSetup");
  /* The switch and *Configure Alphabet: UTF8 on, Default off, and an
   * alphabet set some other way left alone while the switch is. */
  CHECK(sy_is_utf8(SY_ALPHABET_UTF8) && !sy_is_utf8(SY_ALPHABET_DEFAULT) && !sy_is_utf8(102));
  sy_configure_line(SY_ALPHABET_DEFAULT, true, line, sizeof line);
  CHECK(strcmp(line, "Configure Alphabet UTF8") == 0);
  sy_configure_line(SY_ALPHABET_UTF8, false, line, sizeof line);
  CHECK(strcmp(line, "Configure Alphabet Default") == 0);
  sy_configure_line(102, false, line, sizeof line);
  CHECK(line[0] == 0);
  sy_configure_line(SY_ALPHABET_UTF8, true, line, sizeof line);
  CHECK(line[0] == 0);
  CHECK(strcmp(sy_alphabet_name(101), "Latin-1") == 0 && strcmp(sy_alphabet_name(111), "UTF-8") == 0);

  memset(&m, 0, sizeof m);
  m.admin = true;
  m.configured = SY_ALPHABET_DEFAULT;
  m.now = SY_ALPHABET_LATIN1;
  CHECK(!sy_restart_needed(&m) && !sy_changed(&m));
  shot("system-text", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("Use UTF-8 for text and filenames") && showed("Latin-1") &&
        showed("Territory's (Latin-1 in the UK)") && showed("A change takes effect when the computer restarts."));
  m.not_kept = true;
  shot("system-text-notkept", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("here lasts only until the next start."));
  m.not_kept = false;
  m.utf8 = true;
  CHECK(sy_changed(&m));
  shot("system-text-changed", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("UTF-8") && showed("Click Set to keep this setting.  It takes effect when the computer restarts."));
  m.configured = SY_ALPHABET_UTF8;
  CHECK(sy_restart_needed(&m) && !sy_changed(&m));
  shot("system-text-restart", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("Restart now") && showed("Restart the computer to use the new setting."));
  m.now = SY_ALPHABET_UTF8;
  m.admin = false;
  CHECK(!sy_restart_needed(&m));
  shot("system-text-user", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("Only an administrator can change these settings."));

  /* System resources: nothing dropped, then a dry run with one left out. */
  m.admin = true;
  m.section = SY_SEC_RESOURCES;
  m.selected = -1;
  snprintf(m.target, sizeof m.target, "ADFS::HardDisc.$.!Boot.Resources.!System");
  shot("system-resources-empty", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("Drag a !System onto this page.") && showed("Nothing yet: drag a !System here"));
  snprintf(m.source, sizeof m.source, "RAM::RamDisc0.$.New.!System");
  m.nitems = 3;
  m.items[0] = (sm_item_t){ SM_UPDATE, "500.Modules.CLib", 0xFFA, 609, 620, true };
  m.items[1] = (sm_item_t){ SM_ADD, "360.Modules.NewMod", 0xFFA, -1, 150, true };
  m.items[2] = (sm_item_t){ SM_REMOVE, "310.Modules.Gone", 0xFFA, -1, -1, false };
  m.selected = 2;
  shot("system-resources", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("500.Modules.CLib") && showed("6.09") && showed("6.20") && showed("1.50") && showed("Leave out") &&
        showed("Include") && showed("2 of 3 changes will be made.  Click an entry to choose it.") && showed("Merge"));

  /* Update RISC OS: what runs, an update found, an administrator's. */
  memset(&m, 0, sizeof m);
  m.admin = true;
  m.section = SY_SEC_UPDATE;
  m.percent = -1;
  snprintf(m.version, sizeof m.version, "RISC OS 8.00 (17 Nov 2026)");
  snprintf(m.build, sizeof m.build, "b4b20258b0ab-20261218031500");
  snprintf(m.board, sizeof m.board, "BCM2837");
  m.mode = m.saved_mode = 1;
  snprintf(m.repo, sizeof m.repo, "andrewtimmins/riscos-64-releases");
  snprintf(m.saved_repo, sizeof m.saved_repo, "%s", m.repo);
  shot("system-update", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("b4b20258b0ab-20261218031500") && showed("Check now") && showed("Not checked yet.") &&
        showed("Install update from file...") && showed("andrewtimmins/riscos-64-releases"));
  m.state = SY_UP_FOUND;
  snprintf(m.status, sizeof m.status, "An update is available: c0ffee-20261219120000 (Fixes).");
  m.mode = 2;
  shot("system-update-found", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("An update is available: c0ffee-20261219120000 (Fixes).") && showed("Click Set to keep these settings."));
  snprintf(m.pending, sizeof m.pending, "An update (c0ffee-20261219120000) is being tried: it is finished when the computer next starts.");
  shot("system-update-pending", SY_WIDTH, sy_toolbar_v, sy_layout_v, &m);
  CHECK(showed("An update (c0ffee-20261219120000) is being tried: it is finished when the computer next starts."));
}

/* --- Bin ------------------------------------------------------------------------ */

static void bp_toolbar_v(const void *m) { bp_toolbar(m); }
static int  bp_layout_v(const void *m) { return bp_layout(m); }

static void bin(void)
{
  static bp_model_t m;
  static char       text[600];
  bp_settings_t     s, r;

  load_messages("BinSetup");
  memset(&m, 0, sizeof m);
  /* The file round trip, and the off list kept tidy. */
  bp_defaults(&s, true);
  CHECK(s.enabled && s.days == 30 && s.max_mb == 1024 && s.off[0] == 0);
  bp_set_disc(&s, "Stick", false);
  bp_set_disc(&s, "Card", false);
  CHECK(strcmp(s.off, ",Stick,Card,") == 0 && bp_disc_off(&s, "stick") && !bp_disc_off(&s, "Stic"));
  bp_set_disc(&s, "Stick", true);
  CHECK(strcmp(s.off, ",Card,") == 0 && !bp_disc_off(&s, "Stick"));
  s.days = 7;
  s.max_mb = 0;
  bp_file(&s, text, sizeof text);
  CHECK(strstr(text, "Set Bin$Enabled On\nSet Bin$Days 7\nSet Bin$MaxMB 0\nSet Bin$Off ,Card,\n") != NULL);
  CHECK(strstr(text, "Set Bin$Programs On\nSet Bin$Services Off\nSet Bin$MinAge 60\nSet Bin$Space On\n") != NULL);
  CHECK(strstr(text, "Unset Bin$Never\nUnset Bin$ForGood\n") != NULL);
  bp_defaults(&r, false);
  CHECK(r.enabled);                    /* on by default in Classic too */
  r.enabled = false;
  bp_read(text, &r);
  CHECK(r.enabled && r.days == 7 && r.max_mb == 0 && strcmp(r.off, ",Card,") == 0);
  bp_set_disc(&s, "Card", true);
  bp_file(&s, text, sizeof text);
  CHECK(strstr(text, "Unset Bin$Off\n") != NULL);
  /* The lists: the Bin's defaults until changed, then explicit. */
  {
    char items[BP_ITEMS][32];
    int  n = bp_list(s.forgood, BP_FORGOOD_DEFAULT, items, BP_ITEMS);

    CHECK(n == 16 && strcmp(items[0], "pkg") == 0 && strcmp(items[15], "ninja") == 0);
    bp_list_change(s.forgood, sizeof s.forgood, BP_FORGOOD_DEFAULT, "*!MyBackup*", false);
    CHECK(bp_list(s.forgood, BP_FORGOOD_DEFAULT, items, BP_ITEMS) == 17 && strcmp(items[16], "*!MyBackup*") == 0);
    bp_list_change(s.forgood, sizeof s.forgood, BP_FORGOOD_DEFAULT, "PKG", true);
    CHECK(bp_list(s.forgood, BP_FORGOOD_DEFAULT, items, BP_ITEMS) == 16 && strcmp(items[0], "dpkg*") == 0);
    for (int i = 0; i < 16; i++) {
      char one[32];

      memcpy(one, items[i], sizeof one);
      one[sizeof one - 1] = 0;
      bp_list_change(s.forgood, sizeof s.forgood, BP_FORGOOD_DEFAULT, one, true);
    }
    CHECK(strcmp(s.forgood, ",") == 0 && bp_list(s.forgood, BP_FORGOOD_DEFAULT, items, BP_ITEMS) == 0);
    s.young = false;
    s.programs = false;
    bp_file(&s, text, sizeof text);
    bp_defaults(&r, true);
    bp_read(text, &r);
    CHECK(!r.programs && !r.young && strcmp(r.forgood, ",") == 0 && r.space && r.headroom == 5);
  }

  bp_defaults(&m.now, true);
  m.page = m.now;
  snprintf(m.days_text, sizeof m.days_text, "30");
  snprintf(m.mb_text, sizeof m.mb_text, "1024");
  m.items = 5;
  m.bytes = 14889779;
  m.ndiscs = 3;
  m.selected = 1;
  snprintf(m.disc[0].name, 40, "HardDisc");
  snprintf(m.disc[0].root, 96, "ADFS::HardDisc.$");
  m.disc[0].items = 4;
  m.disc[0].bytes = 14790000;
  snprintf(m.disc[1].name, 40, "Stick");
  snprintf(m.disc[1].root, 96, "FatFS::Stick.$");
  m.disc[1].items = 1;
  m.disc[1].bytes = 99779;
  snprintf(m.disc[2].name, 40, "Office");
  snprintf(m.disc[2].root, 96, "ShareFS::Office.$");
  m.disc[2].kind = 1;
  m.disc[0].present = m.disc[1].present = m.disc[2].present = true;
  snprintf(m.disc[0].what, 48, "fixed disc, boot disc");
  snprintf(m.disc[1].what, 48, "removable");
  m.disc[1].removable = true;
  snprintf(m.disc[2].what, 48, "on another computer");
  m.admin = true;
  snprintf(m.age_text, sizeof m.age_text, "60");
  snprintf(m.room_text, sizeof m.room_text, "5");
  m.never_sel = -1;
  m.prog_sel = 2;
  shot("bin-general", BP_WIDTH, bp_toolbar_v, bp_layout_v, &m);
  CHECK(showed("Use the Bin: what you and your programs delete goes to it") && showed("5 items, 14.1 MB") && showed("Empty now"));
  m.section = BP_SEC_DISCS;
  shot("bin-discs", BP_WIDTH, bp_toolbar_v, bp_layout_v, &m);
  CHECK(showed("FatFS::Stick.$") && showed("No Bin (network)") && showed("Empty what came from this disc"));
  CHECK(showed("removable") && showed("Ask to empty them when the disc is removed"));
  m.section = BP_SEC_PROGRAMS;
  shot("bin-programs", BP_WIDTH, bp_toolbar_v, bp_layout_v, &m);
  CHECK(showed("Keep what programs delete, as well as what you delete in the Filer") && showed("*/tmp") &&
        showed("pkg") && showed("Remove"));
  m.section = BP_SEC_GENERAL;
  shot("bin-general2", BP_WIDTH, bp_toolbar_v, bp_layout_v, &m);
  CHECK(showed("Count the Bin as free space, and clear the oldest items when a disc is full"));
}

/* --- Phone ----------------------------------------------------------------------- */

static void ph_toolbar_v(const void *m) { ph_toolbar(m); }
static int  ph_layout_v(const void *m) { return ph_layout(m); }

static void phone(void)
{
  static ph_model_t m;
  ph_settings_t     s;
  char              key[16], text[120];
  ph_phone_t        p;

  load_messages("PhoneSetup");
  memset(&m, 0, sizeof m);
  ph_defaults(&s, "ADFS::HardDisc4.$.Home.andy.Downloads");
  CHECK(s.on && s.bar && s.notify && s.plugins == 0x3FF && s.ncommands == 1);
  CHECK(strcmp(s.command[0].key, "lock") == 0 && strcmp(s.command[0].command, "Lock") == 0);
  ph_command_key(&s, "Lock the screen!", key, sizeof key);
  CHECK(strcmp(key, "lockthescre") == 0);
  ph_command_key(&s, "LOCK", key, sizeof key);
  CHECK(strcmp(key, "lock2") == 0);
  ph_command_key(&s, "***", key, sizeof key);
  CHECK(strcmp(key, "c") == 0);
  memset(&p, 0, sizeof p);
  p.state = 1u | 2u | 16u;
  p.battery = 82;
  ph_state_text(&p, text, sizeof text);
  CHECK(strcmp(text, "Paired, connected, battery 82%, charging") == 0);
  p.state = 1u | 4u;
  snprintf(p.key, sizeof p.key, "31728A07");
  ph_state_text(&p, text, sizeof text);
  CHECK(strcmp(text, "Asks to pair, key 31728A07") == 0);
  CHECK(!ph_changed(&s, &s));
  m.now = s;
  m.page = s;
  m.page.plugins &= ~ph_plugin_bit(5);
  CHECK(ph_changed(&m.now, &m.page));
  m.page = s;
  m.running = true;
  m.admin = true;
  m.nphones = 2;
  m.selected = 1;
  snprintf(m.phone[0].name, 64, "Pixel 7");
  m.phone[0].state = 1u | 2u;
  m.phone[0].battery = 82;
  snprintf(m.phone[0].address, 48, "192.168.0.31");
  snprintf(m.phone[1].name, 64, "Galaxy Tab A");
  m.phone[1].state = 1u | 4u;
  snprintf(m.phone[1].key, 12, "31728A07");
  snprintf(m.phone[1].address, 48, "192.168.0.44");
  m.selected_command = -1;
  shot("phone-phones", PH_WIDTH, ph_toolbar_v, ph_layout_v, &m);
  CHECK(showed("Pixel 7") && showed("Paired, connected, battery 82%") && showed("Accept") &&
        showed("Asks to pair, key 31728A07") && showed("Received files go to"));
  m.section = PH_SEC_FEATURES;
  shot("phone-features", PH_WIDTH, ph_toolbar_v, ph_layout_v, &m);
  CHECK(showed("The clipboard, both ways") && showed("The phone as touchpad and keyboard") &&
        showed("USB debugging or wireless debugging"));
  m.section = PH_SEC_COMMANDS;
  shot("phone-commands", PH_WIDTH, ph_toolbar_v, ph_layout_v, &m);
  CHECK(showed("Lock the screen") && showed("Name on the phone"));
  /* not an administrator: everything but pairing shaded, and said */
  m.admin = false;
  m.section = PH_SEC_PHONES;
  shot(NULL, PH_WIDTH, ph_toolbar_v, ph_layout_v, &m);
  CHECK(showed("Only an administrator may change these settings"));
}

/* --- Casting --------------------------------------------------------------------- */

static void cs_toolbar_v(const void *m) { cs_toolbar(m); }
static int  cs_layout_v(const void *m) { return cs_layout(m); }

static void casting(void)
{
  static cs_model_t m;
  cs_settings_t     s;

  load_messages("CastSetup");
  memset(&m, 0, sizeof m);
  cs_defaults(&s);
  CHECK(s.on && s.sound && s.remember && !s.extend && s.quality == 0);
  CHECK(cs_flags(&s) == 7u);
  cs_from_flags(&s, 1u | 8u, 2);
  CHECK(s.on && !s.sound && !s.remember && s.extend && s.quality == 2);
  cs_defaults(&s);
  m.now = s;
  m.page = s;
  CHECK(!cs_changed(&m.now, &m.page));
  m.page.extend = true;
  CHECK(cs_changed(&m.now, &m.page));
  m.page = s;
  m.running = true;
  m.selected = -1;
  m.nrx = 3;
  snprintf(m.rx[0].name, 64, "Living room TV");
  m.rx[0].type = CSR_TV;
  m.rx[0].flags = CSRF_P2P | CSRF_SEEN | CSRF_CONNECTED;
  m.rx[0].signal = -48;
  snprintf(m.rx[0].address, 48, "fa:8f:ca:12:34:56");
  snprintf(m.rx[1].name, 64, "Study PC");
  m.rx[1].type = CSR_PC;
  m.rx[1].flags = CSRF_SEEN | CSRF_REMEMBERED;
  m.rx[1].signal = -1;
  snprintf(m.rx[1].address, 48, "192.168.0.50");
  snprintf(m.rx[2].name, 64, "Kitchen dongle");
  m.rx[2].type = CSR_DONGLE;
  m.rx[2].flags = CSRF_REMEMBERED;
  m.status.state = CSS_PLAYING;
  m.status.width = 1920;
  m.status.height = 1080;
  m.status.fps = 30;
  m.status.bitrate = 8000000;
  snprintf(m.status.receiver, 64, "Living room TV");
  snprintf(m.status.encoder, 32, "VideoCore H.264");
  shot("cast-receivers", CS_WIDTH, cs_toolbar_v, cs_layout_v, &m);
  CHECK(showed("Living room TV") && showed("Disconnect") && showed("Casting to Living room TV: 1920 x 1080") &&
        showed("VideoCore H.264, 8.0 Mbit/s") && showed("Cast to address"));
  CHECK(showed("TVs and PCs in range") && showed("Wi-Fi Direct, strong") && showed("This network") &&
        showed("Not seen just now") && showed("Known") && showed("Scan") && showed("Forget"));
  CHECK(!showed("..."));                        /* wrapped, never cut short */
  m.section = CS_SEC_OPTIONS;
  shot("cast-options", CS_WIDTH, cs_toolbar_v, cs_layout_v, &m);
  CHECK(showed("A screen of its own (extend the desktop)") && showed("Play the sound on the receiver") &&
        showed("Protected video (HDCP) is not sent"));
  CHECK(!showed("..."));
  /* a PIN asked for */
  m.section = CS_SEC_RECEIVERS;
  m.status.state = CSS_PIN;
  shot(NULL, CS_WIDTH, cs_toolbar_v, cs_layout_v, &m);
  CHECK(showed("asks for a PIN") && showed("Send"));   /* ("Connecting..." is the message's own) */
  /* not running */
  memset(&m, 0, sizeof m);
  m.selected = -1;
  shot(NULL, CS_WIDTH, cs_toolbar_v, cs_layout_v, &m);
  CHECK(showed("Casting is not running"));
  CHECK(!showed("..."));
}

/* --- Icon bar (c.barlayout) --------------------------------------------------- */

static void ib_toolbar_v(const void *m) { ib_toolbar(m); }
static int  ib_layout_v(const void *m) { return ib_layout(m); }

static void add_icon(ib_model_t *m, const char *name, const char *task, const char *sprite, unsigned side,
                     bool hidden)
{
  ib_icon_t *i = &m->icons[m->nicons++];

  snprintf(i->name, sizeof i->name, "%s", name);
  snprintf(i->task, sizeof i->task, "%s", task);
  snprintf(i->sprite, sizeof i->sprite, "%s", sprite);
  i->side = side;
  i->hidden = hidden;
}

static void iconbar(void)
{
  static ib_model_t m;
  ib_settings_t     s, r;
  char              line[300];
  bool              cards = ui_cards();

  load_messages("IconBarSetup");
  memset(&m, 0, sizeof m);
  ib_defaults(&s);
  CHECK(s.panel && s.size == IB_MEDIUM && !s.fit && s.frosted && s.names && !s.autohide && s.clock && s.status);
  CHECK(s.autofront && s.front_tenths == 5 && s.cover && !s.flipped && ib_speeds[s.speed] == 200 &&
        ib_speeds[s.accel] == 100);
  /* the stored line, and back */
  ib_line(&s, line, sizeof line);
  CHECK(strcmp(line, "WimpIconBar -Panel -Size Medium -Wide -Frosted -Names -NoAutoHide "
                     "-Clock -NoSeconds -NoDate -Status") == 0);
  memset(&r, 0, sizeof r);
  r.autofront = s.autofront, r.front_tenths = s.front_tenths, r.cover = s.cover, r.speed = s.speed,
  r.accel = s.accel;
  CHECK(ib_parse(&r, line) && !ib_changed(&r, &s));
  s.panel = false, s.size = IB_LARGE, s.fit = true, s.autohide = true, s.date = true, s.seconds = true;
  ib_line(&s, line, sizeof line);
  r = s;
  ib_defaults(&r);
  CHECK(ib_parse(&r, line) && !ib_changed(&r, &s));
  CHECK(!ib_parse(&r, "WimpIconBar -Hide \"Edit\" \"!edit\"") && !ib_parse(&r, "WimpTheme -Modern"));
  add_icon(&m, "SD card", "SDFS", "sdfs", IB_DEVICE, false);
  ib_hide_line(&m.icons[0], line, sizeof line);
  CHECK(strcmp(line, "WimpIconBar -Hide \"SDFS\" \"sdfs\"") == 0);

  ib_defaults(&m.now);
  m.page = m.now;
  CHECK(!ib_changed(&m.now, &m.page));
  m.selected = 4;
  add_icon(&m, "RAM disc", "RAMFS", "ramfs", IB_DEVICE, false);
  add_icon(&m, "Printers", "Printers", "!printers", IB_DEVICE, true);
  add_icon(&m, "Edit", "Edit", "!edit", IB_APP, false);
  add_icon(&m, "Display Manager", "Display Manager", "monitor", IB_APP, true);
  add_icon(&m, "Paint", "Paint", "!paint", IB_APP, false);
  add_icon(&m, "Free memory", "MemNow", "", IB_APP, false);
  add_icon(&m, "Task manager", "Task Manager", "switcher", IB_APP, false);
  add_icon(&m, "Wi-Fi", "WiFi", "wifi", IB_STATUS, false);
  add_icon(&m, "Bluetooth", "Bluetooth", "bluetooth", IB_STATUS, false);
  add_icon(&m, "Battery", "Battery", "battery", IB_STATUS, false);
  add_icon(&m, "Notifications", "Notify", "notify", IB_STATUS, false);
  m.page.autofront = true;
  m.page.flipped = false;
  shot(cards ? "iconbar-bar-modern" : "iconbar-bar-classic", IB_WIDTH, ib_toolbar_v, ib_layout_v, &m);
  CHECK(showed("Showing and hiding") && showed("Bring it to the front") && !showed("Show it on") &&
        showed("Applications on the left"));
  if (cards)
    CHECK(showed("Floating panel") && showed("Frosted glass") && showed("Just its icons, centred"));
  else
    CHECK(!showed("Floating panel") && showed("Scroll speed") && showed("200"));
  CHECK(!showed("..."));
  m.section = IB_SEC_ICONS;
  shot(cards ? "iconbar-icons-modern" : "iconbar-icons-classic", IB_WIDTH, ib_toolbar_v, ib_layout_v, &m);
  CHECK(showed("Display Manager") && showed("Under >>") && showed("Show all") && showed("Status area"));
  CHECK(!showed("..."));
  m.section = IB_SEC_CLOCK;
  m.page.date = true;
  shot(cards ? "iconbar-clock-modern" : "iconbar-clock-classic", IB_WIDTH, ib_toolbar_v, ib_layout_v, &m);
  CHECK(showed("Show the time") && showed("Show the date") && showed("Click Set"));
  CHECK(!showed("..."));
  /* the strip chosen in Modern: scrolling comes back, length shaded */
  m.section = IB_SEC_BAR;
  m.page.panel = false;
  shot(NULL, IB_WIDTH, ib_toolbar_v, ib_layout_v, &m);
  CHECK(showed("Scroll speed"));
  /* the strip has no clock or status area: the section says so */
  m.section = IB_SEC_CLOCK;
  shot(NULL, IB_WIDTH, ib_toolbar_v, ib_layout_v, &m);
  CHECK(showed("Show the time") && showed("have neither"));
}

/* --- Theme ---------------------------------------------------------------------- */

static int tp_layout_v(const void *m) { return tp_layout(m); }
static int tp_dialogue_v(const void *m) { return tp_dialogue(m); }

static void theme(void)
{
  static tp_model_t m;

  load_messages("ThemeSetup");
  memset(&m, 0, sizeof m);
  themefiles_defaults(&m.page);
  snprintf(m.themes[0], THEME_NAME_LEN, "Sovereign");
  m.nthemes = 1;
  snprintf(m.pictures[0], 32, "Backdrop");
  snprintf(m.picture_names[0], 48, "Waves (the theme's own)");
  snprintf(m.pictures[1], 32, "Pastel");
  snprintf(m.picture_names[1], 48, "Pastel");
  m.npictures = 2;
  m.page.modern = true;
  snprintf(m.page.picture, sizeof m.page.picture, "Pastel");
  shot("theme-modern", TP_WIDTH, NULL, tp_layout_v, &m);
  CHECK(showed("Dark") && showed("Auto") && showed("Title bar buttons") && showed("RISC OS (both sides)") &&
        showed("Translucent menus") && !showed("and icon bar") && showed("Choose on the Pinboard page..."));
  /* Doc.Plans.Accent: the accessibility group */
  CHECK(showed("Accessibility") && showed("High contrast") && showed("Text size") && showed("Larger"));
  m.page.dark = true;
  m.page.arrows = true;
  m.page.buttons = THEME_BUTTONS_RIGHT;
  shot("theme-dark", TP_WIDTH, NULL, tp_layout_v, &m);
  CHECK(showed("Choose on the Pinboard page...") && showed("All on the right"));
  snprintf(m.page.picture, sizeof m.page.picture, "ADFS::HardDisc.$.Pictures.Dune");
  /* The wallpaper is the Pinboard page's (Doc.Plans.PinboardPage D1):
   * whatever this page's picture, the row opens that page. */
  shot("theme-own-picture", TP_WIDTH, NULL, tp_layout_v, &m);
  CHECK(showed("Choose on the Pinboard page...") && !showed("Dune"));
  snprintf(m.ed_path, sizeof m.ed_path, "ADFS::HardDisc.$.Pictures.Dune");
  shot("theme-picture-dialogue", TP_DWIDTH, NULL, tp_dialogue_v, &m);
  CHECK(showed("drag a sprite or JPEG"));
  m.dkind = 1;
  snprintf(m.ed_colour, sizeof m.ed_colour, "&123456");
  shot("theme-accent-dialogue", TP_DWIDTH, NULL, tp_dialogue_v, &m);
  CHECK(showed("&RRGGBB") && showed("Your own colour"));
  m.dkind = 0;
  m.page.modern = false;
  shot("theme-classic", TP_WIDTH, NULL, tp_layout_v, &m);
  CHECK(showed("Sovereign") && showed("3D window borders") && !showed("Title bar buttons"));
}

/* --- Sound (c.sndlayout) ------------------------------------------------------ */

static void sp_toolbar_v(const void *m) { sp_toolbar(m); }
static int  sp_layout_v(const void *m) { return sp_layout(m); }

static void sound(void)
{
  static sp_model_t m;

  load_messages("SoundSetup");
  memset(&m, 0, sizeof m);
  m.nout = 2;
  m.out_now = m.out_sel = 0;
  snprintf(m.out_name[0], sizeof m.out_name[0], "VC4 HDMI audio controller");
  snprintf(m.out_name[1], sizeof m.out_name[1], "VCHIQ analogue/HDMI audio");
  m.have_mixer = true;
  m.vol = 60;
  m.nin = 1;
  m.in_sel = m.in_now = 0;
  snprintf(m.in_name[0], sizeof m.in_name[0], "USB microphone");
  m.in_min[0] = -60;
  m.in_max[0] = 30;
  m.in_level = 0;
  m.nvoice = 2;
  m.voice_sel = 0;
  snprintf(m.voice_name[0], sizeof m.voice_name[0], "WaveSynth-Beep");
  snprintf(m.voice_name[1], sizeof m.voice_name[1], "Percussion-Soft");
  m.beep_errors = true;
  shot("sound-output", SP_WIDTH, sp_toolbar_v, sp_layout_v, &m);
  CHECK(showed("System volume") && showed("60%") && showed("VC4 HDMI audio controller"));
  CHECK(!showed("Header sound"));
  m.hdr_offered = true;
  m.hdr = 1;
  shot("sound-header", SP_WIDTH, sp_toolbar_v, sp_layout_v, &m);
  CHECK(showed("Header sound") && showed("HiFiBerry DAC, or another PCM5102A DAC") && showed("Nothing"));
  {
    char out[512];

    sp_header_line("| This file was automatically generated by !SndSetup\nX Audio HDMI\nX RP1SoundCodec off\n", 1,
                   out, sizeof out);
    CHECK(strcmp(out, "| This file was automatically generated by !SndSetup\nX AudioCodec hifiberry-dac\n"
                      "X Audio HDMI\n") == 0);
    sp_header_line("", 2, out, sizeof out);
    CHECK(strcmp(out, "| This file was automatically generated by !SndSetup\nX AudioCodec generic\n") == 0);
  }
  m.hdr_offered = false;
  m.section = SP_SEC_IN;
  shot("sound-input", SP_WIDTH, sp_toolbar_v, sp_layout_v, &m);
  CHECK(showed("Input level") && showed("0 dB") && showed("USB microphone"));
  m.section = SP_SEC_BEEP;
  shot("sound-beeps", SP_WIDTH, sp_toolbar_v, sp_layout_v, &m);
  CHECK(showed("Beep when an error box opens") && showed("WaveSynth-Beep"));
}

/* --- Printers (Doc.Plans.Printing 5) ------------------------------------------ */

static void prp_toolbar_v(const void *m) { prp_toolbar(m); }
static int  prp_layout_v(const void *m) { return prp_layout(m); }
static int  prp_dialogue_v(const void *m) { return prp_dialogue(m); }

static void add_printer(prp_model_t *m, const char *name, const char *model, const char *uri, uint32_t flags,
                        uint32_t state, unsigned queued)
{
  ps_printer_t *p = &m->printers[m->nprinters++];

  memset(p, 0, sizeof *p);
  snprintf(p->name, sizeof p->name, "%s", name);
  snprintf(p->model, sizeof p->model, "%s", model);
  snprintf(p->uri, sizeof p->uri, "%s", uri);
  p->flags = flags;
  p->state = state;
  p->queued = queued;
}

static void printers(void)
{
  static prp_model_t m;
  prp_settings_t     s;
  char              text[300], ink[200];

  load_messages("PrntSetup");
  memset(&m, 0, sizeof m);
  m.module = true;
  m.admin = true;
  m.selected = 0;
  add_printer(&m, "Office", "HP OfficeJet 8010", "ipp://office.local/ipp/print",
              PS_PRINTER_DEFAULT_FLAG | PS_PRINTER_COLOUR | PS_PRINTER_DUPLEX | PS_PRINTER_MARKERS,
              PS_PRINTER_PROCESSING, 2);
  add_printer(&m, "PDF", "", "pdf:", PS_PRINTER_COLOUR, PS_PRINTER_IDLE, 0);
  add_printer(&m, "Label printer", "Brother QL-820NWB", "socket://192.168.0.40:9100", PS_PRINTER_NO_BACKEND,
              PS_PRINTER_IDLE, 0);
  prp_ink("marker-names=Black,Cyan,Magenta,Yellow\nmarker-levels=80,45,60,10\n"
         "marker-low-levels=15,15,15,15\n", ink, sizeof ink);
  CHECK(strstr(ink, "Black 80%") != NULL && strstr(ink, "Yellow 10% (low)") != NULL);
  snprintf(m.state, sizeof m.state, "Office: Network printer (IPP), ipp://office.local/ipp/print");
  snprintf(m.ink, sizeof m.ink, "Ink: %.180s", ink);
  shot("printers", PRP_WIDTH, prp_toolbar_v, prp_layout_v, &m);
  CHECK(showed("Office (default)") && showed("Make default") && showed("Test page"));
  m.admin = false;
  shot("printers-notadmin", PRP_WIDTH, prp_toolbar_v, prp_layout_v, &m);
  CHECK(showed("Only an administrator may change the printers."));
  m.admin = true;
  m.section = PRP_FOUND;
  m.nprinters = 0;
  add_printer(&m, "Hall laser", "Brother HL-L2350DW", "ipp://hall-laser.local/ipp/print", PS_PRINTER_FOUND,
              PS_PRINTER_IDLE, 0);
  shot("printers-found", PRP_WIDTH, prp_toolbar_v, prp_layout_v, &m);
  m.nprinters = 0;
  shot("printers-found-none", PRP_WIDTH, prp_toolbar_v, prp_layout_v, &m);
  CHECK(showed("No printers found."));
  /* the settings, and their text both ways */
  memset(&s, 0, sizeof s);
  s.paper = PRPS_LETTER;
  s.sides = PR_SIDES_LONG;
  s.colour = false;
  s.quality = PR_Q_HIGH;
  prp_settings_text(&s, text, sizeof text);
  CHECK(strstr(text, "media=na_letter_8.5x11in") != NULL && strstr(text, "sides=two-sided-long-edge") != NULL &&
        strstr(text, "print-color-mode=monochrome") != NULL && strstr(text, "print-quality=5") != NULL);
  memset(&m.set, 0, sizeof m.set);
  prp_settings_from(text, &m.set);
  CHECK(m.set.paper == PRPS_LETTER && m.set.sides == PR_SIDES_LONG && !m.set.colour && m.set.quality == PR_Q_HIGH);
  m.set.can_colour = m.set.can_duplex = true;
  m.dialogue = PRD_SETTINGS;
  shot("printers-settings", PRP_DWIDTH, NULL, prp_dialogue_v, &m);
  m.dialogue = PRD_ADD;
  snprintf(m.d_uri, sizeof m.d_uri, "ipp://");
  shot("printers-add", PRP_DWIDTH, NULL, prp_dialogue_v, &m);
  /* Add an older printer (5.30 printer definitions, NetPrinters c.pdumper) */
  {
    static const char *const mk[] = { "Acorn", "Apple", "Brother", "Canon", "Citizen", "Epson", "HP", "IBM", "NEC" };
    static const char *const md[][2] = { { "DJ340", "HP DeskJet 340" }, { "DJ540", "HP DeskJet 540" },
                                         { "DJ850C", "HP DeskJet 850C" }, { "LasJet-4", "HP LaserJet 4" },
                                         { "LasJet-5", "HP LaserJet 5" }, { "LasJet-6", "HP LaserJet 6" },
                                         { "PaintJet", "HP PaintJet" }, { "DJ6940", "DeskJet PCL" } };
    static const char *const mo[] = { "EconoFast", "Normal", "Best", "Normal (special paper)",
                                      "Best (special paper)" };
    prp_older_t *o = &m.old;
    const char  *why = "";
    char         uri[200], defs[300], mkr[16], leaf[16];

    memset(o, 0, sizeof *o);
    for (unsigned i = 0; i < sizeof mk / sizeof mk[0]; i++)
      snprintf(o->makers[o->nmakers++], sizeof o->makers[0], "%s", mk[i]);
    o->maker = 6;
    o->maker_top = 2;
    for (unsigned i = 0; i < sizeof md / sizeof md[0]; i++) {
      snprintf(o->model_leaf[o->nmodels], sizeof o->model_leaf[0], "%s", md[i][0]);
      snprintf(o->model_name[o->nmodels++], sizeof o->model_name[0], "%s", md[i][1]);
    }
    o->model = 2;
    for (unsigned i = 0; i < sizeof mo / sizeof mo[0]; i++)
      snprintf(o->mode_name[o->nmodes++], sizeof o->mode_name[0], "%s", mo[i]);
    o->mode = 1;
    o->dumper = 2;
    snprintf(o->usb_uri[0], sizeof o->usb_uri[0], "usb-printer:USB3");
    snprintf(o->usb_name[0], sizeof o->usb_name[0], "HP DeskJet 850C (USB3)");
    o->nusb = 1;
    o->kind = PROC_USB;
    snprintf(m.d_name, sizeof m.d_name, "DeskJet");
    m.d_error[0] = 0;
    CHECK(prp_older_uri(o, uri, sizeof uri, &why) && strcmp(uri, "pdumper:2:usb-printer:USB3") == 0);
    prp_older_defaults(o, "SDFS::Card.$.!Boot.Resources.!PrintDefs.Printers", defs, sizeof defs);
    CHECK(strstr(defs, "riscos-definition=SDFS::Card.$.!Boot.Resources.!PrintDefs.Printers.HP.DJ850C\n") != NULL &&
          strstr(defs, "riscos-mode=2\n") != NULL);
    o->kind = PROC_RAW;
    CHECK(!prp_older_uri(o, uri, sizeof uri, &why) && strcmp(why, "ONeedAddress") == 0);
    snprintf(o->address, sizeof o->address, "192.168.0.40");
    CHECK(prp_older_uri(o, uri, sizeof uri, &why) && strcmp(uri, "pdumper:2:socket://192.168.0.40:9100") == 0);
    o->kind = PROC_LPR;
    CHECK(prp_older_uri(o, uri, sizeof uri, &why) && strcmp(uri, "pdumper:2:lpd://192.168.0.40/lp") == 0);
    o->kind = PROC_FILE;
    snprintf(o->file, sizeof o->file, "$.Scratch.out");
    CHECK(prp_older_uri(o, uri, sizeof uri, &why) && strcmp(uri, "pdumper:2:file:$.Scratch.out") == 0);
    CHECK(prp_usbmap("# x\n04A9106B:Canon.BJ-S520\r\n03F01004:HP.DJ850C\n", "03f01004", mkr, sizeof mkr, leaf,
                     sizeof leaf) && strcmp(mkr, "HP") == 0 && strcmp(leaf, "DJ850C") == 0);
    CHECK(!prp_usbmap("04A9106B:Canon.BJ-S520\n", "04A9106C", mkr, sizeof mkr, leaf, sizeof leaf));
    o->kind = PROC_USB;
    m.dialogue = PRD_OLDER;
    shot("printers-older", PRP_DWIDTH, NULL, prp_dialogue_v, &m);
    CHECK(showed("HP DeskJet 850C, Normal.") && showed("USB: HP DeskJet 850C (USB3)") && showed("3 to 9 of 9"));
    o->ps = true;
    shot("printers-older-ps", PRP_DWIDTH, NULL, prp_dialogue_v, &m);
    CHECK(showed("A PostScript printer"));
  }
}

/* --- !Printers' queue and print dialogue (Desktop.Printers c.qlayout) ---------- */

static void qp_toolbar_v(const void *m) { qp_toolbar(m); }
static int  qp_layout_v(const void *m) { return qp_layout(m); }
static int  qp_dialogue_v(const void *m) { return qp_dialogue(m); }

static void add_qjob(qp_model_t *m, unsigned id, const char *title, const char *printer, uint32_t state,
                     unsigned pages, unsigned done, const char *reason)
{
  ps_job_t *j = &m->jobs[m->njobs++];

  memset(j, 0, sizeof *j);
  j->id = id;
  snprintf(j->title, sizeof j->title, "%s", title);
  snprintf(j->printer, sizeof j->printer, "%s", printer);
  j->state = state;
  j->pages = pages;
  j->pages_done = done;
  snprintf(j->reason, sizeof j->reason, "%s", reason);
}

static void queue(void)
{
  static qp_model_t m;
  char              ink[200];

  load_messages("../../../Desktop/Printers");
  memset(&m, 0, sizeof m);
  m.module = true;
  m.nprinters = 2;
  snprintf(m.printers[0].name, sizeof m.printers[0].name, "Office");
  m.printers[0].flags = PS_PRINTER_DEFAULT_FLAG;
  snprintf(m.printers[1].name, sizeof m.printers[1].name, "PDF");
  snprintf(m.printers[1].uri, sizeof m.printers[1].uri, "pdf:");
  add_qjob(&m, 41, "Holiday letter", "Office", PS_JOB_PROCESSING, 3, 1, "");
  add_qjob(&m, 42, "Invoice 1182.pdf", "Office", PS_JOB_PENDING, 1, 0, "");
  add_qjob(&m, 43, "Garden plan", "Office", PS_JOB_HELD, 2, 0, "");
  add_qjob(&m, 44, "Photos", "PDF", PS_JOB_PENDING, 6, 0, "");
  m.selected = 0;
  qp_ink("marker-names=Black,Cyan,Magenta,Yellow\nmarker-levels=80,45,60,10\nmarker-low-levels=15,15,15,15\n",
         ink, sizeof ink);
  CHECK(strstr(ink, "Yellow 10% (low)") != NULL);
  snprintf(m.ink, sizeof m.ink, "Ink: %.180s", ink);
  snprintf(m.printer_state, sizeof m.printer_state, "Office is printing");
  shot("queue", QP_WIDTH, qp_toolbar_v, qp_layout_v, &m);
  CHECK(showed("Printing page 2 of 3") && showed("Held") && showed("Pause"));
  m.section = QP_FINISHED;
  m.njobs = 0;
  add_qjob(&m, 40, "Minutes", "PDF", PS_JOB_COMPLETED, 2, 2, "Saved as ADFS::HardDisc.$.Printed.Minutes/pdf");
  add_qjob(&m, 39, "Label", "Office", PS_JOB_ABORTED, 1, 0, "Printer not responding");
  shot("queue-finished", QP_WIDTH, qp_toolbar_v, qp_layout_v, &m);
  CHECK(showed("Reprint") && showed("Failed: Printer not responding"));
  m.section = QP_WAITING;
  m.njobs = 0;
  m.selected = -1;
  shot("queue-empty", QP_WIDTH, qp_toolbar_v, qp_layout_v, &m);
  CHECK(showed("Nothing waiting to print."));
  /* the print dialogue */
  memset(&m.d, 0, sizeof m.d);
  snprintf(m.d.title, sizeof m.d.title, "ReadMe");
  m.d.pages = 3;
  m.d.page = 1;
  m.d.all = true;
  snprintf(m.d.copies, sizeof m.d.copies, "1");
  snprintf(m.d.from, sizeof m.d.from, "1");
  snprintf(m.d.to, sizeof m.d.to, "3");
  m.d.colour = true;
  m.d.nup = 1;
  shot("print-dialogue", QP_DWIDTH, NULL, qp_dialogue_v, &m);
  CHECK(showed("Page 1 of 3") && showed("Save as PDF") && showed("Per sheet"));
}

/* --- !PhoneLink's windows (Networking.PhoneLink App c.devlayout) -------------------- */

/* The desktop font's widths as DejaVu Sans at 13 pixels draws them
 * (netrender's stand-in), in OS units. */
static int pl_width(const char *t)
{
  int w = 0;

  for (; *t != 0; t++) {
    unsigned char c = (unsigned char)*t;

    w += strchr("iljI.,:;'|! ", c) != NULL ? 8 : strchr("mwMW", c) != NULL ? 22 : c >= 'A' && c <= 'Z' ? 18 : 15;
  }
  return w;
}

static bool pl_dark(void)
{
  const char *d = getenv("DARK");

  return d != NULL && d[0] == '1';
}

static int plw_layout_v(const void *m) { return plw_layout(m); }
static int plw_reply_v(const void *m) { return plw_reply(m); }

/* Messages as it is on the screen: the conversations' pane at its left,
 * the conversation, the compose bar along its foot (each laid out in
 * its own window's coordinates, moved here to where the Wimp puts
 * them). */
static int dm_window_v(const void *mv)
{
  const dm_model_t *m = mv;
  int               mark, h, lh;

  ui_icon(UI_RULE, 0, -m->height, DM_LIST_W - 48, 0, "", 7, 0, false, false, 0, NULL, UK_NONE, 0);
  ui_icon(UI_RULE, DM_LIST_W - 48, -m->height, DM_LIST_W - 4, 0, "", 7, 2, false, false, 0, NULL, UK_NONE, 0);
  lh = dm_list(m);
  CHECK(lh > 0);
  h = dm_conversation(m);
  mark = nitems;
  (void)dm_compose(m, m->width - DM_LIST_W);
  for (int i = mark; i < nitems; i++) {
    items[i].box[0] += DM_LIST_W;
    items[i].box[2] += DM_LIST_W;
    items[i].box[1] -= m->height - DM_COMPOSE_H;
    items[i].box[3] -= m->height - DM_COMPOSE_H;
  }
  return h > m->height ? m->height : h;
}

static void phonelink(void)
{
  static plw_model_t d;
  static dm_model_t g;
  static const struct { const char *app, *when, *title, *text; bool reply; } notes[] = {
    { "Messages", "14:31", "Sam Taylor", "Lunch at one? The usual place.", true },
    { "Calendar", "14:05", "Team meeting in 25 minutes", "Room 2, and online", false },
    { "Photos", "13:12", "Backup complete", "42 photos backed up", false },
  };
  /* Invented people and numbers (Ofcom's drama range, 07700 900xxx). */
  static const struct { const char *name, *number, *preview, *when; bool unread; } convs[] = {
    { "Sam Taylor", "07700 900123", "Lunch at one? The usual place.", "14:31", true },
    { "Alex Morgan", "07700 900456", "You: See you on Saturday", "11:02", false },
    { "07700 900789", "07700 900789", "Your parcel is out for delivery today", "Yesterday", false },
    { "Jo Patel", "07700 900321", "Thanks for the photos!", "03/12", false },
  };
  static const struct { const char *body, *time, *day; bool ours; } msgs[] = {
    { "Are we still on for this week?", "18:40", "Friday 4 December", false },
    { "Yes, Saturday works. Shall I book?", "18:52", "", true },
    { "Please do, the window table if they have it.", "18:55", "", false },
    { "Booked for 12:30.", "19:03", "", true },
    { "Lunch at one? The usual place.", "14:31", "Today", false },
  };

  plw_width = pl_width;
  memset(&d, 0, sizeof d);
  d.modern = ui_cards();
  d.dark = pl_dark();
  d.dot = " \xB7 ";
  d.have = d.connected = true;
  snprintf(d.name, sizeof d.name, "Pixel 7");
  snprintf(d.sprite, sizeof d.sprite, "phonechg");
  snprintf(d.state, sizeof d.state, "Connected over Wi-Fi \xB7 Battery 57%%, charging");
  snprintf(d.paired, sizeof d.paired, "Paired \xB7 at 192.168.0.31");
  d.media_known = d.playing = true;
  snprintf(d.media_title, sizeof d.media_title, "Sunrise");
  snprintf(d.media_line, sizeof d.media_line, "The Band \xB7 Spotify, playing");
  d.nnotes = 3;
  for (int i = 0; i < 3; i++) {
    snprintf(d.note[i].app, sizeof d.note[i].app, "%s", notes[i].app);
    snprintf(d.note[i].when, sizeof d.note[i].when, "%s", notes[i].when);
    snprintf(d.note[i].title, sizeof d.note[i].title, "%s", notes[i].title);
    snprintf(d.note[i].text, sizeof d.note[i].text, "%s", notes[i].text);
    d.note[i].reply = notes[i].reply;
  }
  shot("phonelink-device", PLW_WIDTH, NULL, plw_layout_v, &d);
  CHECK(showed("Send file...") && showed("Messages...") && showed("Sunrise") && showed("Pause") &&
        showed("Lunch at one? The usual place.") && showed("Reply") && showed("Dismiss"));
  /* the buttons as wide as their words, none past the window */
  {
    int n = 0, right = 0;

    for (int i = 0; i < nitems; i++)
      if ((items[i].kind == UI_BUTTON || items[i].kind == UI_DEFAULT) && items[i].role >= PLR_SEND &&
          items[i].role <= PLR_MESSAGES) {
        n++;
        CHECK(items[i].box[2] - items[i].box[0] >= pl_width(items[i].text) + 48);
        if (items[i].box[2] > right)
          right = items[i].box[2];
      }
    CHECK(n == 5 && right <= PLW_WIDTH - 16);
  }
  /* nothing playing, no notifications, not connected: the window shrinks */
  d.connected = false;
  d.media_known = false;
  d.nnotes = 0;
  shot("phonelink-device-off", PLW_WIDTH, NULL, plw_layout_v, &d);
  CHECK(showed("Not connected.") && showed("No notifications from the phone."));
  snprintf(d.reply_to, sizeof d.reply_to, "Reply to Sam Taylor in Messages");
  shot("phonelink-reply", PLW_DWIDTH, NULL, plw_reply_v, &d);
  CHECK(showed("Reply to Sam Taylor") && showed("Send"));

  memset(&g, 0, sizeof g);
  g.modern = ui_cards();
  g.dark = pl_dark();
  g.dot = " \xB7 ";
  snprintf(g.phone, sizeof g.phone, "Pixel 7");
  g.nconv = 4;
  for (int i = 0; i < 4; i++) {
    snprintf(g.conv[i].name, sizeof g.conv[i].name, "%s", convs[i].name);
    snprintf(g.conv[i].number, sizeof g.conv[i].number, "%s", convs[i].number);
    snprintf(g.conv[i].preview, sizeof g.conv[i].preview, "%s", convs[i].preview);
    snprintf(g.conv[i].when, sizeof g.conv[i].when, "%s", convs[i].when);
    dm_initials(g.conv[i].name, g.conv[i].initials, sizeof g.conv[i].initials);
    g.conv[i].unread = convs[i].unread;
    g.conv[i].thread = i + 1;
  }
  CHECK(strcmp(g.conv[0].initials, "ST") == 0 && strcmp(g.conv[2].initials, "#") == 0);
  g.selected = 1;
  g.nmsg = 5;
  for (int i = 0; i < 5; i++) {
    snprintf(g.msg[i].body, sizeof g.msg[i].body, "%s", msgs[i].body);
    snprintf(g.msg[i].time, sizeof g.msg[i].time, "%s", msgs[i].time);
    snprintf(g.msg[i].day, sizeof g.msg[i].day, "%s", msgs[i].day);
    g.msg[i].ours = msgs[i].ours;
  }
  snprintf(g.text, sizeof g.text, "Perfect, see you there");
  g.width = 1640;
  g.height = 1000;
  shot("phonelink-messages", 1640, NULL, dm_window_v, &g);
  CHECK(showed("Alex Morgan") && showed("07700 900456") && showed("Booked for 12:30.") && showed("Today") &&
        showed("Send") && showed("New"));
  g.new_message = true;
  g.nmsg = 0;
  g.text[0] = 0;
  shot("phonelink-messages-new", 1640, NULL, dm_window_v, &g);
  CHECK(showed("To") && showed("Type the number"));
}

/* --- RAID --------------------------------------------------------------------- */

static void rp_toolbar_v(const void *m) { rp_toolbar(m); }
static int  rp_layout_v(const void *m) { return rp_layout(m); }
static int  rp_dialogue_v(const void *m) { return rp_dialogue(m); }

static void add_member(raid_info_t *a, const char *name, uint32_t state, int role, uint64_t sectors, uint64_t recovery)
{
  raid_member_t *mb = &a->member[a->nmembers++];

  memset(mb, 0, sizeof *mb);
  snprintf(mb->name, sizeof mb->name, "%s", name);
  mb->state = state;
  mb->role = role;
  mb->sectors = sectors;
  mb->recovery = recovery;
}

static void add_array(rp_model_t *m, const char *name, const char *dev, uint32_t level, const char *state, uint32_t flags,
                      uint64_t sectors)
{
  raid_info_t *a = &m->arr[m->narr];

  memset(a, 0, sizeof *a);
  a->number = (uint32_t)m->narr++;
  snprintf(a->name, sizeof a->name, "%s", name);
  snprintf(a->device, sizeof a->device, "%s", dev);
  snprintf(a->state, sizeof a->state, "%s", state);
  a->level = level;
  a->flags = flags;
  a->sectors = sectors;
}

static void add_disc(rp_model_t *m, const char *name, uint64_t sectors, const char *what, bool mounted)
{
  rp_disc_t *d = &m->disc[m->ndisc++];

  memset(d, 0, sizeof *d);
  snprintf(d->name, sizeof d->name, "%s", name);
  d->sectors = sectors;
  snprintf(d->what, sizeof d->what, "%s", what);
  d->has_data = mounted;
  rp_classify(d, m, mounted ? "FatFS::STICK" : "", false);
}

static void raid(void)
{
  static rp_model_t m;
  raid_create_t     rc;
  const char       *why;
  const uint64_t    TB = 2ull * 1024 * 1024 * 1024;       /* sectors in a TB: 2^31 * 512 */

  load_messages("RAIDSetup");
  memset(&m, 0, sizeof m);
  m.module = true;
  m.admin = true;
  m.sel_arr = 0;
  m.sel_member = -1;
  m.sel_disc = -1;
  m.pick_one = -1;
  add_array(&m, "riscos:data", "MD0", 5, "clean", RAID_F_RUNNING | RAID_F_BITMAP | RAID_F_CLEAN, 3 * TB * 9 / 10);
  add_member(&m.arr[0], "USB0", RAID_M_SYNC, 0, TB * 9 / 10, 0);
  add_member(&m.arr[0], "USB1", RAID_M_SYNC, 1, TB * 9 / 10, 0);
  add_member(&m.arr[0], "USB2", RAID_M_SYNC, 2, TB * 9 / 10, 0);
  add_member(&m.arr[0], "USB3", RAID_M_SYNC, 3, TB * 9 / 10, 0);
  add_member(&m.arr[0], "USB4", RAID_M_SPARE, -1, TB * 9 / 10, 0);
  m.arr[0].nmembers = 5;
  add_array(&m, "backup", "MD1", 1, "clean", RAID_F_RUNNING | RAID_F_CLEAN, TB / 2);
  add_member(&m.arr[1], "SD1/1", RAID_M_SYNC, 0, TB / 2, 0);
  add_member(&m.arr[1], "SD2/1", RAID_M_SYNC, 1, TB / 2, 0);
  add_array(&m, "nas:data", "", 5, "waiting", RAID_F_WAITING, TB);
  add_member(&m.arr[2], "USB5", RAID_M_SYNC, 0, TB, 0);
  add_member(&m.arr[2], "USB6", RAID_M_SYNC, 1, TB, 0);
  m.arr[2].raid_disks = 3;
  shot("raid-arrays", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("riscos:data") && showed("MD0") && showed("RAID 5") && showed("Clean") && showed("4 + 1 spare"));
  CHECK(showed("Waiting for discs") && showed("Create...") && showed("Scrub") && showed("Add spare..."));
  CHECK(showed("Member 0") && showed("In sync") && showed("Spare"));

  /* degraded and rebuilding */
  m.arr[0].flags |= RAID_F_DEGRADED;
  snprintf(m.arr[0].state, sizeof m.arr[0].state, "rebuilding");
  m.arr[0].action = 2;
  m.arr[0].action_pos = 410;
  m.arr[0].action_total = 1000;
  m.arr[0].member[2].state = RAID_M_FAULTY;
  m.arr[0].member[4].state = RAID_M_REBUILD;
  m.arr[0].member[4].role = 2;
  m.arr[0].member[4].recovery = 410;
  m.sel_member = 4;
  shot("raid-rebuilding", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("Degraded, rebuilding 41%") && showed("Rebuilding 41%") && showed("Failed"));
  CHECK(rp_percent(&m.arr[0]) == 41);
  m.arr[0].action = 0;
  m.arr[0].flags &= ~RAID_F_DEGRADED;
  m.arr[0].member[2].state = RAID_M_SYNC;
  m.arr[0].member[4].state = RAID_M_SPARE;
  m.arr[0].member[4].role = -1;
  m.sel_member = -1;
  m.sel_arr = 2;
  shot("raid-stopped", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("Assemble"));
  m.sel_arr = 0;

  m.admin = false;
  shot("raid-arrays-notadmin", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("Only an administrator may change RAID arrays."));
  m.admin = true;
  m.module = false;
  shot("raid-nomodule", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("The RAID module is not loaded"));
  m.module = true;
  m.narr = 0;
  m.sel_arr = -1;
  shot("raid-empty", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("No RAID arrays."));

  /* Discs */
  m.narr = 0;
  add_array(&m, "riscos:data", "MD0", 5, "clean", RAID_F_RUNNING, TB);
  add_member(&m.arr[0], "USB0", RAID_M_SYNC, 0, TB, 0);
  add_member(&m.arr[0], "USB1", RAID_M_SYNC, 1, TB, 0);
  add_member(&m.arr[0], "USB2", RAID_M_SPARE, -1, TB, 0);
  add_array(&m, "nas:data", "", 5, "waiting", RAID_F_WAITING, TB);
  add_member(&m.arr[1], "USB5", RAID_M_SYNC, 0, TB, 0);
  m.arr[1].raid_disks = 3;
  m.sel_arr = 0;
  m.ndisc = 0;
  add_disc(&m, "SD0", 31116288, "SD card, SC16G", true);
  add_disc(&m, "USB0", TB, "USB disc, WD Elements", false);
  add_disc(&m, "USB1", TB, "USB disc, WD Elements", false);
  add_disc(&m, "USB2", TB, "USB disc, Seagate", false);
  add_disc(&m, "USB3", TB, "USB disc, Seagate", false);
  add_disc(&m, "USB4", TB / 2, "USB disc", true);
  add_disc(&m, "USB5", 2 * TB, "USB disc", false);
  m.disc[6].usable = false;
  m.section = RP_SEC_DISCS;
  m.sel_disc = 6;
  shot("raid-discs", RP_WIDTH, rp_toolbar_v, rp_layout_v, &m);
  CHECK(showed("Spare for") && showed("Mounted as FatFS::STICK") && showed("not running") && showed("Wipe RAID data..."));
  CHECK(m.disc[0].kind == RD_MOUNTED && m.disc[1].kind == RD_MEMBER && m.disc[3].kind == RD_MEMBER && m.disc[4].kind == RD_FREE);
  CHECK(m.disc[5].kind == RD_MOUNTED && m.disc[6].kind == RD_FOREIGN);
  m.section = RP_SEC_ARRAYS;

  /* Create: the picks and what they make */
  m.dialog = RDLG_CREATE;
  m.level = 5;
  m.chunk = 2;
  m.bitmap = true;
  snprintf(m.name, sizeof m.name, "riscos:backup");
  m.pick[3] = 1;
  m.pick[4] = 1;
  CHECK(!rp_picks_ok(&m, &why) && strcmp(why, "ErrFew3") == 0);
  m.pick[5] = 1;
  m.disc[5].usable = true;
  m.disc[5].kind = RD_FREE;
  m.pick[4] = 1;
  CHECK(rp_picks_ok(&m, &why));
  m.level = 0;
  m.pick[3] = 2;
  CHECK(!rp_picks_ok(&m, &why) && strcmp(why, "ErrSpare0") == 0);
  m.pick[3] = 1;
  m.level = 5;
  shot("raid-create", RP_DWIDTH, NULL, rp_dialogue_v, &m);
  CHECK(showed("RAID 1: mirror") && showed("Everything on the discs you use will be ERASED") && showed("Erase") == false);
  rp_make_create(&m, &rc);
  CHECK(rc.level == 5 && rc.chunk_kib == 512 && rc.ndisks == 3 && strcmp(rc.device[0], "USB2") == 0 &&
        strcmp(rc.device[2], "USB4") == 0 && (rc.flags & RAID_CREATE_BITMAP) != 0 && strcmp(rc.name, "riscos:backup") == 0);
  m.pick[4] = 2;
  m.level = 5;
  rp_make_create(&m, &rc);
  CHECK(rc.ndisks == 2 && rc.nspares == 1 && strcmp(rc.device[2], "USB3") == 0);
  m.pick[4] = 1;
  m.dialog = RDLG_CONFIRM_CREATE;
  shot("raid-confirm-create", RP_DWIDTH, NULL, rp_dialogue_v, &m);
  CHECK(showed("These discs will be ERASED.") && showed("Erase discs and create") && showed("Back"));
  m.dialog = RDLG_ADD;
  m.replacing = false;
  m.pick_one = 3;
  shot("raid-add", RP_DWIDTH, NULL, rp_dialogue_v, &m);
  CHECK(showed("Erase disc and add"));
  m.replacing = true;
  m.sel_member = 1;
  shot("raid-replace", RP_DWIDTH, NULL, rp_dialogue_v, &m);
  CHECK(showed("Erase disc and replace"));
  m.dialog = RDLG_CONFIRM;
  m.confirm = RCA_DELETE;
  shot("raid-delete", RP_DWIDTH, NULL, rp_dialogue_v, &m);
  CHECK(showed("Delete array") && showed("type the array's name (MD0)"));
  m.confirm = RCA_FAIL;
  shot("raid-fail", RP_DWIDTH, NULL, rp_dialogue_v, &m);
  CHECK(showed("Mark failed"));
  {
    char t[40];

    rp_size_text(TB / 2, t, sizeof t);
    CHECK(strcmp(t, "512 GB") == 0);
    rp_size_text(100 * 2048, t, sizeof t);
    CHECK(strcmp(t, "100 MB") == 0);
    rp_size_text(3 * TB, t, sizeof t);
    CHECK(strcmp(t, "3.0 TB") == 0);
  }
}

/* --- Security (c.seclayout; Kernel h.security) ---------------------------------- */

static void sc_toolbar_v(const void *m) { sc_toolbar(m); }
static int  sc_layout_v(const void *m) { return sc_layout(m); }
static int  sc_dialogue_v(const void *m) { return sc_dialogue(m); }

static void security(void)
{
  static sc_model_t m;
  const char       *why;
  char              text[2048], key[66];
  uint8_t           k[32];

  load_messages("SecSetup");
  memset(&m, 0, sizeof m);
  m.admin = m.available = m.rd_loaded = m.key_set = true;
  snprintf(m.key_file, sizeof m.key_file, "SDFS::RISCOS.$.!Boot.Choices.Boot.RDKey");
  /* A Pi as shipped: every protection on, signing off; one old program. */
  sc_from_word(0x3Fu, &m.now);
  CHECK(sc_word(&m.now) == 0x3Fu && m.now.signing == SC_SIGN_OFF && m.now.on[SC_MODGUARD]);
  CHECK(sc_add(&m.now, "ADFS::HardDisc4.$.Apps.!OldDraw", &why));
  CHECK(!sc_add(&m.now, "adfs::harddisc4.$.apps.!olddraw", &why) && strcmp(why, "Already") == 0);
  CHECK(!sc_add(&m.now, "!OldDraw", &why) && strcmp(why, "BadName") == 0);
  m.page = m.now;
  CHECK(sc_same(&m.now, &m.page));
  shot("security-protections", SC_WIDTH, sc_toolbar_v, sc_layout_v, &m);
  CHECK(showed("Programs cannot run their own code privileged") && showed("Protections"));
  m.page.on[SC_SAFEBOOT] = false;
  CHECK(!sc_same(&m.now, &m.page) && sc_word(&m.page) == 0x37u);
  shot("security-protections-changed", SC_WIDTH, sc_toolbar_v, sc_layout_v, &m);
  CHECK(showed("Changes are used when you click Set."));
  m.page = m.now;
  m.section = SC_SEC_EXCEPT;
  CHECK(sc_add(&m.page, "SCSIFS::Stick.$.!Sunburst", &why));
  shot("security-exceptions", SC_WIDTH, sc_toolbar_v, sc_layout_v, &m);
  CHECK(showed("!OldDraw") && showed("ADFS::HardDisc4.$.Apps") && showed("!Sunburst"));
  sc_boot(&m.page, text, sizeof text);
  CHECK(strstr(text, "X SecException Clear\nX SecException Add ADFS::HardDisc4.$.Apps.!OldDraw\n"
                                         "X SecException Add SCSIFS::Stick.$.!Sunburst\n") != NULL);
  sc_remove(&m.page, 0);
  CHECK(m.page.n == 1 && strcmp(m.page.except[0], "SCSIFS::Stick.$.!Sunburst") == 0);
  m.page = m.now;
  m.section = SC_SEC_MODULES;
  m.page.signing = SC_SIGN_LOG;
  CHECK(sc_word(&m.page) == 0x13Fu);
  shot("security-modules", SC_WIDTH, sc_toolbar_v, sc_layout_v, &m);
  m.page = m.now;
  m.section = SC_SEC_REMOTE;
  shot("security-remote", SC_WIDTH, sc_toolbar_v, sc_layout_v, &m);
  CHECK(showed("A key is set") && showed("New key"));
  m.admin = false;
  m.section = SC_SEC_PROTECT;
  shot("security-notadmin", SC_WIDTH, sc_toolbar_v, sc_layout_v, &m);
  CHECK(showed("Only an administrator can change the protections."));
  m.admin = true;
  m.editing = true;
  shot("security-add", SC_DWIDTH, NULL, sc_dialogue_v, &m);
  for (int i = 0; i < 32; i++)
    k[i] = (uint8_t)(i * 17);
  sc_key_text(k, key);
  CHECK(strlen(key) == 65 && strncmp(key, "00112233", 8) == 0 && key[64] == '\n');
  sc_from_list("ADFS::4.$.!A\0ADFS::4.$.!B\0", &m.page);
  CHECK(m.page.n == 2 && strcmp(m.page.except[1], "ADFS::4.$.!B") == 0);
}

/* --- Time and date ---------------------------------------------------------------- */

static void td_toolbar_v(const void *m) { td_toolbar(m); }
static int  td_layout_v(const void *m) { return td_layout(m); }

static void timedate(void)
{
  static td_model_t m;
  static char       text[1200];
  char              alias[80], server[64];
  int               using, period;
  td_when_t         w = { 2026, 12, 31, 23, 59 };

  /* The plain C. */
  CHECK(td_days_in(2024, 2) == 29 && td_days_in(2026, 2) == 28 && td_days_in(2000, 2) == 29 &&
        td_days_in(1900, 2) == 28 && td_days_in(2026, 12) == 31);
  CHECK(td_weekday(2026, 12, 17) == 3 && td_weekday(2026, 12, 1) == 1 && td_weekday(2000, 1, 1) == 5);
  td_add_minutes(&w, 1);
  CHECK(w.year == 2027 && w.month == 1 && w.day == 1 && w.hour == 0 && w.minute == 0);
  td_add_minutes(&w, -60);
  CHECK(w.year == 2026 && w.month == 12 && w.day == 31 && w.hour == 23 && w.minute == 0);
  w = (td_when_t){ 2024, 3, 1, 0, 30 };
  td_add_minutes(&w, -31);
  CHECK(w.month == 2 && w.day == 29 && w.hour == 23 && w.minute == 59);

  load_messages("TimeSetup");
  memset(&m, 0, sizeof m);
  CHECK(td_insert_zone(&m, "Western Europe", 0, false) == 0);
  CHECK(td_insert_zone(&m, "Central Europe", 60, false) == 1);
  CHECK(td_insert_zone(&m, "Eastern", -300, false) == 0);
  CHECK(td_insert_zone(&m, "India", 330, false) == 3);
  CHECK(td_insert_zone(&m, "United Kingdom 'GMT'", 0, true) == 1);
  for (int o = -600; o <= 720; o += 60)
    (void)td_insert_zone(&m, "Somewhere", o, false);
  td_alias(&m.zone[m.zones - 1], alias, sizeof alias);
  CHECK(strcmp(alias, "UTC+12:00 Somewhere") == 0);
  td_alias(&m.zone[0], alias, sizeof alias);
  CHECK(strcmp(alias, "UTC-10:00 Somewhere") == 0);
  {
    int uk = td_find_alias(&m, "UTC+00:00 United Kingdom 'GMT'");
    int in = td_find_offset(&m, 330);

    CHECK(uk >= 0 && m.zone[uk].autodst && in >= 0 && strcmp(m.zone[in].name, "India") == 0);
    m.now_zone = m.zone_sel = uk;
    m.zone_top = uk - 2;
  }
  m.admin = true;
  m.net_have = true;
  snprintf(m.now_text, sizeof m.now_text, "Thursday 17 December 2026, 14:32:05 GMT");
  m.when = (td_when_t){ 2026, 12, 17, 14, 32 };
  m.cal_year = 2026;
  m.cal_month = 12;
  snprintf(m.date_text, sizeof m.date_text, "Thursday 17th December 2026");
  snprintf(m.hour_text, sizeof m.hour_text, "14");
  snprintf(m.minute_text, sizeof m.minute_text, "32");
  snprintf(m.offset_text, sizeof m.offset_text, "+00:00");
  m.now_autodst = m.autodst = true;
  m.now_using = m.using = TD_USING_AUTO;
  snprintf(m.server, sizeof m.server, "uk.pool.ntp.org");
  snprintf(m.now_server, sizeof m.now_server, "uk.pool.ntp.org");
  m.now_period = m.period = 1;
  snprintf(m.net_state, sizeof m.net_state, "12 minutes ago");
  snprintf(m.example[0], 32, "Thu 17 Dec");
  snprintf(m.example[1], 32, "17/12/2026");
  snprintf(m.example[2], 32, "2026-12-17");
  snprintf(m.example[3], 32, "12/17/2026");
  snprintf(m.example12, sizeof m.example12, "2:05 pm");
  m.now_by_net = m.by_net = false;
  CHECK(!td_changed(&m));
  shot("time-date", TD_WIDTH, td_toolbar_v, td_layout_v, &m);
  CHECK(showed("December 2026") && showed("17") && showed("Thursday 17th December 2026") && showed("Manually"));
  m.edited = true;
  CHECK(td_changed(&m));
  m.edited = false;
  m.section = TD_SEC_ZONE;
  shot("time-zone", TD_WIDTH, td_toolbar_v, td_layout_v, &m);
  CHECK(showed("United Kingdom 'GMT'") && showed("UTC+00:00") && showed("Summer time now"));
  m.section = TD_SEC_NET;
  m.by_net = true;
  shot("time-net", TD_WIDTH, td_toolbar_v, td_layout_v, &m);
  CHECK(showed("uk.pool.ntp.org") && showed("Every 30 minutes") && showed("12 minutes ago"));
  m.section = TD_SEC_CLOCK;
  m.hour12 = true;
  m.dstyle = 1;
  CHECK(td_clock_changed(&m));
  shot("time-clock", TD_WIDTH, td_toolbar_v, td_layout_v, &m);
  CHECK(showed("12-hour") && showed("17/12/2026"));
  td_clock_args(&m, text, sizeof text);
  CHECK(strcmp(text, "-12Hour -DateDMY") == 0);
  m.admin = false;
  m.section = TD_SEC_DATE;
  shot("time-date-user", TD_WIDTH, td_toolbar_v, td_layout_v, &m);
  CHECK(showed("Only an administrator"));
  m.admin = true;

  /* 5.30's file, both ways (its h.defines tags; the card's own file). */
  td_tasks_file(&m, text, sizeof text);
  CHECK(strstr(text, "| Locality:UTC+00:00_United_Kingdom_'GMT'\n") != NULL &&
        strstr(text, "| ServerSelector:3\n") != NULL && strstr(text, "Set NetTime$Server uk.pool.ntp.org\n") != NULL &&
        strstr(text, "If <NetTime$Loaded> Then NetTime_PollInterval 1800\n") != NULL &&
        strncmp(text, "| This file was automatically generated by !TimeSetup\n| Format:11\n", 66) == 0);
  td_read_tasks(text, alias, sizeof alias, server, sizeof server, &using, &period);
  CHECK(strcmp(alias, "UTC+00:00 United Kingdom 'GMT'") == 0 && strcmp(server, "uk.pool.ntp.org") == 0 &&
        using == TD_USING_AUTO && period == 1);
  td_read_tasks("| This file was automatically generated by !TimeSetup\n| Format:11\n"
                "| Locality:UTC+00:00_UK_'GMT'\n| ServerSelector:0\n\nSet NetTime$Server pool.ntp.org\n"
                "SetEval NetTime$Loaded 1\nIf <NetTime$Loaded> Then NetTime_PollInterval 86400\n",
                alias, sizeof alias, server, sizeof server, &using, &period);
  CHECK(strcmp(alias, "UTC+00:00 UK 'GMT'") == 0 && strcmp(server, "pool.ntp.org") == 0 && using == 0 && period == 4);
  m.by_net = false;
  td_tasks_file(&m, text, sizeof text);
  CHECK(strstr(text, "ServerSelector") == NULL && strstr(text, "NetTime") == NULL);
  td_read_tasks(text, alias, sizeof alias, server, sizeof server, &using, &period);
  CHECK(using == -1);
}

int main(void)
{
  timedate();
  security();
  raid();
  theme();
  sound();
  pinboard();
  bin();
  sys();
  phone();
  phonelink();
  casting();
  iconbar();
  filer();
  desktops();
  jobs();
  firewall();
  printers();
  queue();
  printf("pageshots: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
