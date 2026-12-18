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

/* c.keyboard on the host: boot reports in, and what goes to the OS
 * recorded: OS_Byte 153 characters and KeyV KeyDown/KeyUp.  Every key
 * must go along KeyV (the Wimp gives a surface, so a Wayland client, only
 * the keys Event_Keyboard sees; 21/11/2026), in usbkboard's order. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bt.h"
#include "input.h"
#include "swis.h"

void *bt_pw;
void  bt_repeat_entry(void) {}
void  bt_lock(bt_lock_t *l) { (void)l; }
void  bt_unlock(bt_lock_t *l) { (void)l; }

static char log_[512];
static int  checks, failures;
static long alphabet = 101;                /* OS_Byte 71's answer: Latin1, or 111 UTF8 */
static long kbstatus = 0x10;               /* OS_Byte 202: Caps Lock off, Num Lock on */

static void put(const char *s) { strncat(log_, s, sizeof log_ - strlen(log_) - 1); }

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  long    in[10] = { 0 };
  va_list ap;
  char    one[32];

  long    was = kbstatus;
  static _kernel_oserror none = { 0x1E6, "SWI not known" };

  va_start(ap, mask);
  for (int i = 0; i < 10; i++)
    if (mask & (1u << i))
      in[i] = va_arg(ap, long);
  if (swi == IntKey_Press) {               /* no InternationalKeyboard: the built-in table */
    va_end(ap);
    return &none;
  }
  if (swi == OS_Byte && in[0] == 202)
    kbstatus = (kbstatus & in[2]) ^ in[1];
  for (int i = 0; i < 10; i++)
    if (mask & (1u << (31 - i))) {
      long *out = va_arg(ap, long *);
      *out = swi == OS_Byte ? (in[0] == 71 ? alphabet : in[0] == 202 ? was : 0) : 1000;
      /* OS_Byte variables 0 (no repeat); the clock */
    }
  va_end(ap);
  if (swi == OS_Byte && in[0] == 153) {
    snprintf(one, sizeof one, "c%ld ", in[2]);
    put(one);
  } else if (swi == OS_CallAVector && in[9] == 0x13) {
    snprintf(one, sizeof one, "%s%lX ", in[0] == 2 ? "D" : "U", in[1]);
    put(one);
  }
  return NULL;
}

static void check(const char *got, const char *want, const char *what)
{
  checks++;
  if (strcmp(got, want) != 0) {
    failures++;
    printf("FAIL: %s: got \"%s\", wanted \"%s\"\n", what, got, want);
  }
}

static void report(unsigned mods, unsigned k0, unsigned k1, const char *want, const char *what)
{
  uint8_t r[8] = { (uint8_t)mods, 0, (uint8_t)k0, (uint8_t)k1, 0, 0, 0, 0 };

  log_[0] = '\0';
  (void)bt_keyboard_report(r);
  check(log_, want, what);
}

int main(void)
{
  /* a (usage 4, low-level &3C): the character, then its KeyDown. */
  report(0, 4, 0, "c97 D3C ", "a key down is a character and a KeyDown");
  report(0, 0, 0, "U3C ", "a key let go is a KeyUp");
  /* Left Shift (bit 1, &4C) with A: the modifier first. */
  report(2, 4, 0, "c65 D4C D3C ", "Shift and a key: the modifier's KeyDown first");
  report(2, 4, 5, "c66 D52 ", "a second key: only it goes down");
  report(0, 0, 0, "U4C U3C U52 ", "all let go: the modifier, then the keys");
  /* A key with no character (F1, usage &3A, low-level &01) still goes. */
  report(0, 0x3A, 0, "D1 ", "a key with no character still goes along KeyV");
  report(0, 0, 0, "U1 ", "F1 let go");
  /* Tab (usage &2B, low-level &26) has no character of its own here: the
   * kernel's KeyV claimant makes it from OS_Byte 219, as 5.30's IntKey
   * (ProcessKTab), so the Wimp's *FX 219,&8A reaches it. */
  report(0, 0x2B, 0, "D26 ", "Tab goes along KeyV only");
  report(0, 0, 0, "U26 ", "Tab let go");
  /* A character of &80 and up goes in as a NUL and the character, as
   * IntKey's ReturnNULChar, so OS_ReadC does not take it for a function
   * key's code: Shift-3 on a UK keyboard is the pound sign, &A3. */
  report(2, 0x20, 0, "c0 c163 D4C D13 ", "the pound sign is a NUL and &A3");
  report(0, 0, 0, "U4C U13 ", "and let go");
  /* AltGr (right Alt, bit 6, low-level &60): the UK extended layer
   * (USB c.keymap altgr[]).  e (usage 8, &29) is e acute, &E9 in Latin1;
   * 4 (usage &21, &14) the euro sign, RISC OS Latin 1's &80. */
  report(0x40, 8, 0, "c0 c233 D60 D29 ", "AltGr+e is e acute, &E9, in Latin1");
  report(0, 0, 0, "U60 U29 ", "and let go");
  report(0x40, 0x21, 0, "c0 c128 D60 D14 ", "AltGr+4 is the euro sign, &80, in Latin1");
  report(0, 0, 0, "U60 U14 ", "and let go");
  /* w acute is not in Latin 1: nothing is typed. */
  report(0x40, 0x1A, 0, "D60 D28 ", "AltGr+w types nothing in Latin1");
  report(0, 0, 0, "U60 U28 ", "and let go");
  /* Ctrl with AltGr is the desktop's: the plain key's control code. */
  report(0x41, 8, 0, "c5 D3B D60 D29 ", "Ctrl+AltGr+e is Ctrl-E");
  report(0, 0, 0, "U3B U60 U29 ", "and let go");
  /* Under UTF8 each byte of the character, a NUL before each: IntKey's
   * "Shift-3 ... 00 C2 00 A3". */
  alphabet = 111;
  report(2, 0x20, 0, "c0 c194 c0 c163 D4C D13 ", "the pound sign is C2 A3 under UTF8");
  report(0, 0, 0, "U4C U13 ", "and let go");
  report(0x40, 8, 0, "c0 c195 c0 c169 D60 D29 ", "AltGr+e is C3 A9 under UTF8");
  report(0, 0, 0, "U60 U29 ", "and let go");
  report(0x40, 0x21, 0, "c0 c226 c0 c130 c0 c172 D60 D14 ", "AltGr+4 is E2 82 AC under UTF8");
  report(0, 0, 0, "U60 U14 ", "and let go");
  report(0, 4, 0, "c97 D3C ", "a is still a under UTF8");
  report(0, 0, 0, "U3C ", "and let go");
  alphabet = 101;
  /* The keyboard going: everything held is let go. */
  report(0, 0x3A, 0, "D1 ", "F1 again");
  log_[0] = '\0';
  bt_keyboard_release();
  check(log_, "U1 ", "the keyboard going lets go of the keys held");
  /* More keys than a boot report holds: nothing changes. */
  report(0, 1, 1, "", "a too-many report changes nothing");
  printf("Bluetooth keyboard host test: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
