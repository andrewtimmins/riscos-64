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

/* icaltest: c.ical on this computer (gmake caltest).
 *
 *   icaltest <directory of test.ics>
 *
 * The recurrence rules are RFC 5545 3.8.5.3's own examples with the
 * dates the RFC lists; the zones' changes were checked against the IANA
 * database (Python's zoneinfo) when this was written; the .ics files are
 * exports in the style of Google, Outlook (Exchange) and Apple, written
 * for the test with no real person's data. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ical.h"

static int pass, failed;

static void check(bool ok, const char *fmt, ...)
{
  va_list ap;
  if (ok) {
    pass++;
    return;
  }
  failed++;
  printf("FAIL: ");
  va_start(ap, fmt);
  vprintf(fmt, ap);
  va_end(ap);
  printf("\n");
}

static void check_str(const char *got, const char *want, const char *what)
{
  check(got != NULL && strcmp(got, want) == 0, "%s:\n   got  [%s]\n   want [%s]", what, got ? got : "(null)", want);
}

static char *slurp(const char *dir, const char *name, size_t *n)
{
  char  path[512];
  FILE *f;
  char *p;
  long  len;

  snprintf(path, sizeof path, "%s/%s", dir, name);
  if ((f = fopen(path, "rb")) == NULL) {
    printf("FAIL: cannot open %s\n", path);
    exit(1);
  }
  fseek(f, 0, SEEK_END);
  len = ftell(f);
  fseek(f, 0, SEEK_SET);
  p = malloc((size_t)len + 1);
  if (fread(p, 1, (size_t)len, f) != (size_t)len)
    exit(1);
  p[len] = '\0';
  fclose(f);
  *n = (size_t)len;
  return p;
}

static ical_comp_t *load(const char *dir, const char *name)
{
  size_t       n;
  char        *t = slurp(dir, name, &n), err[200];
  ical_comp_t *c = ical_parse(t, n, err, sizeof err);
  check(c != NULL, "%s does not parse: %s", name, err);
  free(t);
  return c;
}

static void fmt_utc(int64_t t, char *b, size_t n)
{
  int y, mo, d, h, mi, s;
  ical_civil_from(t, &y, &mo, &d, &h, &mi, &s);
  snprintf(b, n, "%04d%02d%02dT%02d%02dZ", y, mo, d, h, mi);
}

/* ------------------------------------------------------------------ RFC 5545's rules */

typedef struct {
  char  *s;
  size_t n, cap;
  int    max;
  int    got;
  bool   times;
} list_t;

static bool collect(void *ctx, int64_t local)
{
  list_t *l = ctx;
  char    b[40];
  int     y, mo, d, h, mi, s;
  ical_civil_from(local, &y, &mo, &d, &h, &mi, &s);
  if (l->times)
    snprintf(b, sizeof b, "%s%04d%02d%02dT%02d%02d", l->n ? " " : "", y, mo, d, h, mi);
  else
    snprintf(b, sizeof b, "%s%04d%02d%02d", l->n ? " " : "", y, mo, d);
  if (l->n + strlen(b) + 1 > l->cap) {
    l->cap = (l->cap + strlen(b) + 1) * 2;
    l->s = realloc(l->s, l->cap);
  }
  strcpy(l->s + l->n, b);
  l->n += strlen(b);
  return ++l->got < l->max;
}

static void rule(const char *dtstart, const char *rr, int max, const char *want, bool times)
{
  ical_rrule_t r;
  ical_time_t  t;
  list_t       l = { 0 };
  const ical_zone_t *ny = ical_zone_find(NULL, "America/New_York");

  l.max = max > 0 ? max : 100000;
  l.times = times;
  check(ical_time_parse(dtstart, "America/New_York", &t), "time %s", dtstart);
  if (!ical_rrule_parse(rr, &r)) {
    check(false, "rule %s does not parse", rr);
    return;
  }
  ical_rrule_expand(&r, ical_civil(t.y, t.mo, t.d, t.h, t.mi, t.s), false, ny, ical_civil(2030, 1, 1, 0, 0, 0),
                    collect, &l);
  char what[300];
  snprintf(what, sizeof what, "RRULE:%s from %s", rr, dtstart);
  check_str(l.s ? l.s : "", want, what);
  free(l.s);
}

static void rfc_rules(void)
{
  rule("19970902T090000", "FREQ=DAILY;COUNT=10", 0,
       "19970902 19970903 19970904 19970905 19970906 19970907 19970908 19970909 19970910 19970911", false);
  {
    ical_rrule_t r;
    list_t       l = { 0 };
    l.max = 100000;
    ical_rrule_parse("FREQ=DAILY;UNTIL=19971224T000000Z", &r);
    ical_rrule_expand(&r, ical_civil(1997, 9, 2, 9, 0, 0), false, ical_zone_find(NULL, "America/New_York"),
                      ical_civil(2030, 1, 1, 0, 0, 0), collect, &l);
    check(l.got == 113, "daily until 24/12/1997: 113, got %d", l.got);
    free(l.s);
  }
  rule("19970902T090000", "FREQ=DAILY;INTERVAL=2", 6, "19970902 19970904 19970906 19970908 19970910 19970912", false);
  rule("19970902T090000", "FREQ=DAILY;INTERVAL=10;COUNT=5", 0, "19970902 19970912 19970922 19971002 19971012", false);
  {
    ical_rrule_t r;
    list_t       l = { 0 };
    l.max = 100000;
    ical_rrule_parse("FREQ=YEARLY;UNTIL=20000131T140000Z;BYMONTH=1;BYDAY=SU,MO,TU,WE,TH,FR,SA", &r);
    ical_rrule_expand(&r, ical_civil(1998, 1, 1, 9, 0, 0), false, ical_zone_find(NULL, "America/New_York"),
                      ical_civil(2030, 1, 1, 0, 0, 0), collect, &l);
    check(l.got == 93, "every day in January for 3 years: 93, got %d", l.got);
    free(l.s);
    memset(&l, 0, sizeof l);
    l.max = 100000;
    ical_rrule_parse("FREQ=DAILY;UNTIL=20000131T140000Z;BYMONTH=1", &r);
    ical_rrule_expand(&r, ical_civil(1998, 1, 1, 9, 0, 0), false, ical_zone_find(NULL, "America/New_York"),
                      ical_civil(2030, 1, 1, 0, 0, 0), collect, &l);
    check(l.got == 93, "the same by DAILY;BYMONTH=1: 93, got %d", l.got);
    free(l.s);
  }
  rule("19970902T090000", "FREQ=WEEKLY;COUNT=10", 0,
       "19970902 19970909 19970916 19970923 19970930 19971007 19971014 19971021 19971028 19971104", false);
  rule("19970902T090000", "FREQ=WEEKLY;UNTIL=19971224T000000Z", 0,
       "19970902 19970909 19970916 19970923 19970930 19971007 19971014 19971021 19971028 19971104 19971111 19971118 "
       "19971125 19971202 19971209 19971216 19971223", false);
  rule("19970902T090000", "FREQ=WEEKLY;COUNT=10;WKST=SU;BYDAY=TU,TH", 0,
       "19970902 19970904 19970909 19970911 19970916 19970918 19970923 19970925 19970930 19971002", false);
  rule("19970901T090000", "FREQ=WEEKLY;INTERVAL=2;UNTIL=19971224T000000Z;WKST=SU;BYDAY=MO,WE,FR", 0,
       "19970901 19970903 19970905 19970915 19970917 19970919 19970929 19971001 19971003 19971013 19971015 19971017 "
       "19971027 19971029 19971031 19971110 19971112 19971114 19971124 19971126 19971128 19971208 19971210 19971212 "
       "19971222", false);
  rule("19970902T090000", "FREQ=WEEKLY;INTERVAL=2;COUNT=8;WKST=SU;BYDAY=TU,TH", 0,
       "19970902 19970904 19970916 19970918 19970930 19971002 19971014 19971016", false);
  rule("19970905T090000", "FREQ=MONTHLY;COUNT=10;BYDAY=1FR", 0,
       "19970905 19971003 19971107 19971205 19980102 19980206 19980306 19980403 19980501 19980605", false);
  rule("19970907T090000", "FREQ=MONTHLY;INTERVAL=2;COUNT=10;BYDAY=1SU,-1SU", 0,
       "19970907 19970928 19971102 19971130 19980104 19980125 19980301 19980329 19980503 19980531", false);
  rule("19970922T090000", "FREQ=MONTHLY;COUNT=6;BYDAY=-2MO", 0,
       "19970922 19971020 19971117 19971222 19980119 19980216", false);
  rule("19970928T090000", "FREQ=MONTHLY;BYMONTHDAY=-3", 6, "19970928 19971029 19971128 19971229 19980129 19980226",
       false);
  rule("19970902T090000", "FREQ=MONTHLY;COUNT=10;BYMONTHDAY=2,15", 0,
       "19970902 19970915 19971002 19971015 19971102 19971115 19971202 19971215 19980102 19980115", false);
  rule("19970930T090000", "FREQ=MONTHLY;COUNT=10;BYMONTHDAY=1,-1", 0,
       "19970930 19971001 19971031 19971101 19971130 19971201 19971231 19980101 19980131 19980201", false);
  rule("19970910T090000", "FREQ=MONTHLY;INTERVAL=18;COUNT=10;BYMONTHDAY=10,11,12,13,14,15", 0,
       "19970910 19970911 19970912 19970913 19970914 19970915 19990310 19990311 19990312 19990313", false);
  rule("19970902T090000", "FREQ=MONTHLY;INTERVAL=2;BYDAY=TU", 18,
       "19970902 19970909 19970916 19970923 19970930 19971104 19971111 19971118 19971125 19980106 19980113 19980120 "
       "19980127 19980303 19980310 19980317 19980324 19980331", false);
  rule("19970610T090000", "FREQ=YEARLY;COUNT=10;BYMONTH=6,7", 0,
       "19970610 19970710 19980610 19980710 19990610 19990710 20000610 20000710 20010610 20010710", false);
  rule("19970310T090000", "FREQ=YEARLY;INTERVAL=2;COUNT=10;BYMONTH=1,2,3", 0,
       "19970310 19990110 19990210 19990310 20010110 20010210 20010310 20030110 20030210 20030310", false);
  rule("19970101T090000", "FREQ=YEARLY;INTERVAL=3;COUNT=10;BYYEARDAY=1,100,200", 0,
       "19970101 19970410 19970719 20000101 20000409 20000718 20030101 20030410 20030719 20060101", false);
  rule("19970519T090000", "FREQ=YEARLY;BYDAY=20MO", 3, "19970519 19980518 19990517", false);
  rule("19970512T090000", "FREQ=YEARLY;BYWEEKNO=20;BYDAY=MO", 3, "19970512 19980511 19990517", false);
  rule("19970313T090000", "FREQ=YEARLY;BYMONTH=3;BYDAY=TH", 11,
       "19970313 19970320 19970327 19980305 19980312 19980319 19980326 19990304 19990311 19990318 19990325", false);
  rule("19970605T090000", "FREQ=YEARLY;BYDAY=TH;BYMONTH=6,7,8", 13,
       "19970605 19970612 19970619 19970626 19970703 19970710 19970717 19970724 19970731 19970807 19970814 19970821 "
       "19970828", false);
  rule("19970913T090000", "FREQ=MONTHLY;BYDAY=SA;BYMONTHDAY=7,8,9,10,11,12,13", 10,
       "19970913 19971011 19971108 19971213 19980110 19980207 19980307 19980411 19980509 19980613", false);
  rule("19961105T090000", "FREQ=YEARLY;INTERVAL=4;BYMONTH=11;BYDAY=TU;BYMONTHDAY=2,3,4,5,6,7,8", 3,
       "19961105 20001107 20041102", false);
  rule("19970904T090000", "FREQ=MONTHLY;COUNT=3;BYDAY=TU,WE,TH;BYSETPOS=3", 0, "19970904 19971007 19971106", false);
  rule("19970929T090000", "FREQ=MONTHLY;BYDAY=MO,TU,WE,TH,FR;BYSETPOS=-2", 7,
       "19970929 19971030 19971127 19971230 19980129 19980226 19980330", false);
  rule("19970902T090000", "FREQ=MINUTELY;INTERVAL=15;COUNT=6", 0,
       "19970902T0900 19970902T0915 19970902T0930 19970902T0945 19970902T1000 19970902T1015", true);
  rule("19970902T090000", "FREQ=MINUTELY;INTERVAL=90;COUNT=4", 0,
       "19970902T0900 19970902T1030 19970902T1200 19970902T1330", true);
  rule("19970902T090000", "FREQ=DAILY;BYHOUR=9,10,11,12,13,14,15,16;BYMINUTE=0,20,40", 9,
       "19970902T0900 19970902T0920 19970902T0940 19970902T1000 19970902T1020 19970902T1040 19970902T1100 "
       "19970902T1120 19970902T1140", true);
  rule("19970805T090000", "FREQ=WEEKLY;INTERVAL=2;COUNT=4;BYDAY=TU,SU;WKST=MO", 0, "19970805 19970810 19970819 19970824",
       false);
  rule("19970805T090000", "FREQ=WEEKLY;INTERVAL=2;COUNT=4;BYDAY=TU,SU;WKST=SU", 0, "19970805 19970817 19970819 19970831",
       false);
  rule("20070115T090000", "FREQ=MONTHLY;BYMONTHDAY=15,30;COUNT=5", 0, "20070115 20070130 20070215 20070315 20070330",
       false);
  rule("20070131T090000", "FREQ=MONTHLY;COUNT=4", 0, "20070131 20070331 20070531 20070731", false);
  rule("20080229T090000", "FREQ=YEARLY;COUNT=3", 0, "20080229 20120229 20160229", false);

  /* the rule written as it was read */
  {
    ical_rrule_t r;
    char         b[300];
    ical_rrule_parse("FREQ=MONTHLY;INTERVAL=2;COUNT=10;BYDAY=1SU,-1SU;WKST=SU", &r);
    ical_rrule_format(&r, b, sizeof b);
    check_str(b, "FREQ=MONTHLY;INTERVAL=2;COUNT=10;BYDAY=1SU,-1SU;WKST=SU", "rule written back");
    check(!ical_rrule_parse("FREQ=WEEKLY;COUNT=2;UNTIL=20260101T000000Z", &r), "COUNT with UNTIL refused");
    check(!ical_rrule_parse("FREQ=FORTNIGHTLY", &r), "an unknown FREQ refused");
    check(!ical_rrule_parse("BYDAY=MO", &r), "no FREQ refused");
  }
}

/* ------------------------------------------------------------------ time zones */

static int64_t utc(const char *s)
{
  ical_time_t t;
  ical_time_parse(s, NULL, &t);
  return ical_civil(t.y, t.mo, t.d, t.h, t.mi, t.s);
}

static void zones(void)
{
  static const struct {
    const char *z, *at;
    int         off;
  } T[] = {
    { "Europe/London", "20260329T005959Z", 0 },         { "Europe/London", "20260329T010000Z", 3600 },
    { "Europe/London", "20261025T005959Z", 3600 },      { "Europe/London", "20261025T010000Z", 0 },
    { "America/New_York", "20260308T065959Z", -18000 }, { "America/New_York", "20260308T070000Z", -14400 },
    { "America/New_York", "20261101T055959Z", -14400 }, { "America/New_York", "20261101T060000Z", -18000 },
    { "Australia/Sydney", "20261003T155959Z", 36000 },  { "Australia/Sydney", "20261003T160000Z", 39600 },
    { "Australia/Sydney", "20260404T155959Z", 39600 },  { "Australia/Sydney", "20260404T160000Z", 36000 },
    { "Pacific/Auckland", "20260926T135959Z", 43200 },  { "Pacific/Auckland", "20260926T140000Z", 46800 },
    { "Europe/Paris", "20261025T005959Z", 7200 },       { "Europe/Paris", "20261025T010000Z", 3600 },
    { "Europe/Helsinki", "20260329T010000Z", 10800 },   { "GMT Standard Time", "20260701T120000Z", 3600 },
    { "/mozilla.org/20050126_1/Europe/Paris", "20260101T000000Z", 3600 },
    { "Asia/Kolkata", "20260101T000000Z", 19800 },      { "UTC", "20260701T000000Z", 0 },
  };
  for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) {
    const ical_zone_t *z = ical_zone_find(NULL, T[i].z);
    check(z != NULL, "zone %s built in", T[i].z);
    if (z != NULL)
      check(ical_zone_offset(z, utc(T[i].at)) == T[i].off, "%s at %s: %d, want %d", T[i].z, T[i].at,
            ical_zone_offset(z, utc(T[i].at)), T[i].off);
  }
  check(ical_zone_find(NULL, "Mars/Olympus_Mons") == NULL, "an unknown zone is none");
  {
    const ical_zone_t *l = ical_zone_find(NULL, "Europe/London");
    char               b[40];
    /* in the spring gap: the offset from before it (RFC 5545 3.3.5) */
    fmt_utc(ical_zone_to_utc(l, utc("20260329T013000Z")), b, sizeof b);
    check_str(b, "20260329T0130Z", "01:30 on 29/03/2026 in London (does not exist)");
    /* twice in the autumn: the first */
    fmt_utc(ical_zone_to_utc(l, utc("20261025T013000Z")), b, sizeof b);
    check_str(b, "20261025T0030Z", "01:30 on 25/10/2026 in London (happens twice)");
    fmt_utc(ical_zone_to_utc(l, utc("20261222T140000Z")), b, sizeof b);
    check_str(b, "20261222T1400Z", "14:00 on 22/12/2026 in London");
    fmt_utc(ical_zone_to_utc(l, utc("20260701T140000Z")), b, sizeof b);
    check_str(b, "20260701T1300Z", "14:00 on 01/07/2026 in London");
  }
}

/* ------------------------------------------------------------------ the format */

static void format_tests(void)
{
  char *e = ical_text_escape("Meet, eat; then\\home\nthe end");
  check_str(e, "Meet\\, eat\\; then\\\\home\\nthe end", "TEXT escaped");
  char *u = ical_text_unescape(e);
  check_str(u, "Meet, eat; then\\home\nthe end", "TEXT unescaped");
  free(e);
  free(u);
  u = ical_text_unescape("A\\NB\\,C");
  check_str(u, "A\nB,C", "\\N is a line end too");
  free(u);

  int64_t d = 0;
  char    b[40];
  check(ical_duration_parse("-P0DT0H30M0S", &d) && d == -1800, "-P0DT0H30M0S");
  check(ical_duration_parse("P1W", &d) && d == 604800, "P1W");
  check(ical_duration_parse("PT1H30M", &d) && d == 5400, "PT1H30M");
  check(ical_duration_parse("P1DT12H", &d) && d == 129600, "P1DT12H");
  check(!ical_duration_parse("P1H", &d), "P1H refused (H belongs after T)");
  check(!ical_duration_parse("PT", &d), "PT refused");
  ical_duration_format(5400, b, sizeof b);
  check_str(b, "PT1H30M", "5400 s");
  ical_duration_format(-900, b, sizeof b);
  check_str(b, "-PT15M", "-900 s");
  ical_duration_format(14 * 86400, b, sizeof b);
  check_str(b, "P2W", "two weeks");
  ical_duration_format(86400 + 3600, b, sizeof b);
  check_str(b, "P1DT1H", "a day and an hour");

  ical_time_t t;
  check(ical_time_parse("20261222T140000Z", NULL, &t) && t.kind == ICAL_UTC && t.h == 14, "a UTC time");
  check(ical_time_parse("20261222", NULL, &t) && t.kind == ICAL_DATE, "a DATE");
  check(ical_time_parse("20261222T140000", "Europe/London", &t) && t.kind == ICAL_ZONED, "a zoned time");
  check(!ical_time_parse("20260230", NULL, &t), "30 February refused");
  check(!ical_time_parse("2026122", NULL, &t), "a short date refused");

  /* folding: no line over 75 octets, no UTF-8 character split, the
   * same text read back */
  {
    ical_comp_t *cal = ical_comp_new("VCALENDAR"), *ev = ical_comp_new("VEVENT"), *back;
    char         s[600] = "";
    for (int i = 0; i < 40; i++)
      strcat(s, i % 3 ? "Café é " : "€€ ");
    ical_comp_add(cal, ev);
    ical_prop_add(cal, "VERSION", "2.0");
    ical_text_set(ev, "SUMMARY", s);
    ical_prop_t *a = ical_prop_add(ev, "ATTENDEE", "mailto:chris@example.com");
    ical_param_set(a, "CN", "Lee, Chris: the boss");
    size_t n;
    char  *w = ical_write(cal, &n);
    bool   ok = true;
    for (char *l = w; *l != '\0';) {
      char  *end = strstr(l, "\r\n");
      size_t len = (size_t)(end - l);
      if (len > 75)
        ok = false;
      if (l != w && l[-1] == '\n' && *l == ' ' && ((unsigned char)l[1] & 0xC0) == 0x80)
        ok = false;
      l = end + 2;
    }
    check(ok, "folded lines are at most 75 octets and split no character");
    check(strstr(w, "CN=\"Lee, Chris: the boss\"") != NULL, "a parameter with , and : is quoted");
    back = ical_parse(w, n, NULL, 0);
    char *s2 = back ? ical_text_get(ical_comp_next(back, "VEVENT", NULL), "SUMMARY") : NULL;
    check_str(s2, s, "long UTF-8 SUMMARY read back");
    check_str(back ? ical_param_get(ical_prop_get(ical_comp_next(back, "VEVENT", NULL), "ATTENDEE"), "CN") : NULL,
              "Lee, Chris: the boss", "quoted CN read back");
    free(s2);
    free(w);
    ical_free(back);
    ical_free(cal);
  }
  /* tolerated: LF line ends, a tab fold, lower case names, a bad line */
  {
    const char *t = "BEGIN:vcalendar\nversion:2.0\nBEGIN:VEVENT\nUID:x\nsummary:one\n\ttwo\nthis is not a line\n"
                    "DTSTART:20261201T100000Z\nEND:VEVENT\nEND:VCALENDAR\n";
    char         err[100];
    ical_comp_t *c = ical_parse(t, strlen(t), err, sizeof err);
    char        *s = c ? ical_text_get(ical_comp_next(c, "VEVENT", NULL), "SUMMARY") : NULL;
    check_str(s, "onetwo", "LF ends and a tab fold");
    check(c != NULL && strstr(err, "Line 7") != NULL, "a line that is not one is reported (%s)", err);
    free(s);
    ical_free(c);
    check(ical_parse("hello", 5, err, sizeof err) == NULL, "text without VCALENDAR refused");
  }
}

static void roundtrip(const char *dir, const char *name, unsigned want_events)
{
  ical_comp_t *a = load(dir, name), *b;
  char        *w1, *w2;
  size_t       n1, n2;
  unsigned     ne = 0;

  if (a == NULL)
    return;
  for (ical_comp_t *e = NULL; (e = ical_comp_next(a, "VEVENT", e)) != NULL;)
    ne++;
  check(ne == want_events, "%s: %u VEVENTs, want %u", name, ne, want_events);
  w1 = ical_write(a, &n1);
  b = ical_parse(w1, n1, NULL, 0);
  w2 = b != NULL ? ical_write(b, &n2) : NULL;
  check(w2 != NULL && n1 == n2 && memcmp(w1, w2, n1) == 0, "%s written, read and written again the same", name);
  free(w1);
  free(w2);
  ical_free(a);
  ical_free(b);
}

/* ------------------------------------------------------------------ the exports */

static char *occs(ical_comp_t *cal, const char *from, const char *to, bool todos)
{
  ical_occ_t *o;
  int         n = ical_expand(cal, utc(from), utc(to), ical_zone_find(NULL, "Europe/London"), todos, &o);
  static char out[4096];
  size_t      k = 0;

  out[0] = '\0';
  for (int i = 0; i < n; i++) {
    char  s[40], e[40], *sum = ical_text_get(o[i].event, "SUMMARY");
    fmt_utc(o[i].start, s, sizeof s);
    fmt_utc(o[i].end, e, sizeof e);
    k += (size_t)snprintf(out + k, sizeof out - k, "%s%s-%s %s%s", i ? " | " : "", s, e, sum ? sum : "",
                          o[i].all_day ? " (all day)" : "");
    free(sum);
  }
  free(o);
  return out;
}

static void exports(const char *dir)
{
  ical_comp_t *g = load(dir, "google.ics"), *o = load(dir, "outlook.ics"), *a = load(dir, "apple.ics"),
              *r = load(dir, "rfc5545.ics");

  if (g == NULL || o == NULL || a == NULL || r == NULL)
    return;

  /* Google: a weekly event with an EXDATE and a moved occurrence */
  check_str(occs(g, "20261201T000000Z", "20270101T000000Z", false),
            "20261201T1830Z-20261201T2000Z Choir | 20261208T1830Z-20261208T2000Z Choir | "
            "20261215T1900Z-20261215T2100Z Choir (concert rehearsal) | "
            "20261217T1330Z-20261217T1415Z Haircut ✂ — Café Noir, Rue de l'Église | "
            "20261222T1830Z-20261222T2000Z Choir | 20261224T0000Z-20261228T0000Z Christmas at Mum's (all day)",
            "google.ics in December 2026");
  check_str(occs(g, "20261019T000000Z", "20261101T000000Z", false),
            "20261020T1730Z-20261020T1900Z Choir | 20261027T1830Z-20261027T2000Z Choir",
            "google.ics across the end of summer time (18:30 local both)");
  {
    char *d = ical_text_get(ical_comp_next(g, "VEVENT", NULL), "DESCRIPTION");
    check_str(d, "Choir practice in the church hall, Mill Lane.\nBring the Christmas music; and a pencil.",
              "google.ics folded, escaped DESCRIPTION");
    free(d);
  }
  {
    ical_occ_t *oc;
    int64_t     al[8];
    int         n = ical_expand(g, utc("20261201T000000Z"), utc("20261202T000000Z"), NULL, false, &oc);
    check(n == 1 && ical_alarms(g, &oc[0], al, 8) == 1 && al[0] == utc("20261201T180000Z"),
          "google.ics: the Choir's reminder half an hour before");
    free(oc);
  }

  /* Outlook: Windows zone names, UNTIL, an invitation */
  check_str(occs(o, "20261201T000000Z", "20270301T000000Z", false),
            "20261222T1400Z-20261222T1500Z Project review | 20261229T1400Z-20261229T1500Z Project review | "
            "20270105T1400Z-20270105T1500Z Project review | 20270112T1400Z-20270112T1500Z Project review | "
            "20270119T1400Z-20270119T1500Z Project review | 20270126T1400Z-20270126T1500Z Project review | "
            "20270202T1400Z-20270202T1500Z Project review | 20270209T1400Z-20270209T1500Z Project review | "
            "20270216T1400Z-20270216T1500Z Project review | 20270223T1400Z-20270223T1500Z Project review",
            "outlook.ics: weekly until 23/02/2027 (the last one included)");
  check(ical_method(o) == ITIP_REQUEST, "outlook.ics is a REQUEST");
  {
    ical_comp_t *ev = ical_comp_next(o, "VEVENT", NULL);
    check_str(ical_partstat(ev, "TEST@example.org"), "NEEDS-ACTION", "Test has not answered");
    check(ical_partstat(ev, "nobody@example.org") == NULL, "nobody is not invited");
    check_str(ical_param_get(ical_prop_nth(ev, "ATTENDEE", 2), "CN"), "Lee, Chris", "quoted CN with a comma");
  }

  /* Apple: last Friday monthly, absolute and repeating alarms, all-day
   * across the year's end, a floating time, a to-do */
  check_str(occs(a, "20261201T000000Z", "20270101T000000Z", true),
            "20261218T1500Z-20261218T1545Z Floating: tea at three wherever I am | "
            "20261219T0000Z-20261220T0000Z Post the Christmas cards (all day) | "
            "20261225T1600Z-20261225T1700Z Month-end figures | "
            "20261231T0000Z-20270102T0000Z New Year (all day)",
            "apple.ics in December 2026, to-dos included");
  check_str(occs(a, "20260601T000000Z", "20260701T000000Z", false), "20260626T1500Z-20260626T1600Z Month-end figures",
            "apple.ics in June 2026 (summer time)");
  {
    ical_occ_t *oc;
    int64_t     al[8];
    int         n = ical_expand(a, utc("20261225T000000Z"), utc("20261226T000000Z"), NULL, false, &oc), k = 0;
    char        b[200] = "", t[40];
    if (n == 1)
      k = ical_alarms(a, &oc[0], al, 8);
    for (int i = 0; i < k; i++) {
      fmt_utc(al[i], t, sizeof t);
      strcat(b, i ? " " : "");
      strcat(b, t);
    }
    check_str(b, "20261225T0900Z 20261225T1500Z 20261225T1510Z 20261225T1520Z", "apple.ics alarms on 25/12/2026");
    free(oc);
  }

  /* RFC 5545 section 4: two calendars in one file, a TZID defined there */
  {
    unsigned ne = 0;
    for (ical_comp_t *e = NULL; (e = ical_comp_next(r, "VEVENT", e)) != NULL;)
      ne++;
    check(ne == 2, "rfc5545.ics: two calendars made one, %u events", ne);
    char *d = ical_text_get(ical_comp_next(r, "VEVENT", NULL), "DESCRIPTION");
    check_str(d, "Networld+Interop Conference and Exhibit\nAtlanta World Congress Center\nAtlanta, Georgia",
              "RFC 5545's folded DESCRIPTION");
    free(d);
    /* before the zone's first onset: its first TZOFFSETFROM (-0400), as
     * the truncated VTIMEZONE in the RFC's example gives */
    check_str(occs(r, "19980301T000000Z", "19980401T000000Z", false),
              "19980312T1230Z-19980312T1330Z XYZ Project Review", "RFC 5545's meeting in its own zone");
  }

  /* writing a new event */
  {
    ical_comp_t *cal = ical_comp_new("VCALENDAR"), *ev = ical_comp_new("VEVENT");
    ical_time_t  st = { 2026, 12, 23, 10, 0, 0, ICAL_ZONED, "Europe/London" }, en = st;
    ical_prop_add(cal, "VERSION", "2.0");
    ical_prop_add(cal, "PRODID", "-//test//EN");
    ical_comp_add(cal, ev);
    ical_prop_add(ev, "UID", "new-1@example.org");
    en.h = 11;
    ical_prop_set_time(ev, "DTSTART", &st);
    ical_prop_set_time(ev, "DTEND", &en);
    ical_prop_add(ev, "RRULE", "FREQ=WEEKLY;BYDAY=WE;COUNT=3");
    ical_text_set(ev, "SUMMARY", "Pi 5 port review");
    char *w = ical_write(cal, NULL);
    check(strstr(w, "DTSTART;TZID=Europe/London:20261223T100000\r\n") != NULL, "DTSTART written with its TZID");
    check_str(occs(cal, "20261201T000000Z", "20270201T000000Z", false),
              "20261223T1000Z-20261223T1100Z Pi 5 port review | 20261230T1000Z-20261230T1100Z Pi 5 port review | "
              "20270106T1000Z-20270106T1100Z Pi 5 port review",
              "a new weekly event, three times");
    free(w);
    ical_free(cal);
  }
  ical_free(g);
  ical_free(o);
  ical_free(a);
  ical_free(r);
}

/* ------------------------------------------------------------------ invitations */

static void itip(const char *dir)
{
  ical_comp_t *req = load(dir, "outlook.ics"), *reply, *store, *res = NULL;
  int64_t      now = utc("20261218T100000Z");
  char        *w;

  if (req == NULL)
    return;
  reply = ical_itip_reply(req, "mailto:test@example.org", "ACCEPTED", "See you there", now);
  check(reply != NULL && ical_method(reply) == ITIP_REPLY, "a REPLY made");
  if (reply == NULL)
    return;
  w = ical_write(reply, NULL);
  check(strstr(w, "METHOD:REPLY\r\n") != NULL, "METHOD:REPLY written");
  {
    ical_comp_t *ev = ical_comp_next(reply, "VEVENT", NULL);
    check_str(ical_partstat(ev, "test@example.org"), "ACCEPTED", "the attendee ACCEPTED");
    check(ical_param_get(ical_prop_get(ev, "ATTENDEE"), "RSVP") == NULL, "RSVP gone from the REPLY");
  }
  check(strstr(w, "jo@example.net") == NULL, "only the one answering is in the REPLY");
  check(strstr(w, "ORGANIZER;CN=Sam Taylor:mailto:sam@example.org") != NULL, "the ORGANIZER kept");
  check(strstr(w, "DTSTAMP:20261218T100000Z") != NULL, "DTSTAMP is now");
  check(strstr(w, "COMMENT:See you there") != NULL, "the comment");
  check(strstr(w, "BEGIN:VTIMEZONE") != NULL, "the zone goes with it");
  free(w);
  check(ical_itip_reply(req, "nobody@example.org", "ACCEPTED", NULL, now) == NULL, "no REPLY from someone not invited");

  /* the organiser's copy takes the reply */
  store = ical_comp_copy(req);
  ical_prop_remove(store, "METHOD");
  check(ical_itip_apply(store, reply, NULL) == ITIP_APPLIED, "the REPLY applied");
  check_str(ical_partstat(ical_comp_next(store, "VEVENT", NULL), "test@example.org"), "ACCEPTED",
            "the organiser sees Test accepted");
  check_str(ical_partstat(ical_comp_next(store, "VEVENT", NULL), "jo@example.net"), "NEEDS-ACTION", "Jo unchanged");

  /* one occurrence cancelled: an EXDATE */
  {
    ical_comp_t *c = ical_comp_copy(req), *ev;
    ical_prop_set(c, "METHOD", "CANCEL");
    ev = ical_comp_next(c, "VEVENT", NULL);
    ical_prop_remove(ev, "RRULE");
    ical_prop_t *p = ical_prop_add(ev, "RECURRENCE-ID", "20261229T140000");
    ical_param_set(p, "TZID", "GMT Standard Time");
    ical_prop_set(ev, "SEQUENCE", "1");
    check(ical_itip_apply(store, c, NULL) == ITIP_APPLIED, "a CANCEL of one occurrence applied");
    check_str(occs(store, "20261201T000000Z", "20270101T000000Z", false),
              "20261222T1400Z-20261222T1500Z Project review", "29/12/2026 gone from the organiser's copy");
    ical_free(c);
  }
  /* the whole event cancelled */
  {
    ical_comp_t *c = ical_itip_cancel(req, now);
    check(c != NULL && ical_method(c) == ITIP_CANCEL, "a CANCEL made");
    w = ical_write(c, NULL);
    check(strstr(w, "SEQUENCE:1\r\n") != NULL && strstr(w, "STATUS:CANCELLED\r\n") != NULL, "SEQUENCE up, CANCELLED");
    free(w);
    ical_comp_t *mine = ical_comp_copy(req);
    ical_prop_remove(mine, "METHOD");
    check(ical_itip_apply(mine, c, NULL) == ITIP_APPLIED, "the CANCEL applied");
    check_str(occs(mine, "20261201T000000Z", "20270101T000000Z", false), "", "a cancelled event is not shown");
    ical_free(mine);
    ical_free(c);
  }
  /* a newer REQUEST replaces; an older one is stale */
  {
    ical_comp_t *mine = ical_comp_copy(req), *upd = ical_comp_copy(req);
    ical_prop_remove(mine, "METHOD");
    ical_prop_set(ical_comp_next(upd, "VEVENT", NULL), "SEQUENCE", "2");
    ical_prop_set(ical_comp_next(upd, "VEVENT", NULL), "LOCATION", "Room 5");
    check(ical_itip_apply(mine, upd, &res) == ITIP_NEW && res != NULL && ical_method(res) == ITIP_NONE,
          "a newer REQUEST makes a new copy, without METHOD");
    ical_free(res);
    res = NULL;
    ical_prop_set(ical_comp_next(mine, "VEVENT", NULL), "SEQUENCE", "3");
    check(ical_itip_apply(mine, upd, &res) == ITIP_STALE && res == NULL, "an older REQUEST is stale");
    check(ical_itip_apply(NULL, upd, &res) == ITIP_NEW && res != NULL, "a REQUEST for something new");
    ical_free(res);
    ical_comp_t *other = load(dir, "google.ics");
    check(ical_itip_apply(other, upd, NULL) == ITIP_UNKNOWN, "a REQUEST for another UID is not this one's");
    ical_free(other);
    ical_free(mine);
    ical_free(upd);
  }
  {
    ical_comp_t *ro = ical_itip_request(store, now);
    check(ro != NULL && ical_method(ro) == ITIP_REQUEST, "a REQUEST made from the organiser's copy");
    ical_free(ro);
  }
  ical_free(store);
  ical_free(reply);
  ical_free(req);
}

int main(int argc, char **argv)
{
  const char *dir = argc > 1 ? argv[1] : "test/ics";

  rfc_rules();
  zones();
  format_tests();
  roundtrip(dir, "google.ics", 4);
  roundtrip(dir, "outlook.ics", 1);
  roundtrip(dir, "apple.ics", 3);
  roundtrip(dir, "rfc5545.ics", 2);
  exports(dir);
  itip(dir);
  printf("icaltest: %d passed, %d failed\n", pass, failed);
  return failed != 0;
}
