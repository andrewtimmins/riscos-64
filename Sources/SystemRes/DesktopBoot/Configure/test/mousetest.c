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

/* mousetest: the Mouse page's text (c.mousefiles), on this computer: the
 * boot file it writes (what restores the settings at boot), and its
 * reading of *WimpScroll's and *Status's reports. */

#include <stdio.h>
#include <string.h>

#include "mousefiles.h"
#include "usbpointer.h"

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("mousetest: FAILED: %s\n", what);
  }
}

int main(void)
{
  char           text[2000];
  mouse_choice_t c;
  int            type = -1, speed = -1, v = -1;
  bool           ls = false;

  /* A Pinebook: the wheel module and a touchpad. */
  memset(&c, 0, sizeof c);
  c.have_wheel = true;
  c.wheel_on = true;
  c.wheel_type = 2;
  c.linescroll = true;
  c.wheel_speed = 5;
  c.have_usb = true;
  c.flags = USBPTR_DEFAULT_FLAGS | USBPTR_NATURAL | USBPTR_LEFT_HANDED;
  c.speed = 7;
  c.typing_ms = 300;
  c.accel = 2;
  mousefiles_boot(text, sizeof text, &c, NULL);
  check(strstr(text, "X WimpScroll FocusOrPointer -LineScroll -Speed 5\n") != NULL,
        "the wheel's line is *WimpScroll with its type, line scroll and speed");
  check(strstr(text, "X RMEnsure WindowScroll 0 RMReInit WindowScroll\n") != NULL,
        "and the wheel is brought back if it was turned off");
  check(strstr(text, "X Touchpad Tap On TapDrag On Tap2 On Tap3 On Zones On Scroll On Natural On "
                     "Palm On OffWithMouse Off LeftHanded On Jitter On Smooth On Edge On Settle On "
                     "Speed 7 Typing 300 Accel 2\n") != NULL,
        "the touchpad's line has every setting");
  check(text[0] == '|', "the file starts with a comment saying what wrote it");

  /* The wheel off. */
  c.wheel_on = false;
  mousefiles_boot(text, sizeof text, &c, NULL);
  check(strstr(text, "X RMKill WindowScroll\n") != NULL && strstr(text, "WimpScroll") == NULL,
        "the wheel off is *RMKill WindowScroll, and no *WimpScroll");

  /* A machine without the USB module's settings keeps the old line, so a
   * card moved between a Pinebook and a Pi keeps the Pinebook's touchpad. */
  {
    const char *old = "| comment\nX Touchpad Tap Off Speed 3\nX WimpScroll Pointer -Speed 2\n";
    c.wheel_on = true;
    c.have_usb = false;
    mousefiles_boot(text, sizeof text, &c, old);
    check(strstr(text, "X Touchpad Tap Off Speed 3\n") != NULL,
          "without the USB module, the old touchpad line is kept");
    check(strstr(text, "X WimpScroll Pointer -Speed 2") == NULL,
          "but the wheel's line is the new one when the wheel is there");
    c.have_wheel = false;
    mousefiles_boot(text, sizeof text, &c, old);
    check(strstr(text, "X WimpScroll Pointer -Speed 2\n") != NULL,
          "and without WindowScroll, the old wheel line is kept");
  }

  /* *WimpScroll's report, as WindowScroll's CSET message makes it. */
  check(mousefiles_parse_wimpscroll("Current settings:\r\n\tType: FocusOrPointer\r\n\tLinescroll: On"
                                    "\r\n\tSpeed: 4\r\n", &type, &ls, &speed),
        "*WimpScroll's report is read");
  check(type == 2 && ls && speed == 4, "FocusOrPointer, line scroll on, speed 4");
  check(mousefiles_parse_wimpscroll("Type: Focus\nLinescroll: Off\nSpeed: 3\n", &type, &ls, &speed) &&
            type == 1 && !ls && speed == 3,
        "Focus is not taken for FocusOrPointer");
  check(!mousefiles_parse_wimpscroll("nothing here", &type, &ls, &speed),
        "a report without the settings is not read");

  /* *Status. */
  check(mousefiles_parse_status("MouseStep     2\n", "MouseStep", &v) && v == 2, "*Status MouseStep");
  check(mousefiles_parse_status("WimpDoubleClickDelay  10\n", "WimpDoubleClickDelay", &v) && v == 10,
        "*Status WimpDoubleClickDelay");
  check(!mousefiles_parse_status("MouseStep  Auto\n", "MouseStep", &v), "a word is not a number");

  printf("mousetest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
