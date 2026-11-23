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

/* The host test of c.hidcons: consumer-control fields found in report
 * descriptors of the two shapes media keys use (an array of 16-bit usage
 * numbers, and a bitmap of named usages), mixed with a keyboard's and a
 * system control's reports, and reports turned into usages. */

#include <stdio.h>
#include <string.h>

#include "hidcons.h"

static unsigned failures, checks;

static void check(bool ok, const char *what)
{
  checks++;
  if (!ok) {
    failures++;
    printf("FAILED: %s\n", what);
  }
}

/* A keyboard with report 1 (boot-like keys), report 2 a system control
 * (page 1, sleep), report 3 consumer control as one 16-bit array item. */
static const uint8_t array_desc[] = {
  0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,       /* keyboard, report 1 */
  0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08,
  0x81, 0x02,                                           /* modifiers */
  0x95, 0x06, 0x75, 0x08, 0x26, 0xFF, 0x00, 0x19, 0x00, 0x2A, 0xFF, 0x00, 0x81, 0x00,
  0xC0,
  0x05, 0x01, 0x09, 0x80, 0xA1, 0x01, 0x85, 0x02,       /* system control, report 2 */
  0x19, 0x81, 0x29, 0x83, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0x81, 0x02,
  0x95, 0x05, 0x81, 0x01, 0xC0,
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x03,       /* consumer, report 3 */
  0x15, 0x00, 0x26, 0x3C, 0x02, 0x19, 0x00, 0x2A, 0x3C, 0x02, 0x75, 0x10, 0x95, 0x01,
  0x81, 0x00, 0xC0
};

/* No report IDs: a bitmap of eight named consumer usages. */
static const uint8_t bitmap_desc[] = {
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08,
  0x09, 0xE9, 0x09, 0xEA, 0x09, 0xE2, 0x09, 0x6F, 0x09, 0x70, 0x09, 0xCD, 0x09, 0xB5,
  0x09, 0xB6, 0x81, 0x02, 0xC0
};

int main(void)
{
  hidcons_layout_t l;
  uint16_t         u[8];
  unsigned         n;

  check(hidcons_parse(array_desc, sizeof array_desc, &l), "the consumer collection is found");
  check(l.ids && l.nfields == 1, "one field, reports numbered");
  check(l.field[0].report_id == 3 && l.field[0].array && l.field[0].size == 16 &&
        l.field[0].count == 1 && l.field[0].bit == 0, "report 3, one 16-bit array item");
  {
    const uint8_t vol_up[] = { 3, 0xE9, 0x00 };
    const uint8_t none[] = { 3, 0x00, 0x00 };
    const uint8_t keys[] = { 1, 0x02, 0x00, 0x04, 0, 0, 0, 0, 0 };
    const uint8_t bright[] = { 3, 0x70, 0x00 };
    n = hidcons_usages(&l, vol_up, sizeof vol_up, u, 8);
    check(n == 1 && u[0] == HIDCONS_VOLUME_UP, "volume up from report 3");
    n = hidcons_usages(&l, none, sizeof none, u, 8);
    check(n == 0, "released: nothing");
    n = hidcons_usages(&l, keys, sizeof keys, u, 8);
    check(n == 0, "the keyboard's report 1 is not consumer");
    n = hidcons_usages(&l, bright, sizeof bright, u, 8);
    check(n == 1 && u[0] == HIDCONS_BRIGHTNESS_DOWN, "brightness down");
  }

  check(hidcons_parse(bitmap_desc, sizeof bitmap_desc, &l), "a bitmap collection is found");
  check(!l.ids && l.nfields == 1 && !l.field[0].array && l.field[0].count == 8 &&
        l.field[0].nusages == 8, "eight one-bit variables, each its usage");
  {
    const uint8_t mute_and_up[] = { 0x05 };          /* bits 0 and 2 */
    const uint8_t bright_up[] = { 0x08 };
    n = hidcons_usages(&l, mute_and_up, 1, u, 8);
    check(n == 2 && u[0] == HIDCONS_VOLUME_UP && u[1] == HIDCONS_MUTE, "two at once");
    n = hidcons_usages(&l, bright_up, 1, u, 8);
    check(n == 1 && u[0] == HIDCONS_BRIGHTNESS_UP, "brightness up");
  }

  {
    const uint8_t mouse_desc[] = { 0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x05, 0x09, 0x19, 0x01,
                                   0x29, 0x03, 0x75, 0x01, 0x95, 0x03, 0x81, 0x02, 0xC0 };
    check(!hidcons_parse(mouse_desc, sizeof mouse_desc, &l), "a mouse has no consumer fields");
  }
  check(!hidcons_parse(array_desc, 10, &l), "a truncated descriptor gives none");

  printf("hidconstest: %u checks, %u failed\n", checks, failures);
  return failures != 0;
}
