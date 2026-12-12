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

/* keys.c: an RDP client's keys (MS-RDPBCGR 2.2.8.1.2.2.1: PC/AT set 1
 * scan codes, with the extended flag for the E0 keys) as a seat's.
 *
 * A scan code is turned into the USB HID usage of the same key (the USB
 * HID Usage Tables' keyboard page and the set 1 codes are the same keys),
 * and from there the USB keyboard driver's own tables are used, copied
 * here because RDPSession is a program and HWSupport.USB a module: the
 * low-level key number (USB c.keymap keymap_low_level, usbkboard's
 * mapping_table) and the character a UK keyboard gives (c.keymap's keys
 * and keymap_char: Caps Lock for the letters only, Ctrl taking the top bits
 * off).  The keys with no character (function and cursor keys, Insert,
 * Page Up and Down, End) are a zero byte and then the code the Window
 * Manager reads as &1xx (s.Wimp03), Shift adding &10 and Ctrl &20, as on
 * 5.30: F1 to F9 &81 to &89, F10 to F12 &CA to &CC, Print &80, Copy (End)
 * &8B, the arrows &8C to &8F, Page Down &9E and Page Up &9F (Shift with
 * the down and up arrows), Insert &CD.  Home is 30, as on 5.30. */

#include <stdbool.h>
#include <stdint.h>

#include "keys.h"

/* Set 1 scan code to HID usage, the keys without E0. */
static const uint8_t plain[0x59] = {
  [0x01] = 0x29, [0x02] = 0x1E, [0x03] = 0x1F, [0x04] = 0x20, [0x05] = 0x21, [0x06] = 0x22,
  [0x07] = 0x23, [0x08] = 0x24, [0x09] = 0x25, [0x0A] = 0x26, [0x0B] = 0x27, [0x0C] = 0x2D,
  [0x0D] = 0x2E, [0x0E] = 0x2A, [0x0F] = 0x2B, [0x10] = 0x14, [0x11] = 0x1A, [0x12] = 0x08,
  [0x13] = 0x15, [0x14] = 0x17, [0x15] = 0x1C, [0x16] = 0x18, [0x17] = 0x0C, [0x18] = 0x12,
  [0x19] = 0x13, [0x1A] = 0x2F, [0x1B] = 0x30, [0x1C] = 0x28, [0x1D] = 0xE0, [0x1E] = 0x04,
  [0x1F] = 0x16, [0x20] = 0x07, [0x21] = 0x09, [0x22] = 0x0A, [0x23] = 0x0B, [0x24] = 0x0D,
  [0x25] = 0x0E, [0x26] = 0x0F, [0x27] = 0x33, [0x28] = 0x34, [0x29] = 0x35, [0x2A] = 0xE1,
  [0x2B] = 0x32, [0x2C] = 0x1D, [0x2D] = 0x1B, [0x2E] = 0x06, [0x2F] = 0x19, [0x30] = 0x05,
  [0x31] = 0x11, [0x32] = 0x10, [0x33] = 0x36, [0x34] = 0x37, [0x35] = 0x38, [0x36] = 0xE5,
  [0x37] = 0x55, [0x38] = 0xE2, [0x39] = 0x2C, [0x3A] = 0x39, [0x3B] = 0x3A, [0x3C] = 0x3B,
  [0x3D] = 0x3C, [0x3E] = 0x3D, [0x3F] = 0x3E, [0x40] = 0x3F, [0x41] = 0x40, [0x42] = 0x41,
  [0x43] = 0x42, [0x44] = 0x43, [0x45] = 0x53, [0x46] = 0x47, [0x47] = 0x5F, [0x48] = 0x60,
  [0x49] = 0x61, [0x4A] = 0x56, [0x4B] = 0x5C, [0x4C] = 0x5D, [0x4D] = 0x5E, [0x4E] = 0x57,
  [0x4F] = 0x59, [0x50] = 0x5A, [0x51] = 0x5B, [0x52] = 0x62, [0x53] = 0x63, [0x56] = 0x64,
  [0x57] = 0x44, [0x58] = 0x45,
};

/* The E0 keys. */
static uint8_t extended_usage(unsigned code)
{
  switch (code) {
  case 0x1C: return 0x58;                 /* keypad Enter */
  case 0x1D: return 0xE4;                 /* right Ctrl */
  case 0x35: return 0x54;                 /* keypad / */
  case 0x37: return 0x46;                 /* Print Screen */
  case 0x38: return 0xE6;                 /* right Alt (AltGr) */
  case 0x46: return 0x48;                 /* Pause (Ctrl-Break) */
  case 0x47: return 0x4A;                 /* Home */
  case 0x48: return 0x52;                 /* up */
  case 0x49: return 0x4B;                 /* Page Up */
  case 0x4B: return 0x50;                 /* left */
  case 0x4D: return 0x4F;                 /* right */
  case 0x4F: return 0x4D;                 /* End */
  case 0x50: return 0x51;                 /* down */
  case 0x51: return 0x4E;                 /* Page Down */
  case 0x52: return 0x49;                 /* Insert */
  case 0x53: return 0x4C;                 /* Delete */
  case 0x5B: return 0xE3;                 /* left logo */
  case 0x5C: return 0xE7;                 /* right logo */
  case 0x5D: return 0x65;                 /* Menu */
  }
  return 0;
}

/* USB c.keymap's keymap_low_level (usbkboard's mapping_table, hdr.Keyboard's
 * KeyNo_ values), &FF no key. */
static const uint8_t low_level[256] = {
  0xFF, 0xFF, 0xFF, 0xFF, 0x3C, 0x52, 0x50, 0x3E, 0x29, 0x3F, 0x40, 0x41, 0x2E, 0x42, 0x43, 0x44,
  0x54, 0x53, 0x2F, 0x30, 0x27, 0x2A, 0x3D, 0x2B, 0x2D, 0x51, 0x28, 0x4F, 0x2C, 0x4E, 0x11, 0x12,
  0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x47, 0x00, 0x1E, 0x26, 0x5F, 0x1B, 0x1C, 0x31,
  0x32, 0x33, 0x33, 0x45, 0x46, 0x10, 0x55, 0x56, 0x57, 0x5D, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06,
  0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x1F, 0x20, 0x21, 0x34, 0x35, 0x36, 0x64,
  0x62, 0x63, 0x59, 0x22, 0x23, 0x24, 0x3A, 0x4B, 0x67, 0x5A, 0x5B, 0x5C, 0x48, 0x49, 0x4A, 0x37,
  0x38, 0x39, 0x65, 0x66, 0x4D, 0x6A, 0xFF, 0x25, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
  [0x87] = 0x6E, [0x88] = 0x6D, [0x89] = 0x1D, [0x8A] = 0x6C, [0x8B] = 0x6B,
  [0xE0] = 0x3B, [0xE1] = 0x4C, [0xE2] = 0x5E, [0xE3] = 0x68, [0xE4] = 0x61, [0xE5] = 0x58,
  [0xE6] = 0x60, [0xE7] = 0x69,
};

/* USB c.keymap's characters (a UK keyboard), plain and shifted. */
typedef struct {
  unsigned char plain, shifted;
} chars_t;

static const chars_t chars[0x65] = {
  [0x04] = { 'a', 'A' }, [0x05] = { 'b', 'B' }, [0x06] = { 'c', 'C' }, [0x07] = { 'd', 'D' },
  [0x08] = { 'e', 'E' }, [0x09] = { 'f', 'F' }, [0x0A] = { 'g', 'G' }, [0x0B] = { 'h', 'H' },
  [0x0C] = { 'i', 'I' }, [0x0D] = { 'j', 'J' }, [0x0E] = { 'k', 'K' }, [0x0F] = { 'l', 'L' },
  [0x10] = { 'm', 'M' }, [0x11] = { 'n', 'N' }, [0x12] = { 'o', 'O' }, [0x13] = { 'p', 'P' },
  [0x14] = { 'q', 'Q' }, [0x15] = { 'r', 'R' }, [0x16] = { 's', 'S' }, [0x17] = { 't', 'T' },
  [0x18] = { 'u', 'U' }, [0x19] = { 'v', 'V' }, [0x1A] = { 'w', 'W' }, [0x1B] = { 'x', 'X' },
  [0x1C] = { 'y', 'Y' }, [0x1D] = { 'z', 'Z' },
  [0x1E] = { '1', '!' }, [0x1F] = { '2', '"' }, [0x20] = { '3', 0xA3 }, [0x21] = { '4', '$' },
  [0x22] = { '5', '%' }, [0x23] = { '6', '^' }, [0x24] = { '7', '&' }, [0x25] = { '8', '*' },
  [0x26] = { '9', '(' }, [0x27] = { '0', ')' },
  [0x28] = { 13, 13 }, [0x29] = { 27, 27 }, [0x2A] = { 8, 8 }, [0x2B] = { 9, 9 },
  [0x2C] = { ' ', ' ' },
  [0x2D] = { '-', '_' }, [0x2E] = { '=', '+' }, [0x2F] = { '[', '{' }, [0x30] = { ']', '}' },
  [0x31] = { '#', '~' }, [0x32] = { '#', '~' }, [0x33] = { ';', ':' }, [0x34] = { '\'', '@' },
  [0x35] = { '`', 0xAC }, [0x36] = { ',', '<' }, [0x37] = { '.', '>' }, [0x38] = { '/', '?' },
  [0x4A] = { 30, 30 },                    /* Home */
  [0x4C] = { 127, 127 },                  /* Delete */
  [0x54] = { '/', '/' }, [0x55] = { '*', '*' }, [0x56] = { '-', '-' }, [0x57] = { '+', '+' },
  [0x58] = { 13, 13 },
  [0x59] = { '1', '1' }, [0x5A] = { '2', '2' }, [0x5B] = { '3', '3' }, [0x5C] = { '4', '4' },
  [0x5D] = { '5', '5' }, [0x5E] = { '6', '6' }, [0x5F] = { '7', '7' }, [0x60] = { '8', '8' },
  [0x61] = { '9', '9' }, [0x62] = { '0', '0' }, [0x63] = { '.', '.' },
  [0x64] = { '\\', '|' },
};

/* The keys the Window Manager reads as &1xx (with no Shift or Ctrl). */
static int special(unsigned usage)
{
  if (usage >= 0x3A && usage <= 0x42)     /* F1 to F9 */
    return 0x81 + (int)(usage - 0x3A);
  switch (usage) {
  case 0x43: return 0xCA;                 /* F10 */
  case 0x44: return 0xCB;                 /* F11 */
  case 0x45: return 0xCC;                 /* F12 */
  case 0x46: return 0x80;                 /* Print */
  case 0x49: return 0xCD;                 /* Insert */
  case 0x4D: return 0x8B;                 /* End: Copy */
  case 0x50: return 0x8C;                 /* left */
  case 0x4F: return 0x8D;                 /* right */
  case 0x51: return 0x8E;                 /* down */
  case 0x52: return 0x8F;                 /* up */
  case 0x4E: return 0x9E;                 /* Page Down: Shift-down */
  case 0x4B: return 0x9F;                 /* Page Up: Shift-up */
  }
  return -1;
}

static bool shift_l, shift_r, ctrl_l, ctrl_r, caps;

void keys_sync(bool on)
{
  caps = on;
}

int keys_scancode(unsigned code, bool extended, bool down, int *low, int bytes[2])
{
  unsigned usage = extended ? extended_usage(code) : code < sizeof plain ? plain[code] : 0;
  bool     shift, ctrl;
  int      c;

  *low = -1;
  if (usage == 0)
    return 0;
  if (low_level[usage] != 0xFF && !(low_level[usage] == 0 && usage != 0x29))
    *low = low_level[usage];
  switch (usage) {
  case 0xE1: shift_l = down; return 0;
  case 0xE5: shift_r = down; return 0;
  case 0xE0: ctrl_l = down; return 0;
  case 0xE4: ctrl_r = down; return 0;
  case 0x39:
    if (down)
      caps = !caps;
    return 0;
  }
  if (!down || usage >= 0xE0)
    return 0;
  shift = shift_l || shift_r;
  ctrl = ctrl_l || ctrl_r;
  if ((c = special(usage)) >= 0) {
    if (shift && usage != 0x4E && usage != 0x4B)
      c += 0x10;
    if (ctrl)
      c += 0x20;
    bytes[0] = 0;
    bytes[1] = c;
    return 2;
  }
  if (usage >= sizeof chars / sizeof chars[0])
    return 0;
  if (usage >= 0x04 && usage <= 0x1D && caps)
    shift = !shift;
  c = shift ? chars[usage].shifted : chars[usage].plain;
  if (c == 0)
    return 0;
  if (ctrl && c >= 0x40 && c < 0x80)
    c &= 0x1F;
  bytes[0] = c;
  return 1;
}
