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

/* The host test of c.sleep: the lid's debounce, what closing and opening
 * it asks for, *LidSwitch and the test timer (Doc.Plans.Sleep). */

#include <stdio.h>

#include "sleep.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* n ticks of one reading; the last thing asked for, or SL_NONE. */
static sleep_do_t ticks(sleep_state_t *s, int lid, unsigned n)
{
  sleep_do_t last = SL_NONE, d;
  for (unsigned i = 0; i < n; i++)
    if ((d = sleep_tick(s, lid)) != SL_NONE)
      last = d;
  return last;
}

int main(void)
{
  sleep_state_t s;

  sleep_init(&s);
  check(sleep_lid(&s) == -1, "the lid is not known before a reading");
  check(ticks(&s, 0, 10) == SL_NONE, "started with the lid shut: no sleep");
  check(sleep_lid(&s) == 0, "but it is taken as shut");
  check(ticks(&s, 1, 10) == SL_NONE, "opening, awake: nothing to wake");

  sleep_init(&s);
  check(ticks(&s, 1, 1) == SL_NONE, "first reading open");
  check(ticks(&s, 0, SLEEP_DEBOUNCE - 1) == SL_NONE, "a shut lid not yet held long enough");
  check(ticks(&s, 1, 1) == SL_NONE && sleep_lid(&s) == 1, "a bounce back to open is ignored");
  check(ticks(&s, 0, SLEEP_DEBOUNCE - 1) == SL_NONE, "the count starts again");
  check(sleep_tick(&s, 0) == SL_SLEEP, "held: closing asks for sleep");
  s.level = SLEEP_FROZEN;
  check(ticks(&s, 0, 20) == SL_NONE, "held shut: asked once");
  check(ticks(&s, -1, 20) == SL_NONE && sleep_lid(&s) == 0, "no reading changes nothing");
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_WAKE, "opening wakes");
  s.level = SLEEP_AWAKE;

  s.action = LID_BLANK;
  check(ticks(&s, 0, SLEEP_DEBOUNCE) == SL_BLANK, "LidAction Blank: the screen only");
  s.level = SLEEP_BLANK;
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_WAKE, "and opening undoes it");
  s.level = SLEEP_AWAKE;
  s.action = LID_NOTHING;
  check(ticks(&s, 0, SLEEP_DEBOUNCE) == SL_NONE, "LidAction Nothing: nothing");
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_NONE, "nor on opening");

  s.action = LID_SLEEP;
  s.level = SLEEP_FROZEN;               /* asleep by *Sleep, lid open */
  check(ticks(&s, 0, SLEEP_DEBOUNCE) == SL_SLEEP, "shut while asleep: asked again (the lid's kind)");
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_WAKE, "opened: woken");
  s.level = SLEEP_AWAKE;

  s.override = 0;
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_SLEEP, "*LidSwitch Closed beats the switch");
  s.level = SLEEP_FROZEN;
  s.override = 1;
  check(ticks(&s, 0, SLEEP_DEBOUNCE) == SL_WAKE, "*LidSwitch Open wakes, by the same path");
  s.override = -1;
  s.level = SLEEP_AWAKE;
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_NONE, "*LidSwitch Real: the switch again (open)");

  s.wake_ticks = 50;
  s.level = SLEEP_FROZEN;
  check(ticks(&s, 1, 49) == SL_NONE, "the timer not yet");
  check(sleep_tick(&s, 1) == SL_WAKE, "the timer wakes it");
  s.level = SLEEP_AWAKE;
  s.wake_ticks = 5;
  check(ticks(&s, 1, 10) == SL_NONE, "the timer while awake asks nothing");

  /* *LidHibernate: closed for its time, hibernate, once. */
  sleep_init(&s);
  (void)sleep_tick(&s, 1);
  s.hibernate_ticks = 50;
  check(ticks(&s, 0, SLEEP_DEBOUNCE) == SL_SLEEP, "closing still sleeps first");
  s.level = SLEEP_FROZEN;
  check(ticks(&s, 0, 40) == SL_NONE, "closed for less than its time: nothing more");
  check(ticks(&s, 0, 20) == SL_HIBERNATE, "closed for its time: hibernate");
  check(ticks(&s, 0, 200) == SL_NONE, "asked once only");
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_WAKE, "opening wakes");
  s.level = SLEEP_AWAKE;
  check(ticks(&s, 0, SLEEP_DEBOUNCE + 30) == SL_SLEEP, "closed again: sleep");
  s.level = SLEEP_FROZEN;
  check(ticks(&s, 1, SLEEP_DEBOUNCE) == SL_WAKE, "opened before its time");
  s.level = SLEEP_AWAKE;
  check(ticks(&s, 0, SLEEP_DEBOUNCE + 30) == SL_SLEEP, "closed again, the count from the start");
  check(ticks(&s, 0, 10) == SL_NONE, "not yet");
  check(ticks(&s, 0, 20) == SL_HIBERNATE, "then hibernate");
  sleep_init(&s);
  (void)sleep_tick(&s, 1);
  check(ticks(&s, 0, 500) == SL_SLEEP, "never, by default");

  printf("sleeptest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
