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
/* alarmtest: !Alarm's c.records on the host.
 *
 *   alarmtest <5.30 Alarms file> [<empty 5.30 Alarms file>]
 *
 * The file test reads files 32-bit RISC OS's !Alarm wrote (Apps.Alarm
 * Test.Alarms, 903 records, and the empty one on the 5.30 disc) and writes
 * them back: the bytes must be the same.  The recurrence tests step alarms
 * as bas.Alarms does.  The calendar is the Territory Manager's ordinal
 * rules (TerritoryManager c.Time time_ordinals_40b: a month of 0 to 12 and
 * a day to 31 are taken, and counted on from the year's start), so the
 * BASIC's edge cases come out as they do on the machine.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "alarm.h"

static const int monthlen[13] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
#define LEAP_UPTO(y) ((y) / 4 - (y) / 100 + (y) / 400)

static long days_of(int day, int month, int year)   /* time_ordinals_40b's day count */
{
  long d = (long)(year - 1900) * 365;
  int  y = year;

  if (month <= 2) y--;
  d += LEAP_UPTO(y) - LEAP_UPTO(1899);
  for (int m = month - 1; m > 0; m--) d += monthlen[m];
  return d + day - 1;
}

static int isleap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static void from_days(long d, int *day, int *month, int *year)
{
  int y = 1900;

  for (;;) {
    int n = 365 + isleap(y);
    if (d < n) break;
    d -= n;
    y++;
  }
  for (int m = 1; m <= 12; m++) {
    int n = monthlen[m] + (m == 2 && isleap(y));
    if (d < n) { *day = (int)d + 1; *month = m; *year = y; return; }
    d -= n;
  }
}

int cal_months_in_year(int year) { (void)year; return 12; }

int cal_days_in_month(int month, int year)
{
  int d = 1, m = 1, y = 1900;

  if (year < 1901) year = 1901;
  if (year > 2247) year = 2247;
  from_days(days_of(1, month, year), &d, &m, &y);
  return monthlen[m] + (m == 2 && isleap(y));
}

int cal_weekday(int hours, int minutes, int date, int month, int year)
{
  (void)hours; (void)minutes;
  return (int)((days_of(date, month, year) + 1) % 7) + 1;   /* 1 Jan 1900 was a Monday */
}

static uint8_t *load(const char *f, size_t *n)
{
  FILE *fp = fopen(f, "rb");
  uint8_t *b;

  assert(fp != NULL);
  fseek(fp, 0, SEEK_END);
  *n = (size_t)ftell(fp);
  fseek(fp, 0, SEEK_SET);
  b = malloc(*n);
  assert(fread(b, 1, *n, fp) == *n);
  fclose(fp);
  return b;
}

static alarm_t *Head;
static int Count;
static void add(alarm_t *a, void *ctx)
{
  (void)ctx;
  /* PROCload_alarms_into_memory: application alarm duplicates are dropped */
  if (a->applalarm)
    for (alarm_t *p = Head; p; p = p->next)
      if (alarm_duplicate(a, p)) { free(a); return; }
  list_insert(&Head, a);
  Count++;
}

static void free_all(void)
{
  while (Head) { alarm_t *n = Head->next; free(Head); Head = n; }
  Count = 0;
}

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void roundtrip(const char *f, int expect)
{
  size_t n, m;
  uint8_t *d = load(f, &n), *o;

  CHECK(alarmfile_read(d, n, add, NULL) == 1, "%s: not read", f);
  CHECK(Count == expect, "%s: %d alarms, expected %d", f, Count, expect);
  m = alarmfile_size(Head, false);
  o = calloc(1, m);
  alarmfile_write(Head, false, o);
  CHECK(m == n && memcmp(o, d, n) == 0, "%s: written file differs (%zu vs %zu bytes)", f, m, n);
  printf("file %s: %d alarms, %zu bytes, written back %s\n", f, Count, n,
         m == n && memcmp(o, d, n) == 0 ? "identical" : "DIFFERENT");
  free(o);
  free(d);
}

static alarm_t mk(int y, int mo, int d, int h, int mi)
{
  alarm_t a;

  memset(&a, 0, sizeof a);
  a.year = y; a.month = mo; a.date = d; a.hours = h; a.minutes = mi;
  return a;
}

#define SAME(a, y, mo, d, h, mi) CHECK((a).year == (y) && (a).month == (mo) && (a).date == (d) && \
  (a).hours == (h) && (a).minutes == (mi), "got %d-%02d-%02d %02d:%02d, expected %d-%02d-%02d %02d:%02d", \
  (a).year, (a).month, (a).date, (a).hours, (a).minutes, (y), (mo), (d), (h), (mi))

int main(int argc, char **argv)
{
  bool err;
  alarm_t a, now;

  Weekwork = 0x3E;                          /* Monday to Friday, the UK territory's */

  if (argc > 1) { roundtrip(argv[1], 903); free_all(); }
  if (argc > 2) { roundtrip(argv[2], 0); free_all(); }

  /* a file of every kind written and read back */
  {
    alarm_t *x[4];
    uint8_t *o;
    size_t m;
    for (int i = 0; i < 4; i++) { x[i] = calloc(1, sizeof(alarm_t)); *x[i] = mk(2026, 12, 17 + i, 9, 30); }
    strcpy(x[0]->line1, "Dentist"); strcpy(x[0]->line2, "Bring forms"); x[0]->urgent = 1;
    x[1]->repeating = 1; x[1]->repeat_rate = RATE_WEEKS; x[1]->repeat_mult = 2; x[1]->fvdywk = 1;
    strcpy(x[1]->line1, "Bins");
    x[2]->taskalarm = 1; strcpy(x[2]->line1, "ADFS::4.$.Apps.!Edit");
    x[3]->applalarm = 1; strcpy(x[3]->line1, "Oak"); strcpy(x[3]->line2, "Call home");
    for (int i = 3; i >= 0; i--) list_insert(&Head, x[i]);
    m = alarmfile_size(Head, false);
    o = calloc(1, m);
    alarmfile_write(Head, false, o);
    free_all();
    CHECK(alarmfile_read(o, m, add, NULL) == 1 && Count == 4, "kinds: %d", Count);
    CHECK(Head && strcmp(Head->line1, "Dentist") == 0 && strcmp(Head->line2, "Bring forms") == 0 && Head->urgent, "kinds 0");
    CHECK(Head->next->repeating == 1 && Head->next->repeat_rate == RATE_WEEKS && Head->next->repeat_mult == 2 && Head->next->fvdywk, "kinds 1");
    CHECK(Head->next->next->taskalarm && Head->next->next->next->applalarm, "kinds 2,3");
    /* a duplicate application alarm loaded again is dropped */
    CHECK(alarmfile_read(o, m, add, NULL) == 1 && Count == 7, "duplicate app alarm kept: %d", Count);
    free(o);
    free_all();
    CHECK(alarmfile_read((const uint8_t *)"ALRX", 4, add, NULL) == 0, "not an alarm file");
  }

  /* validation (PROCvalidate_ordinals) */
  a = mk(2026, 12, 31, 23, 60); err = false; validate_alarm_rec(&a, &err); SAME(a, 2027, 1, 1, 0, 0);
  a = mk(2028, 2, 30, 10, 0); err = false; validate_alarm_rec(&a, &err); SAME(a, 2028, 3, 1, 10, 0);
  a = mk(2247, 12, 31, 23, 60); err = false; validate_alarm_rec(&a, &err); CHECK(err, "beyond 2247 not an error");

  /* normal repeats (PROCincrement_alarm) */
  a = mk(2026, 1, 31, 9, 0); err = false; increment_alarm(&a, RATE_MONTHS, 1, &err); SAME(a, 2026, 3, 3, 9, 0);
  a = mk(2026, 12, 17, 9, 0); err = false; increment_alarm(&a, RATE_DAYS, 1, &err); SAME(a, 2026, 12, 18, 9, 0);
  a = mk(2026, 12, 17, 9, 0); err = false; increment_alarm(&a, RATE_WEEKS, 3, &err); SAME(a, 2027, 1, 7, 9, 0);
  a = mk(2028, 2, 29, 9, 0); err = false; increment_alarm(&a, RATE_YEARS, 1, &err); SAME(a, 2029, 3, 1, 9, 0);
  a = mk(2026, 12, 17, 23, 50); err = false; increment_alarm(&a, RATE_MINUTES, 15, &err); SAME(a, 2026, 12, 18, 0, 5);
  /* working week: Friday 18/12/2026 + 1 day is Monday 21/12 */
  a = mk(2026, 12, 18, 9, 0); a.fvdywk = 1; err = false; increment_alarm(&a, RATE_DAYS, 1, &err); SAME(a, 2026, 12, 21, 9, 0);
  a = mk(2026, 12, 18, 9, 0); a.fvdywk = 1; err = false; increment_alarm(&a, RATE_HOURS, 24, &err); SAME(a, 2026, 12, 21, 9, 0);
  /* a weekly alarm landing on a Saturday moves on to Monday */
  a = mk(2026, 12, 12, 9, 0); a.fvdywk = 1; err = false; increment_alarm(&a, RATE_WEEKS, 1, &err); SAME(a, 2026, 12, 21, 9, 0);

  /* special repeats (PROCincrement_special_alarm): day 1 Sunday .. 7 */
  /* first Monday (day 2, offset 0) after 17/12/2026 is 4/1/2027 */
  a = mk(2026, 12, 17, 9, 0); a.repeating = 2; err = false; increment_special_alarm(&a, (0 << 3) | 2, 1, &err); SAME(a, 2027, 1, 4, 9, 0);
  /* last Thursday (5, offset 3) of December 2026: the 31st */
  a = mk(2026, 12, 1, 9, 0); err = false; increment_special_alarm(&a, (3 << 3) | 5, 1, &err); SAME(a, 2026, 12, 31, 9, 0);
  /* second Tuesday (3, offset 1) every 3 months from 9/12/2026 (the second Tuesday): March 2027, the 9th */
  a = mk(2026, 12, 8, 9, 0); err = false; increment_special_alarm(&a, (1 << 3) | 3, 3, &err); SAME(a, 2027, 3, 9, 9, 0);
  /* fourth Friday (6, offset 6) of January 2027: the 22nd */
  a = mk(2027, 1, 1, 9, 0); err = false; increment_special_alarm(&a, (6 << 3) | 6, 1, &err); SAME(a, 2027, 1, 22, 9, 0);
  /* penultimate Sunday (1, offset 4) of February 2027: the 21st */
  a = mk(2027, 2, 1, 9, 0); err = false; increment_special_alarm(&a, (4 << 3) | 1, 1, &err); SAME(a, 2027, 2, 21, 9, 0);

  /* the special offset order (PROCchange_special_offset): first second third fourth last penultimate third-to-last */
  CHECK(next_special_offset(2, 1) == 6 && next_special_offset(6, 1) == 3 && next_special_offset(5, 1) == 5 &&
        next_special_offset(3, -1) == 6 && next_special_offset(0, -1) == 0, "offset table");

  /* PROCsave_repeating_alarm: a daily alarm a week late lands tomorrow */
  a = mk(2026, 12, 10, 8, 0); a.repeating = 1; now = mk(2026, 12, 17, 12, 0); err = false;
  advance_alarm(&a, RATE_DAYS, 1, &now, &err, NULL, NULL); SAME(a, 2026, 12, 18, 8, 0);
  /* defer by 10 minutes (PROCdefer: R% 1, from now) */
  a = mk(2026, 12, 17, 12, 0); now = a; err = false; advance_alarm(&a, RATE_MINUTES, 10, &now, &err, NULL, NULL); SAME(a, 2026, 12, 17, 12, 10);

  /* ordering (PROCsave_alarm) */
  {
    alarm_t *p[3];
    for (int i = 0; i < 3; i++) p[i] = calloc(1, sizeof(alarm_t));
    *p[0] = mk(2027, 1, 1, 0, 0); *p[1] = mk(2026, 1, 1, 0, 0); *p[2] = mk(2026, 6, 1, 0, 0);
    for (int i = 0; i < 3; i++) list_insert(&Head, p[i]);
    CHECK(Head == p[1] && Head->next == p[2] && Head->next->next == p[0] && p[0]->prev == p[2], "order");
    list_unlink(&Head, p[2]);
    CHECK(Head == p[1] && p[1]->next == p[0] && p[0]->prev == p[1], "unlink");
    free(p[2]);
    free_all();
  }

  printf("%s: %d failure(s)\n", fails ? "FAILED" : "passed", fails);
  return fails != 0;
}
