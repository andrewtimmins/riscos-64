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

/* notify-send: libnotify's command, on the Notify module's SWIs
 * (Desktop.Notify h.notify), with its options:
 *
 *   notify-send [-u low|normal|critical] [-t ms] [-a app] [-i icon]
 *               [-c category] [-h hint] [-r id] [-p] [-e]
 *               [-A [name=]label]... [-w] <summary> [<body>]
 *
 * -A and -w wait until the notification is acted on or closed; with -A
 * the chosen action's name is printed.  -p prints the id. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kernel.h"
#include "swis.h"

#define Notify_Send  0x82800
#define Notify_State 0x82809
#define NF_REPLACE   4L
#define NF_TRANSIENT 8L

static void usage(void)
{
  fprintf(stderr, "Usage: notify-send [-u low|normal|critical] [-t ms] [-a app] [-i icon] [-r id] [-p] [-e]\n"
                  "                   [-A [name=]label]... [-w] <summary> [<body>]\n");
  exit(1);
}

int main(int argc, char *argv[])
{
  long        urgency = 1, timeout = -1, replace = 0, id = 0;
  const char *app = "notify-send", *icon = NULL, *summary = NULL, *body = "";
  char        actions[512];
  size_t      an = 0;
  int         print_id = 0, wait = 0, transient = 0;
  _kernel_oserror *e;

  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    const char *v = i + 1 < argc ? argv[i + 1] : NULL;

    if (strcmp(a, "-u") == 0 || strcmp(a, "--urgency") == 0) {
      if (v == NULL) usage();
      urgency = strcmp(v, "low") == 0 ? 0 : strcmp(v, "critical") == 0 ? 2 : 1;
      i++;
    } else if (strcmp(a, "-t") == 0 || strcmp(a, "--expire-time") == 0) {
      if (v == NULL) usage();
      timeout = atol(v) <= 0 ? (atol(v) == 0 ? 0 : -1) : (atol(v) + 9) / 10;
      i++;
    } else if (strcmp(a, "-a") == 0 || strcmp(a, "--app-name") == 0) {
      if (v == NULL) usage();
      app = v;
      i++;
    } else if (strcmp(a, "-i") == 0 || strcmp(a, "--icon") == 0) {
      if (v == NULL) usage();
      icon = v;
      i++;
    } else if (strcmp(a, "-c") == 0 || strcmp(a, "--category") == 0 || strcmp(a, "-h") == 0 ||
               strcmp(a, "--hint") == 0) {
      i++;                                 /* taken, not used */
    } else if (strcmp(a, "-r") == 0 || strcmp(a, "--replace-id") == 0) {
      if (v == NULL) usage();
      replace = atol(v);
      i++;
    } else if (strcmp(a, "-p") == 0 || strcmp(a, "--print-id") == 0) {
      print_id = 1;
    } else if (strcmp(a, "-e") == 0 || strcmp(a, "--transient") == 0) {
      transient = 1;
    } else if (strcmp(a, "-w") == 0 || strcmp(a, "--wait") == 0) {
      wait = 1;
    } else if (strcmp(a, "-A") == 0 || strcmp(a, "--action") == 0) {
      const char *eq;
      char        name[24];
      if (v == NULL) usage();
      eq = strchr(v, '=');
      if (eq != NULL)
        snprintf(name, sizeof name, "%.*s", (int)(eq - v), v);
      else
        snprintf(name, sizeof name, "%d", (int)(an / 48));
      an += (size_t)snprintf(actions + an, sizeof actions - an - 2, "%s", name) + 1;
      an += (size_t)snprintf(actions + an, sizeof actions - an - 2, "%s", eq != NULL ? eq + 1 : v) + 1;
      wait = 1;
      i++;
    } else if (a[0] == '-' && a[1] != 0) {
      usage();
    } else if (summary == NULL) {
      summary = a;
    } else {
      body = a;
    }
  }
  if (summary == NULL)
    usage();
  actions[an] = 0;
  e = _swix(Notify_Send, _INR(0, 7) | _OUT(0), urgency | (replace ? NF_REPLACE : 0) | (transient ? NF_TRANSIENT : 0),
            app, summary, body, icon, timeout, an ? actions : NULL, replace, &id);
  if (e != NULL) {
    fprintf(stderr, "notify-send: %s\n", e->errmess);
    return 1;
  }
  if (print_id)
    printf("%ld\n", id);
  while (wait && id != 0) {
    char   chosen[32] = "";
    long   state = 0;
    struct timespec t = { 0, 200000000 };

    if (_swix(Notify_State, _INR(0, 2) | _OUT(0), id, chosen, (long)sizeof chosen, &state) != NULL || state == 1)
      break;
    if (state == 2) {
      if (an && strcmp(chosen, "default") != 0)
        printf("%s\n", chosen);
      break;
    }
    nanosleep(&t, NULL);
  }
  return 0;
}
