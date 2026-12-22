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

/* caldavtest: c.caldav and c.ical on this computer against
 * test.mockcaldav (gmake caltest).  The transport is a POSIX socket's,
 * here only: on RiscOS-64 it is c.calnet's.
 *
 *   caldavtest <port> */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "caldav.h"
#include "ical.h"

static int  pass, failed;
static int  fd = -1;
static char err[200];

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

static int n_open(void *ctx, const char *host, unsigned port, bool tls)
{
  struct addrinfo hints = { 0 }, *ai;
  char            ps[8];
  (void)ctx;
  if (tls) {
    snprintf(err, sizeof err, "no TLS in the host test");
    return -1;
  }
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_family = AF_INET;
  snprintf(ps, sizeof ps, "%u", port);
  if (getaddrinfo(host, ps, &hints, &ai) != 0) {
    snprintf(err, sizeof err, "%s not found", host);
    return -1;
  }
  fd = socket(AF_INET, SOCK_STREAM, 0);
  if (connect(fd, ai->ai_addr, ai->ai_addrlen) != 0) {
    snprintf(err, sizeof err, "connect: %s", strerror(errno));
    freeaddrinfo(ai);
    close(fd);
    fd = -1;
    return -1;
  }
  freeaddrinfo(ai);
  return 1;
}

static long n_send(void *ctx, const char *p, size_t n)
{
  (void)ctx;
  size_t k = 0;
  while (k < n) {
    ssize_t r = send(fd, p + k, n - k, MSG_NOSIGNAL);
    if (r <= 0)
      return -1;
    k += (size_t)r;
  }
  return (long)n;
}

static long n_recv(void *ctx, char *p, size_t n)
{
  struct pollfd pf = { fd, POLLIN, 0 };
  (void)ctx;
  if (poll(&pf, 1, 10) <= 0)
    return 0;
  ssize_t r = recv(fd, p, n, 0);
  return r > 0 ? (long)r : -1;
}

static void n_close(void *ctx)
{
  (void)ctx;
  if (fd >= 0)
    close(fd);
  fd = -1;
}

static const char *n_error(void *ctx)
{
  (void)ctx;
  return err;
}

static unsigned long n_now(void *ctx)
{
  struct timespec t;
  (void)ctx;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (unsigned long)t.tv_sec * 100 + (unsigned long)t.tv_nsec / 10000000;
}

static const caldav_net_t NET = { n_open, n_send, n_recv, n_close, n_error, n_now };

static int run(caldav_t *c)
{
  int r;
  while ((r = caldav_step(c)) == CALDAV_BUSY)
    ;
  return r;
}

int main(int argc, char **argv)
{
  caldav_account_t a = { "", "andy", "secret" };
  caldav_t        *c;
  unsigned         n;
  char             personal[300] = "", work[300] = "", token[300], newhref[400], etag[128];

  snprintf(a.url, sizeof a.url, "http://127.0.0.1:%s/", argc > 1 ? argv[1] : "8443");
  c = caldav_new(&NET, NULL, &a);

  caldav_discover(c);
  check(run(c) == CALDAV_DONE, "discover: %s", caldav_status(c));
  const caldav_calendar_t *cals = caldav_calendars(c, &n);
  check(n == 3, "three calendars, got %u", n);
  for (unsigned i = 0; i < n; i++) {
    printf("  calendar %s  \"%s\"  %s%s\n", cals[i].href, cals[i].name, cals[i].colour, cals[i].read_only ? "  read only" : "");
    if (strcmp(cals[i].name, "Personal") == 0) {
      snprintf(personal, sizeof personal, "%s", cals[i].href);
      check(strcmp(cals[i].colour, "#1F5FC4") == 0, "the colour without its alpha");
      check(!cals[i].read_only, "Personal is writable");
    }
    if (strcmp(cals[i].name, "Work") == 0)
      snprintf(work, sizeof work, "%s", cals[i].href);
    if (strcmp(cals[i].name, "UK bank holidays") == 0)
      check(cals[i].read_only, "the holidays are read only");
  }
  check(strstr(caldav_home(c), "/dav/calendars/andy/") != NULL, "the home found: %s", caldav_home(c));

  /* December 2026, both calendars, expanded */
  {
    int64_t from = ical_civil(2026, 12, 1, 0, 0, 0), to = ical_civil(2027, 1, 1, 0, 0, 0);
    int     total = 0;
    const char *which[2] = { personal, work };
    for (int k = 0; k < 2; k++) {
      caldav_query(c, which[k], from, to);
      check(run(c) == CALDAV_DONE, "query: %s", caldav_status(c));
      const caldav_object_t *o = caldav_objects(c, &n);
      check(n == 1, "one object in %s, got %u", which[k], n);
      for (unsigned i = 0; i < n; i++) {
        ical_comp_t *cal = ical_parse(o[i].data, strlen(o[i].data), NULL, 0);
        ical_occ_t  *oc;
        int          m = cal ? ical_expand(cal, from, to, ical_zone_find(NULL, "Europe/London"), false, &oc) : -1;
        for (int j = 0; j < m; j++) {
          int   y, mo, d, h, mi;
          char *s = ical_text_get(oc[j].event, "SUMMARY");
          ical_civil_from(oc[j].start, &y, &mo, &d, &h, &mi, NULL);
          printf("  %02d/%02d/%04d %02d:%02d  %s\n", d, mo, y, h, mi, s);
          free(s);
        }
        total += m;
        if (m >= 0)
          free(oc);
        ical_free(cal);
      }
    }
    check(total == 8, "eight events in December 2026 (6 personal, 2 work), got %d", total);
  }

  /* sync: everything, then a new event, then it deleted */
  caldav_sync(c, personal, "");
  check(run(c) == CALDAV_DONE, "first sync: %s", caldav_status(c));
  caldav_objects(c, &n);
  check(n == 1, "first sync: one object, got %u", n);
  snprintf(token, sizeof token, "%s", caldav_sync_token(c));
  check(token[0] != '\0', "a sync token");

  snprintf(newhref, sizeof newhref, "%snew-1.ics", personal);
  {
    const char *ics = "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//test//EN\r\nBEGIN:VEVENT\r\nUID:new-1\r\n"
                      "DTSTAMP:20261218T100000Z\r\nDTSTART:20261223T100000Z\r\nDTEND:20261223T110000Z\r\n"
                      "SUMMARY:Pi 5 port review\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
    caldav_put(c, newhref, ics, strlen(ics), NULL);
    check(run(c) == CALDAV_DONE && caldav_http_status(c) == 201, "PUT a new event: %s (%d)", caldav_status(c),
          caldav_http_status(c));
    snprintf(etag, sizeof etag, "%s", caldav_etag(c));
    check(etag[0] != '\0', "its ETag");
    caldav_put(c, newhref, ics, strlen(ics), NULL);
    check(run(c) == CALDAV_FAILED, "a second new PUT of the same href is refused (If-None-Match)");
    caldav_put(c, newhref, ics, strlen(ics), "\"wrong\"");
    check(run(c) == CALDAV_FAILED && caldav_http_status(c) == 412, "a PUT with an old ETag is refused (412)");
  }
  caldav_sync(c, personal, token);
  check(run(c) == CALDAV_DONE, "second sync: %s", caldav_status(c));
  {
    const caldav_object_t *o = caldav_objects(c, &n);
    check(n == 1 && o[0].data != NULL && strstr(o[0].data, "Pi 5 port review") != NULL, "the new event comes by sync");
  }
  snprintf(token, sizeof token, "%s", caldav_sync_token(c));
  caldav_get(c, newhref);
  check(run(c) == CALDAV_DONE, "GET: %s", caldav_status(c));
  caldav_delete(c, newhref, etag);
  check(run(c) == CALDAV_DONE, "DELETE: %s", caldav_status(c));
  caldav_sync(c, personal, token);
  check(run(c) == CALDAV_DONE, "third sync: %s", caldav_status(c));
  {
    const caldav_object_t *o = caldav_objects(c, &n);
    check(n == 1 && o[0].data == NULL, "the deleted event comes by sync as gone");
  }
  caldav_sync(c, personal, "http://mock/t999999");
  check(run(c) == CALDAV_DONE && caldav_sync_was_reset(c), "an unknown token starts again: %s", caldav_status(c));

  /* a wrong password */
  {
    caldav_account_t bad = a;
    snprintf(bad.password, sizeof bad.password, "nope");
    caldav_t *b = caldav_new(&NET, NULL, &bad);
    caldav_discover(b);
    check(run(b) == CALDAV_FAILED && strstr(caldav_status(b), "password") != NULL, "a wrong password: %s",
          caldav_status(b));
    caldav_free(b);
  }
  caldav_free(c);
  printf("caldavtest: %d passed, %d failed\n", pass, failed);
  return failed != 0;
}
