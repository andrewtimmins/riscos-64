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

/* closedowntest.c: what Wimp_CloseDown takes with a task (c.closedown),
 * 06/12/2026, on this computer.
 *
 * The board's case first: the Task Manager (a module task) closing down
 * !PhoneLink (a pre-emptive program, task 282) must end its program and
 * set no command window for it.  Then: a task closing itself down keeps
 * its program (it exits itself) and gets the window, either way it names
 * itself; a non-task caller ends the program and sets no window; a
 * cooperative task is ended as before, other tasks or not; a program
 * with other tasks, a WaylandServer client's task (Wimp_Extend 65, 8),
 * a caller of the same program, and a module's task (no program) are
 * never ended. */
#include <stdio.h>
#include <string.h>

#include "wimp.h"

static int failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "ok" : "FAILED", what);
  if (!ok)
    failures++;
}

static wimp_task_t task_of(const char *name, int32_t handle, uint64_t program, bool coop)
{
  wimp_task_t t;

  memset(&t, 0, sizeof t);
  snprintf(t.name, sizeof t.name, "%s", name);
  t.handle = handle;
  t.task_id = program;
  t.cooperative = coop;
  return t;
}

/* The list as c.task keeps it: each block's next. */
static wimp_task_t *list_of(wimp_task_t **ts, unsigned n)
{
  for (unsigned i = 0; i < n; i++)
    ts[i]->next = i + 1 < n ? ts[i + 1] : NULL;
  return n != 0 ? ts[0] : NULL;
}

int main(void)
{
  wimp_task_t      switcher = task_of("Task Manager", 0xA00014, 0, false);
  wimp_task_t      filer = task_of("Filer", 0xA0001C, 0, false);
  wimp_task_t      phonelink = task_of("PhoneLink", 0x160002C, 282, false);
  wimp_task_t      edit = task_of("Edit", 0x2000040, 300, true);
  wimp_task_t      wl1 = task_of("foot", 0x2400044, 400, false);
  wimp_task_t      wl2 = task_of("gimp", 0x2600046, 400, false);
  wimp_task_t      demo1 = task_of("SMP demo 1", 0x2800048, 500, false);
  wimp_task_t      demo2 = task_of("SMP demo 2", 0x2A0004A, 500, false);
  wimp_task_t     *all[] = { &switcher, &filer, &phonelink, &edit, &wl1, &wl2, &demo1, &demo2 };
  wimp_task_t     *tasks = list_of(all, sizeof all / sizeof all[0]);
  wimp_closedown_t p;

  /* The board, TryBoot 26958c9d: the Task Manager's Force Quit. */
  p = wimp_closedown_plan(tasks, &phonelink, &switcher);
  check(p.end_program == 282, "Force Quit of !PhoneLink ends its program, 282");
  check(p.cover == 0, "and sets no command window for it");

  /* A task closing itself down: it exits itself, after, with the window
   * for what it prints on the way (postclosedown). */
  p = wimp_closedown_plan(tasks, &phonelink, &phonelink);
  check(p.end_program == 0, "a task closing itself down is not ended");
  check(p.cover == 282, "and gets the command window pending");

  /* Not a task at all (a module's call, by == NULL). */
  p = wimp_closedown_plan(tasks, &phonelink, NULL);
  check(p.end_program == 282, "a closedown by no task ends the program");
  check(p.cover == 0, "and sets no window");

  /* Cooperative, as before. */
  p = wimp_closedown_plan(tasks, &edit, &switcher);
  check(p.end_program == 300 && p.cover == 0, "a cooperative task is ended by another's closedown");
  p = wimp_closedown_plan(tasks, &edit, &edit);
  check(p.end_program == 0 && p.cover == 300, "a cooperative task closing itself down is not");

  /* One program, several tasks: the WaylandServer's Server, a task for
   * each client.  Closing one down ends that client, not the Server. */
  p = wimp_closedown_plan(tasks, &wl1, &switcher);
  check(p.end_program == 0 && p.cover == 0, "a task whose program has others is not ended");
  p = wimp_closedown_plan(tasks, &wl1, &wl2);
  check(p.end_program == 0 && p.cover == 0, "nor by another task of its own program");
  p = wimp_closedown_plan(tasks, &demo1, &switcher);
  check(p.end_program == 0, "nor any program with two tasks");

  /* The Server with its last client: the task stands for the client
   * (Wimp_Extend 65, 8), so the Server goes on. */
  {
    wimp_task_t *two[] = { &switcher, &wl1 };
    wimp_task_t *few = list_of(two, 2);

    wl1.show_uid_set = true;
    p = wimp_closedown_plan(few, &wl1, &switcher);
    check(p.end_program == 0, "the WaylandServer's last client task does not end the Server");
    wl1.show_uid_set = false;
    p = wimp_closedown_plan(few, &wl1, &switcher);
    check(p.end_program == 400, "a lone pre-emptive task of its own program is ended");
    tasks = list_of(all, sizeof all / sizeof all[0]);
  }

  /* A module's task has no program. */
  p = wimp_closedown_plan(tasks, &filer, &switcher);
  check(p.end_program == 0 && p.cover == 0, "a module's task: nothing to end, no window");
  p = wimp_closedown_plan(tasks, &filer, &filer);
  check(p.end_program == 0 && p.cover == 0, "nor when it closes itself down");

  /* Nothing to close. */
  p = wimp_closedown_plan(tasks, NULL, &switcher);
  check(p.end_program == 0 && p.cover == 0, "no task: nothing");

  printf("closedowntest: %d failed\n", failures);
  return failures != 0;
}
