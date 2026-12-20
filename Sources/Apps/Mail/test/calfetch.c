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

/* calfetch: c.caldav over c.calnet on RiscOS-64, from the command line:
 * the calendars found and a month's events printed.
 *
 *   calfetch <url> <user> <password> <YYYY-MM>
 *   e.g. calfetch http://10.0.2.2:18443/ andy secret 2026-12   (QEMU, test.mockcaldav on the host) */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "caldav.h"
#include "calnet.h"
#include "ical.h"

static int run(caldav_t *c)
{
  int r;
  while ((r = caldav_step(c)) == CALDAV_BUSY)
    ;
  return r;
}

int main(int argc, char **argv)
{
  caldav_account_t a;
  calnet_t         net;
  caldav_t        *c;
  unsigned         n;
  int              y, m;

  if (argc < 5 || sscanf(argv[4], "%d-%d", &y, &m) != 2 || m < 1 || m > 12) {
    fprintf(stderr, "Syntax: calfetch <url> <user> <password> <YYYY-MM>\n");
    return 1;
  }
  memset(&a, 0, sizeof a);
  snprintf(a.url, sizeof a.url, "%s", argv[1]);
  snprintf(a.user, sizeof a.user, "%s", argv[2]);
  snprintf(a.password, sizeof a.password, "%s", argv[3]);
  calnet_init(&net);
  if ((c = caldav_new(&calnet, &net, &a)) == NULL)
    return 1;
  caldav_discover(c);
  if (run(c) != CALDAV_DONE) {
    printf("calfetch: %s\n", caldav_status(c));
    return 1;
  }
  const caldav_calendar_t *cals = caldav_calendars(c, &n);
  unsigned                 ncal = n;
  caldav_calendar_t       *list = malloc(ncal * sizeof *list);
  memcpy(list, cals, ncal * sizeof *list);
  int64_t from = ical_civil(y, m, 1, 0, 0, 0), to = ical_civil(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1, 0, 0, 0);
  const ical_zone_t *london = ical_zone_find(NULL, "Europe/London");
  for (unsigned k = 0; k < ncal; k++) {
    printf("%s (%s)%s\n", list[k].name, list[k].colour, list[k].read_only ? " read only" : "");
    caldav_query(c, list[k].href, from, to);
    if (run(c) != CALDAV_DONE) {
      printf("  %s\n", caldav_status(c));
      continue;
    }
    const caldav_object_t *o = caldav_objects(c, &n);
    for (unsigned i = 0; i < n; i++) {
      ical_comp_t *cal = ical_parse(o[i].data, strlen(o[i].data), NULL, 0);
      ical_occ_t  *oc;
      int          e = cal != NULL ? ical_expand(cal, from, to, london, false, &oc) : -1;
      for (int j = 0; j < e; j++) {
        int   yy, mo, d, h, mi;
        char *s = ical_text_get(oc[j].event, "SUMMARY");
        ical_civil_from(ical_zone_to_local(london, oc[j].start), &yy, &mo, &d, &h, &mi, NULL);
        printf("  %02d/%02d/%04d %02d:%02d  %s\n", d, mo, yy, h, mi, s ? s : "");
        free(s);
      }
      if (e >= 0)
        free(oc);
      ical_free(cal);
    }
  }
  free(list);
  caldav_free(c);
  return 0;
}
