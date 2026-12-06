/* Copyright 2026 RISC OS Developments Ltd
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

/* wimptheme: the desktop's look as it is now, for !UnixGUI's launcher,
 * which has no way to a SWI.  Prints one line:
 *
 *   modern <light|dark> <RRGGBB> <on|off>
 *   classic
 *
 * from Wimp_ReadSysInfo 64 (Desktop.Wimp c.wimp: R0 bit 0 the Modern
 * style, bit 1 dark; R1 the accent, &BBGGRR00), so a Linux program
 * follows whatever *WimpTheme last set, the Theme page's Set or a
 * session's own *WimpTheme -Modern alike.  The last word is the Theme
 * page's "Linux programs too": off only when Choices:Boot.PreDesk.
 * ThemeSetup's "| Modern:" line says "Linux 0" (Configure c.themefiles);
 * on when it says 1 or there is no such line (Classic chosen there and
 * Modern turned on for the session).
 *
 * Exit status 1, nothing printed, when the Wimp cannot be asked (no
 * desktop, or a Wimp without reason 64): the launcher then goes by the
 * PosixEnv$ variables alone, as before. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "riscos.h"

#define OS_File          0x08
#define Wimp_ReadSysInfo 0x400F2

#define THEME_SETUP      "Choices:Boot.PreDesk.ThemeSetup"
#define MODERN_TAG       "| Modern:"

/* The Theme page's "Linux programs too": 0 off, 1 on (or not said). */
static int linux_too(void)
{
  long  r[10];
  long  size;
  char *text, *line, *at;
  int   on = 1;

  riscos_clear_regs(r);
  r[0] = 17;                                   /* read catalogue info, no path */
  r[1] = (long)THEME_SETUP;
  if ((riscos_swi(OS_File | RISCOS_X_BIT, r) & RISCOS_FLAG_V) || r[0] != 1)
    return 1;
  size = r[4];
  if (size <= 0 || size > 65536 || (text = malloc((size_t)size + 1)) == NULL)
    return 1;
  riscos_clear_regs(r);
  r[0] = 16;                                   /* load, no path, at R2 */
  r[1] = (long)THEME_SETUP;
  r[2] = (long)text;
  r[3] = 0;
  if (riscos_swi(OS_File | RISCOS_X_BIT, r) & RISCOS_FLAG_V) {
    free(text);
    return 1;
  }
  text[size] = 0;
  for (line = text; line != NULL && *line != 0; line = at != NULL ? at + 1 : NULL) {
    at = strchr(line, '\n');
    if (at != NULL)
      *at = 0;
    if (strncmp(line, MODERN_TAG, strlen(MODERN_TAG)) == 0) {
      const char *l = strstr(line, "Linux ");

      if (l != NULL)
        on = atoi(l + 6) != 0;
      break;
    }
  }
  free(text);
  return on;
}

int main(void)
{
  long          r[10];
  unsigned long flags, accent;

  riscos_clear_regs(r);
  r[0] = 64;
  if (riscos_swi(Wimp_ReadSysInfo | RISCOS_X_BIT, r) & RISCOS_FLAG_V) {
    fprintf(stderr, "wimptheme: %s\n", (const char *)(r[0] + 4));
    return 1;
  }
  flags = (unsigned long)r[0];
  accent = (unsigned long)r[1];
  /* A Wimp without reason 64 leaves R0 as it was given, 64: not ours.
   * Only bits 0 (Modern) and 1 (dark) are read here; the rest are the
   * Wimp's to add (Doc.Plans.Accent 2: 2 frosted menus, 3 high contrast,
   * 4 large text, 5 dark by Auto).  Testing "no bits but 0 to 2" left
   * every Linux program out of Paper when bit 2 came (05/12/2026), and
   * would again with bits 3 to 5 (06/12/2026, tpaudit): so only the
   * unchanged 64 says no answer. */
  if (flags == 64ul) {
    fprintf(stderr, "wimptheme: Wimp_ReadSysInfo 64 gave R0 &%lX\n", flags);
    return 1;
  }
  if (!(flags & 1ul)) {
    puts("classic");
    return 0;
  }
  printf("modern %s %02lX%02lX%02lX %s\n", flags & 2ul ? "dark" : "light",
         (accent >> 8) & 0xFFul, (accent >> 16) & 0xFFul, (accent >> 24) & 0xFFul,
         linux_too() ? "on" : "off");
  return 0;
}
