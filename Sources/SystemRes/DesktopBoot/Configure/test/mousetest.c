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
  check(strstr(text, "X Touchpad Tap On TapDrag On Tap2 On Tap3 On Zones Off Scroll On Natural On "
                     "Palm On OffWithMouse Off LeftHanded On Jitter Off Smooth On Edge On Settle Off "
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

  /* The devices' bands (the Discs page's style). */
  {
    mouse_device_t      d;
    mouse_device_text_t t;

    memset(&d, 0, sizeof d);
    d.bus = MOUSEDEV_USB;
    d.kind = USBPTR_TOUCHPAD;
    snprintf(d.name, sizeof d.name, "HAILUCK CO.,LTD USB KEYBOARD");
    snprintf(d.path, sizeof d.path, "1");
    d.ids = 0x258A001Eu;
    d.caps = USBPTR_CAP_BUTTON | USBPTR_CAP_FINGERS | USBPTR_CAP_MODE;
    d.state = USBPTR_STATE_TYPING;
    d.interval_ms = 10;
    d.interface = 1;
    d.address = 3;
    mousefiles_device(&d, &t);
    check(strcmp(t.sprite, "pd_pad") == 0 && strcmp(t.box_sprite, "pd_pad") == 0,
          "a USB touchpad's label and box have the touchpad sprite");
    check(strcmp(t.kind, "Touchpad") == 0 && strcmp(t.conn, "USB, port 1") == 0,
          "its label: the kind and the port");
    check(strcmp(t.line1, "HAILUCK CO.,LTD USB KEYBOARD") == 0 && strcmp(t.line2, "Read every 10 ms") == 0,
          "its box: the name and how it reports");
    check(strcmp(t.line3, "Off while typing") == 0 && t.stripe == 14, "its state, quiet: orange");
    check(mousefiles_listed(&d), "a touchpad is listed");
    check(strstr(t.detail[1], "vendor &258A, product &001E") != NULL, "its details give the IDs");
    check(strstr(t.detail[2], "clickpad") != NULL && strstr(t.detail[2], "each finger") != NULL,
          "and what it can do");
    check(strcmp(t.detail[3], "Read every 10 ms") == 0, "and how often it is read");
    check(strcmp(t.detail[4], "The Touchpad settings apply to it") == 0,
          "and that the Touchpad settings are its");
    d.kind = USBPTR_KEYBOARD;
    check(!mousefiles_listed(&d), "a keyboard is not listed on the Mouse page");

    check(mousefiles_kind(USBPTR_MOUSE, "Logitech Wireless Presenter") == MOUSEDEV_REMOTE &&
              mousefiles_kind(USBPTR_KEYBOARD, "Logitech Wireless Presenter") == USBPTR_KEYBOARD &&
              mousefiles_kind(USBPTR_MOUSE, "USB Optical Mouse") == USBPTR_MOUSE,
          "a presenter's pointer is a remote, its keyboard stays a keyboard, a mouse a mouse");

    memset(&d, 0, sizeof d);
    d.bus = MOUSEDEV_BLUETOOTH;
    d.kind = USBPTR_MOUSE;
    snprintf(d.name, sizeof d.name, "MX Anywhere 3");
    d.bt_addr[0] = 0x66; d.bt_addr[5] = 0x11;
    d.bt_link = 4;
    mousefiles_device(&d, &t);
    check(strcmp(t.sprite, "pd_mouse") == 0 && strcmp(t.box_sprite, "pd_bt") == 0,
          "a Bluetooth mouse: the mouse in its label, the Bluetooth badge in its box");
    check(strcmp(t.conn, "Bluetooth") == 0 && strcmp(t.line2, "11:00:00:00:00:66") == 0 &&
              strcmp(t.line3, "Connected") == 0 && t.stripe == 15,
          "its address, connected, a blue stripe");
    check(t.key[0] == 'B', "and a key of its own across reads");
  }

  printf("mousetest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
