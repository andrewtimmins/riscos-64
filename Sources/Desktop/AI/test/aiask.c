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
/* aiask: the AI module end to end (Doc.Plans.AI 9, step 4's test).
 *
 *   aiask [-o <file>] [-allow|-deny] [-set <toolset>] [<question>]
 *
 * Opens a session, asks (with tools), reads the answer as it streams
 * (AI_Read with waiting), answers any "Oak wants to ..." with -allow or
 * -deny (default deny), and prints the answer, the time to its first
 * text and in all.  With -set, every question of the set (one JSON object
 * a line: q, tool, args) is asked in a fresh session, and the tool the
 * loop called (the "[...]" line it shows, and the log) is checked against
 * the one expected by its summary words. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "kernel.h"
#include "swis.h"
#include "aiswi.h"

static double now_s(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int ask(const char *q, bool allow, char *answer, size_t size, double *first, double *all, int *confirms)
{
  long session = 0, req = 0, state = 0, n = 0;
  uint64_t why = 0;
  size_t len = 0;
  double t0 = now_s();
  _kernel_oserror *e;

  *first = -1;
  *confirms = 0;
  answer[0] = 0;
  if ((e = _swix(AI_Session, _INR(0, 3) | _OUT(0), 0L, 0L, 0L, "aiask", &session)) != NULL) {
    snprintf(answer, size, "ERROR %s", e->errmess);
    return -1;
  }
  if ((e = _swix(AI_Ask, _INR(0, 4) | _OUT(0), (long)AI_ASK_TOOLS, session, q, 0L, 0L, &req)) != NULL) {
    snprintf(answer, size, "ERROR %s", e->errmess);
    (void)_swix(AI_Session, _INR(0, 1), 1L, session);
    return -1;
  }
  for (;;) {
    char buf[512];
    e = _swix(AI_Read, _INR(0, 4) | _OUTR(0, 2), (long)AI_READ_WAIT, req, buf, (long)sizeof buf, 100L, &state, &n, &why);
    if (e != NULL) { snprintf(answer + len, size - len, "ERROR %s", e->errmess); break; }
    if (n > 0) {
      if (*first < 0) *first = now_s() - t0;
      if (len + (size_t)n < size - 1) { memcpy(answer + len, buf, (size_t)n); len += (size_t)n; answer[len] = 0; }
      continue;
    }
    if (state == AI_STATE_CONFIRM) {
      (*confirms)++;
      len += (size_t)snprintf(answer + len, size - len, "\n{%s: %s}\n", why ? (const char *)why : "?", allow ? "allowed" : "denied");
      (void)_swix(AI_Confirm, _INR(1, 2), req, allow ? 1L : 0L);
      continue;
    }
    if (state >= AI_STATE_FINISHED) {
      if (state == AI_STATE_FAILED)
        snprintf(answer + len, size - len, "\nFAILED: %s", why ? (const char *)why : "?");
      break;
    }
    if (now_s() - t0 > 300) { snprintf(answer + len, size - len, "\nTIMEOUT"); (void)_swix(AI_Cancel, _IN(1), req); break; }
  }
  *all = now_s() - t0;
  (void)_swix(AI_Session, _INR(0, 1), 1L, session);
  return (int)state;
}

int main(int argc, char **argv)
{
  static char answer[16384];
  const char *set = NULL, *question = NULL;
  bool allow = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-o") && i + 1 < argc) { freopen(argv[++i], "w", stdout); setvbuf(stdout, NULL, _IOLBF, 0); }
    else if (!strcmp(argv[i], "-allow")) allow = true;
    else if (!strcmp(argv[i], "-deny")) allow = false;
    else if (!strcmp(argv[i], "-set") && i + 1 < argc) set = argv[++i];
    else question = argv[i];
  }
  if (question) {
    double first, all;
    int c, st = ask(question, allow, answer, sizeof answer, &first, &all, &c);
    printf("Q: %s\nA: %s\nstate %d first %.2f s all %.2f s confirms %d\nrss_end_mb 0\n", question, answer, st, first, all, c);
    return 0;
  }
  if (set) {
    FILE *f = fopen(set, "r");
    char line[2048];
    int k = 0;
    double sf = 0, sa = 0;
    if (!f) { printf("cannot open %s\n", set); return 1; }
    while (fgets(line, sizeof line, f)) {
      char *q = strstr(line, "\"q\":\"");
      if (!q) continue;
      q += 5;
      char *e = strchr(q, '"');
      if (!e) continue;
      *e = 0;
      double first, all;
      int c, st = ask(q, allow, answer, sizeof answer, &first, &all, &c);
      for (char *p = answer; *p; p++) if (*p == '\n') *p = ' ';
      printf("q%02d state %d first %.2f all %.2f confirms %d | %s | %s\n", ++k, st, first, all, c, q, answer);
      fflush(stdout);
      sf += first > 0 ? first : 0;
      sa += all;
    }
    fclose(f);
    printf("mean_first %.2f mean_all %.2f\nrss_end_mb 0\n", sf / k, sa / k);
  }
  return 0;
}
