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

/* The host test: c.gamepad, c.evdev and c.selftest with the host's
 * compiler, and the module's checks run as *JoystickTest runs them. */

#include <stdio.h>

#include "selftest.h"

static void say(const char *line)
{
  puts(line);
}

int main(void)
{
  return joy_selftest(say) == 0 ? 0 : 1;
}
