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

/* enginetest: SpellCheck's engine (c.engine) on this computer, against the
 * real Hunspell library (libhunspell-1.7, its C interface, declared here:
 * a test-only comparison, nothing of it is built into RiscOS-64).
 *
 *   enginetest <dir> <lang> <words file>...
 *
 * Every distinct word of the files (and each one changed a little, to
 * make wrong words) must be judged the same as Hunspell judges it, and
 * for the wrong ones Hunspell's first suggestion should be among ours
 * (counted; at least 85% or the test fails).  Then the hand-picked cases
 * and the personal words. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "engine.h"

typedef struct Hunhandle Hunhandle;
Hunhandle *Hunspell_create(const char *affpath, const char *dpath);
void Hunspell_destroy(Hunhandle *h);
int Hunspell_spell(Hunhandle *h, const char *word);
int Hunspell_suggest(Hunhandle *h, char ***list, const char *word);
void Hunspell_free_list(Hunhandle *h, char ***list, int n);

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

typedef struct { char **w; size_t n, cap; } words_t;

static void add(words_t *w, const char *s, size_t len)
{
  for (size_t k = 0; k < w->n; k++)    /* small lists: fine */
    if (strlen(w->w[k]) == len && memcmp(w->w[k], s, len) == 0)
      return;
  if (w->n == w->cap) {
    w->cap = w->cap ? w->cap * 2 : 1024;
    w->w = realloc(w->w, w->cap * sizeof *w->w);
  }
  w->w[w->n] = malloc(len + 1);
  memcpy(w->w[w->n], s, len);
  w->w[w->n][len] = 0;
  w->n++;
}

static char *slurp(const char *path, size_t *len)
{
  FILE *f = fopen(path, "rb");
  if (!f) { printf("cannot open %s\n", path); exit(2); }
  fseek(f, 0, SEEK_END);
  *len = (size_t) ftell(f);
  fseek(f, 0, SEEK_SET);
  char *p = malloc(*len + 1);
  if (fread(p, 1, *len, f) != *len) { printf("cannot read %s\n", path); exit(2); }
  fclose(f);
  return p;
}

static bool letter(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80; }

static void read_words(words_t *w, const char *path, size_t limit)
{
  FILE *f = fopen(path, "r");
  if (!f) { printf("cannot open %s\n", path); exit(2); }
  char line[4096];
  while (fgets(line, sizeof line, f) && w->n < limit) {
    size_t i = 0, n = strlen(line);
    while (i < n) {
      while (i < n && !letter((unsigned char) line[i])) i++;
      size_t s = i;
      while (i < n && (letter((unsigned char) line[i]) ||
                       (line[i] == '\'' && i + 1 < n && letter((unsigned char) line[i + 1])))) i++;
      if (i - s >= 2 && i - s < 40)
        add(w, line + s, i - s);
    }
  }
  fclose(f);
}

int main(int argc, char **argv)
{
  if (argc < 4) { printf("usage: enginetest <dir> <lang> <files>...\n"); return 2; }
  char aff[512], dic[512], err[256];
  snprintf(aff, sizeof aff, "%s/%s.aff", argv[1], argv[2]);
  snprintf(dic, sizeof dic, "%s/%s.dic", argv[1], argv[2]);
  clock_t t0 = clock();
  size_t al, dl;
  char *ab = slurp(aff, &al), *db = slurp(dic, &dl);
  err[0] = 0;
  sc_dict *d = sc_load(ab, al, db, dl, err, sizeof err);
  free(ab);
  free(db);
  if (!d) { printf("FAIL: load: %s\n", err); return 1; }
  printf("%s: %zu stems loaded in %.0f ms\n", argv[2], sc_words(d), (clock() - t0) * 1000.0 / CLOCKS_PER_SEC);
  Hunhandle *h = Hunspell_create(aff, dic);

  words_t w = { 0 };
  for (int k = 3; k < argc; k++)
    read_words(&w, argv[k], 6000);
  size_t real = w.n;
  /* Wrong words: each word with a letter dropped, doubled or two swapped. */
  for (size_t k = 0; k < real; k += 3) {
    char b[64];
    size_t n = strlen(w.w[k]);
    if (n < 4 || n > 60) continue;
    switch (k % 4) {
    case 0: memcpy(b, w.w[k], n / 2); memcpy(b + n / 2, w.w[k] + n / 2 + 1, n - n / 2); break;
    case 1: memcpy(b, w.w[k], n + 1); { char t = b[1]; b[1] = b[2]; b[2] = t; } break;
    case 2: memcpy(b, w.w[k], n / 2 + 1); memcpy(b + n / 2 + 1, w.w[k] + n / 2, n - n / 2 + 1); break;
    default: memcpy(b, w.w[k], n + 1); b[n - 1] = b[n - 1] == 'e' ? 'a' : 'e'; break;
    }
    add(&w, b, strlen(b));
  }
  size_t same = 0, differ = 0, firstin = 0;
  t0 = clock();
  for (size_t k = 0; k < w.n; k++) {
    int ours = sc_check(d, w.w[k], strlen(w.w[k]));
    int theirs = Hunspell_spell(h, w.w[k]) != 0;
    if ((ours == SC_KNOWN) == theirs)
      same++;
    else {
      differ++;
      if (differ <= 40)
        printf("  differs: %-24s ours %s, Hunspell %s\n", w.w[k], ours == SC_KNOWN ? "known" : "unknown",
               theirs ? "known" : "unknown");
    }
  }
  double check_ms = (clock() - t0) * 1000.0 / CLOCKS_PER_SEC;
  printf("check: %zu words, %zu the same, %zu differ (%.1f%%), %.1f us a word\n", w.n, same, differ,
         100.0 * differ / w.n, check_ms * 1000.0 / w.n);
  CHECK(differ * 1000 <= w.n * 5, "more than 0.5%% of words judged differently");

  t0 = clock();
  size_t sugwords = 0;
  for (size_t k = real; k < w.n && sugwords < 400; k++) {
    if (Hunspell_spell(h, w.w[k]) || sc_check(d, w.w[k], strlen(w.w[k])) == SC_KNOWN)
      continue;
    char **list;
    int n = Hunspell_suggest(h, &list, w.w[k]);
    if (n <= 0) { Hunspell_free_list(h, &list, n); continue; }
    char out[SC_MAXSUG][SC_MAXWORD];
    int m = sc_suggest(d, w.w[k], strlen(w.w[k]), out, SC_MAXSUG);
    bool in = false;
    for (int j = 0; j < m; j++)
      if (strcmp(out[j], list[0]) == 0) in = true;
    sugwords++;
    if (in) firstin++;
    else if (sugwords - firstin <= 15)
      printf("  suggest %-20s Hunspell's first %-16s ours: %s %s %s\n", w.w[k], list[0], m > 0 ? out[0] : "-",
             m > 1 ? out[1] : "", m > 2 ? out[2] : "");
    Hunspell_free_list(h, &list, n);
  }
  double sug_ms = (clock() - t0) * 1000.0 / CLOCKS_PER_SEC;
  printf("suggest: %zu wrong words, Hunspell's first among ours for %zu (%.1f%%), %.2f ms a word\n", sugwords,
         firstin, sugwords ? 100.0 * firstin / sugwords : 0.0, sugwords ? sug_ms / sugwords : 0.0);
  CHECK(sugwords == 0 || firstin * 100 >= sugwords * 85, "Hunspell's first suggestion among ours under 85%%");

  /* Hand-picked cases (en_GB and en_US both). */
  static const struct { const char *w; int known; } cases[] = {
    { "colour", -1 }, { "color", -1 }, { "Cambridge", 1 }, { "cambridge", 0 }, { "CAMBRIDGE", 1 },
    { "the", 1 }, { "The", 1 }, { "THE", 1 }, { "tHe", 0 }, { "teh", 0 }, { "11th", 1 }, { "21st", 1 },
    { "22nd", 1 }, { "1th", 0 }, { "1234", 1 }, { "3.14", 1 }, { "well-known", 1 }, { "spell-check", 1 },
    { "dog's", 1 }, { "dog\xe2\x80\x99s", 1 }, { "unhappiness", 1 }, { "rereading", 1 }, { "xyzzyq", 0 },
  };
  for (size_t k = 0; k < sizeof cases / sizeof *cases; k++) {
    int ours = sc_check(d, cases[k].w, strlen(cases[k].w)) == SC_KNOWN;
    int theirs = Hunspell_spell(h, cases[k].w) != 0;
    CHECK(ours == theirs, "%s: ours %d, Hunspell %d", cases[k].w, ours, theirs);
    if (cases[k].known >= 0)
      CHECK(ours == cases[k].known, "%s: ours %d, expected %d", cases[k].w, ours, cases[k].known);
  }
  /* The person's words. */
  CHECK(sc_check(d, "RiscOS", 6) != SC_KNOWN, "RiscOS known before it was added");
  CHECK(sc_add(d, "RiscOS", 6) == 0, "add");
  CHECK(sc_check(d, "RiscOS", 6) == SC_KNOWN, "RiscOS not known after it was added");
  CHECK(sc_add(d, "frobnicate", 10) == 0, "add frobnicate");
  CHECK(sc_check(d, "Frobnicate", 10) == SC_KNOWN, "Frobnicate (capitalised) not known");
  CHECK(sc_remove(d, "RiscOS", 6) == 0, "remove");
  CHECK(sc_remove(d, "RiscOS", 6) == -1, "remove twice");
  CHECK(sc_check(d, "RiscOS", 6) != SC_KNOWN, "RiscOS known after it was removed");
  /* Finding the errors in text. */
  const char *text = "The quick brwn fox, it's well-known, jumped.";
  size_t wl;
  long off = sc_find_error(d, text, strlen(text), &wl);
  CHECK(off == 10 && wl == 4, "find_error: %ld %zu", off, wl);
  off = sc_find_error(d, "All is well.", 12, &wl);
  CHECK(off == -1, "find_error on good text: %ld", off);
  char out[SC_MAXSUG][SC_MAXWORD];
  int m = sc_suggest(d, "Teh", 3, out, SC_MAXSUG);
  bool the = false;
  for (int j = 0; j < m; j++) if (strcmp(out[j], "The") == 0) the = true;
  CHECK(the, "Teh: no \"The\" among %d suggestions", m);

  Hunspell_destroy(h);
  sc_free(d);
  printf(failures ? "enginetest %s: %d FAILED\n" : "enginetest %s: all passed\n", argv[2], failures);
  return failures != 0;
}
