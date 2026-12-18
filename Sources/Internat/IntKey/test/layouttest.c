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

/* layouttest: c.layout on this computer.
 *
 *   layouttest dump <file>    every key of a layout file as c.layout reads
 *                             it, "usage l1 l2 l3 l4 c1 c2 c3 c4" in hex
 *                             (dead keys as dead:<name>), for
 *                             checklayouts.py to hold against the source
 *   layouttest <dir>          the dead keys, Caps Lock, Ctrl and AltGr on
 *                             the layouts in dir; exit 1 on a failure */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "layout.h"

static int failures;

static bool load(const char *dir, const char *name, kl_layout_t *l)
{
  char   path[512], error[120];
  char  *text;
  long   n;
  FILE  *f;

  snprintf(path, sizeof path, "%s/%s", dir, name);
  if ((f = fopen(path, "rb")) == NULL) {
    printf("FAIL %s: cannot open\n", path);
    failures++;
    return false;
  }
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  text = malloc((size_t)n);
  n = (long)fread(text, 1, (size_t)n, f);
  fclose(f);
  if (!kl_parse(text, (size_t)n, l, error, sizeof error)) {
    printf("FAIL %s: %s\n", path, error);
    failures++;
    free(text);
    return false;
  }
  free(text);
  return true;
}

static void put(uint32_t c)
{
  if (c & KL_DEAD)
    printf(" dead:%s", kl_accent_name(c & ~KL_DEAD));
  else
    printf(" %X", (unsigned)c);
}

static int dump(const char *path)
{
  kl_layout_t l;
  const char *slash = strrchr(path, '/');
  char        dir[512];

  snprintf(dir, sizeof dir, "%.*s", slash ? (int)(slash - path) : 1, slash ? path : ".");
  if (!load(dir, slash ? slash + 1 : path, &l))
    return 1;
  printf("name %s\nkeyboard %d\n", l.name, l.keyboard);
  for (unsigned u = 0; u < KL_KEYS; u++) {
    kl_key_t *k = &l.key[u];
    if (k->level[0] == 0 && k->level[1] == 0 && k->level[2] == 0 && k->level[3] == 0)
      continue;
    printf("%02X", u);
    for (int v = 0; v < 4; v++)
      put(k->level[v]);
    for (int v = 0; v < 4; v++)
      put(k->caps[v]);
    printf("\n");
  }
  return 0;
}

/* The keys typed (usage and what is held), what they must give. */
typedef struct {
  unsigned usage, held;
  bool     caps;
} press_t;

static void expect(const kl_layout_t *l, const char *what, const press_t *keys, int n,
                   const uint32_t *want, int nwant)
{
  kl_state_t s = { 0 };
  uint32_t   got[16], out[2];
  int        g = 0;

  for (int i = 0; i < n; i++) {
    int k = kl_translate(l, &s, keys[i].usage, keys[i].held, keys[i].caps, true, out);
    for (int j = 0; j < k && g < 16; j++)
      got[g++] = out[j];
  }
  if (g != nwant || memcmp(got, want, sizeof got[0] * (size_t)g) != 0) {
    printf("FAIL %s %s: got", l->name, what);
    for (int i = 0; i < g; i++)
      printf(" U+%04X", (unsigned)got[i]);
    printf(", want");
    for (int i = 0; i < nwant; i++)
      printf(" U+%04X", (unsigned)want[i]);
    printf("\n");
    failures++;
  }
}

#define T(l, what, keys, ...)                                                                      \
  do {                                                                                             \
    static const press_t  k_[] = keys;                                                             \
    static const uint32_t w_[] = { __VA_ARGS__ };                                                  \
    expect(l, what, k_, (int)(sizeof k_ / sizeof k_[0]), w_, (int)(sizeof w_ / sizeof w_[0]));     \
  } while (0)
#define K(...) { __VA_ARGS__ }

#define S KL_SHIFT
#define A KL_ALTGR
#define C KL_CTRL

int main(int argc, char *argv[])
{
  kl_layout_t l;

  if (argc == 3 && strcmp(argv[1], "dump") == 0)
    return dump(argv[2]);
  if (argc != 2) {
    fprintf(stderr, "usage: layouttest dump <file> | layouttest <dir>\n");
    return 2;
  }
  /* The composition table itself (5.30's Source.Accents). */
  if (kl_compose(KL_ACCENT_ACUTE, 'e') != 0xE9 || kl_compose(KL_ACCENT_CARON, 's') != 0x161 ||
      kl_compose(KL_ACCENT_OGONEK, 'a') != 0x105 || kl_accent_spacing(KL_ACCENT_ACUTE) != 0xB4 ||
      kl_compose(KL_ACCENT_GRAVE, 'q') != 0) {
    printf("FAIL compose table\n");
    failures++;
  }
  if (load(argv[1], "USAIntl", &l)) {
    /* ' is dead acute: ' e = é, ' space = the accent, ' ' = the accent,
     * ' q = the accent and q, ' Shift-a = Á. */
    T(&l, "' e", K({ 0x34, 0, 0 }, { 0x08, 0, 0 }), 0xE9);
    T(&l, "' space", K({ 0x34, 0, 0 }, { 0x2C, 0, 0 }), 0xB4);
    T(&l, "' '", K({ 0x34, 0, 0 }, { 0x34, 0, 0 }), 0xB4);
    T(&l, "' q", K({ 0x34, 0, 0 }, { 0x14, 0, 0 }), 0xB4, 'q');
    T(&l, "' A", K({ 0x34, 0, 0 }, { 0x04, S, 0 }), 0xC1);
    T(&l, "\" u", K({ 0x34, S, 0 }, { 0x18, 0, 0 }), 0xFC);
    T(&l, "` a", K({ 0x35, 0, 0 }, { 0x04, 0, 0 }), 0xE0);
    T(&l, "~ n", K({ 0x35, S, 0 }, { 0x11, 0, 0 }), 0xF1);
    T(&l, "^ o", K({ 0x23, S, 0 }, { 0x12, 0, 0 }), 0xF4);
    T(&l, "' then Return", K({ 0x34, 0, 0 }, { 0x28, 0, 0 }), 0xB4, 13);
    T(&l, "AltGr-q", K({ 0x14, A, 0 }), 0xE4);
    T(&l, "AltGr-q Caps", K({ 0x14, A, 1 }), 0xC4);
    T(&l, "2 @", K({ 0x1F, S, 0 }), '@');
  }
  if (load(argv[1], "Germany", &l)) {
    T(&l, "z y swapped", K({ 0x1C, 0, 0 }, { 0x1D, 0, 0 }), 'z', 'y');
    T(&l, "ü Shift Caps", K({ 0x2F, 0, 0 }, { 0x2F, S, 0 }, { 0x2F, 0, 1 }, { 0x2F, S, 1 }), 0xFC,
      0xDC, 0xDC, 0xFC);
    T(&l, "´ e (dead acute)", K({ 0x2E, 0, 0 }, { 0x08, 0, 0 }), 0xE9);
    T(&l, "^ is itself (5.30: not dead)", K({ 0x35, 0, 0 }), '^');
    T(&l, "AltGr-q", K({ 0x14, A, 0 }), '@');
    T(&l, "Ctrl-z", K({ 0x1C, C, 0 }), 0x1A);
  }
  if (load(argv[1], "France", &l)) {
    T(&l, "a q swapped", K({ 0x14, 0, 0 }, { 0x04, 0, 0 }), 'a', 'q');
    T(&l, "^ e", K({ 0x2F, 0, 0 }, { 0x08, 0, 0 }), 0xEA);
    T(&l, "¨ i", K({ 0x2F, S, 0 }, { 0x0C, 0, 0 }), 0xEF);
    T(&l, "é key", K({ 0x1F, 0, 0 }), 0xE9);
    T(&l, "Shift-é is 2", K({ 0x1F, S, 0 }), '2');
    T(&l, "Ctrl-a", K({ 0x14, C, 0 }), 1);
  }
  if (load(argv[1], "SwissFrench", &l)) {
    T(&l, "è Caps", K({ 0x2F, 0, 1 }), 0xC8);
    T(&l, "Shift-è is ü", K({ 0x2F, S, 0 }), 0xFC);
  }
  if (load(argv[1], "Poland", &l)) {
    T(&l, "AltGr-a", K({ 0x04, A, 0 }), 0x105);
    T(&l, "AltGr-Shift-z", K({ 0x1D, A | S, 0 }), 0x17B);
    T(&l, "AltGr-a Caps", K({ 0x04, A, 1 }), 0x104);
  }
  if (load(argv[1], "Czech", &l))
    T(&l, "2 is ě", K({ 0x1F, 0, 0 }), 0x11B);
  if (load(argv[1], "UK", &l)) {
    T(&l, "Shift-3", K({ 0x20, S, 0 }), 0xA3);
    T(&l, "AltGr-[ e (5.30's dead acute)", K({ 0x2F, A, 0 }, { 0x08, 0, 0 }), 0xE9);
    T(&l, "AltGr-4", K({ 0x21, A, 0 }), 0x20AC);
    T(&l, "Caps a, Shift Caps a", K({ 0x04, 0, 1 }, { 0x04, S, 1 }), 'A', 'a');
    T(&l, "AltGr-a Caps (ae pair)", K({ 0x04, A, 1 }), 0xC6);
    T(&l, "Ctrl-AltGr-4 is the desktop's", K({ 0x21, A | C, 0 }), '4');
    T(&l, "Shift-2", K({ 0x1F, S, 0 }), '"');
    T(&l, "Shift-'", K({ 0x34, S, 0 }), '@');
    T(&l, "# (ISO key by Return), Shift-#", K({ 0x32, 0, 0 }, { 0x32, S, 0 }), '#', '~');
    /* The default (Andy, 18/12/2026) is UK: the built-in table, used
     * when no layout file is read, must be this file's alone and Shift
     * levels and its keyboard number (CMOS unset is country 1, UK). */
    {
      kl_layout_t d;
      kl_default(&d);
      if (d.keyboard != l.keyboard || d.keyboard != 1 || strcmp(d.name, l.name) != 0) {
        printf("FAIL default is %s (%d), UK file %s (%d)\n", d.name, d.keyboard, l.name, l.keyboard);
        failures++;
      }
      for (unsigned u = 0; u < KL_KEYS; u++)
        for (unsigned v = 0; v < 2; v++)
          if (d.key[u].level[v] != 0 && d.key[u].level[v] != l.key[u].level[v]) {
            printf("FAIL default key %02X level %u: %X, UK file %X\n", u, v,
                   (unsigned)d.key[u].level[v], (unsigned)l.key[u].level[v]);
            failures++;
          }
    }
  }
  if (load(argv[1], "UKExtended", &l)) {
    T(&l, "AltGr-e", K({ 0x08, A, 0 }), 0xE9);
    T(&l, "AltGr-' e (dead acute)", K({ 0x34, A, 0 }, { 0x08, 0, 0 }), 0xE9);
    T(&l, "` (dead grave) a", K({ 0x35, 0, 0 }, { 0x04, 0, 0 }), 0xE0);
    T(&l, "AltGr-w", K({ 0x1A, A, 0 }), 0x1E83);
  }
  {
    kl_layout_t d;
    unsigned    usage = 0, level = 0;
    kl_default(&d);
    T(&d, "default Shift-3", K({ 0x20, S, 0 }), 0xA3);
    if (!kl_reverse(&d, '@', &usage, &level) || usage != 0x34 || level != 1) {
      printf("FAIL reverse @\n");
      failures++;
    }
  }
  {
    kl_state_t s = { 0 };
    uint32_t   out[2];
    if (kl_translate(&l, &s, 0x5A, 0, false, false, out) != -1) {
      printf("FAIL keypad 2 with Num Lock off is the kernel's\n");
      failures++;
    }
  }
  printf("layouttest: %s (%d failure%s)\n", failures ? "FAILED" : "passed", failures,
         failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
