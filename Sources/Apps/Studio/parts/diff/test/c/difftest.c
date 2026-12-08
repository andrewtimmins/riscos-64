// Copyright 2026 RISC OS Developments Ltd
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.


/* difftest: c.diff on this computer.  The cases diff.h promises (empty
 * texts, a last line with no newline, each hunk accepted or rejected),
 * random texts checked against the longest common subsequence found the
 * slow way, and 50,000 lines inside a second. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "diff.h"

static int failures, checks;

#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static unsigned long seed = 12345;

static unsigned rnd(unsigned n)
{
  seed = seed * 6364136223846793005ul + 1442695040888963407ul;
  return (unsigned)((seed >> 33) % n);
}

/* The hunks are in order and apart, and taking all of them gives B,
 * none of them A.  Returns the lines changed (A's and B's together). */
static size_t check_whole(diff_t *d, const char *a, size_t a_len, const char *b, size_t b_len)
{
  size_t edits = 0, len = 0, a_at = 0, b_at = 0;
  char  *m;

  for (size_t i = 0; i < diff_hunk_count(d); i++) {
    const diff_hunk *h = diff_hunk_at(d, i);

    CHECK(h->a_count + h->b_count > 0);
    CHECK(i == 0 ? h->a_start >= a_at : h->a_start > a_at);
    CHECK(h->a_start - a_at == h->b_start - b_at);
    CHECK(h->a_start + h->a_count <= diff_line_count(d, 0));
    CHECK(h->b_start + h->b_count <= diff_line_count(d, 1));
    a_at = h->a_start + h->a_count;
    b_at = h->b_start + h->b_count;
    edits += h->a_count + h->b_count;
  }
  CHECK(diff_line_count(d, 0) - a_at == diff_line_count(d, 1) - b_at);
  m = diff_merged(d, DIFF_ACCEPTED, &len);
  CHECK(m != NULL && len == b_len && memcmp(m, b, b_len) == 0);
  free(m);
  m = diff_merged(d, DIFF_REJECTED, &len);
  CHECK(m != NULL && len == a_len && memcmp(m, a, a_len) == 0);
  free(m);
  return edits;
}

static diff_t *of(const char *a, const char *b)
{
  diff_t *d = diff_buffers(a, strlen(a), b, strlen(b));

  CHECK(d != NULL);
  check_whole(d, a, strlen(a), b, strlen(b));
  return d;
}

static void hunk_is(diff_t *d, size_t i, size_t as, size_t ac, size_t bs, size_t bc)
{
  const diff_hunk *h = diff_hunk_at(d, i);

  CHECK(h != NULL && h->a_start == as && h->a_count == ac && h->b_start == bs && h->b_count == bc);
}

static void test_edges(void)
{
  diff_t *d;

  d = diff_buffers(NULL, 0, NULL, 0);
  CHECK(d != NULL && diff_hunk_count(d) == 0 && diff_line_count(d, 0) == 0);
  CHECK(!diff_no_final_newline(d, 0));
  diff_free(d);

  d = of("", "one\ntwo\n");
  CHECK(diff_hunk_count(d) == 1);
  hunk_is(d, 0, 0, 0, 0, 2);
  diff_free(d);

  d = of("one\ntwo\n", "");
  CHECK(diff_hunk_count(d) == 1);
  hunk_is(d, 0, 0, 2, 0, 0);
  diff_free(d);

  d = of("same\ntext\n", "same\ntext\n");
  CHECK(diff_hunk_count(d) == 0);
  diff_free(d);

  /* The last line with and without its newline is a change. */
  d = of("a\nb\n", "a\nb");
  CHECK(diff_hunk_count(d) == 1 && diff_no_final_newline(d, 1) && !diff_no_final_newline(d, 0));
  hunk_is(d, 0, 1, 1, 1, 1);
  diff_free(d);

  d = of("a\nb", "a\nb");
  CHECK(diff_hunk_count(d) == 0 && diff_line_count(d, 0) == 2);
  diff_free(d);

  d = of("a\nb", "a\nb\nc");
  CHECK(diff_hunk_count(d) == 1);
  hunk_is(d, 0, 1, 1, 1, 2);
  diff_free(d);

  d = of("x", "");
  hunk_is(d, 0, 0, 1, 0, 0);
  diff_free(d);

  /* Blank lines and a carriage return are lines like any other. */
  d = of("\n\n\n", "\n\n");
  CHECK(diff_hunk_count(d) == 1 && diff_hunk_at(d, 0)->a_count == 1 && diff_hunk_at(d, 0)->b_count == 0);
  diff_free(d);
  d = of("a\r\nb\r\n", "a\nb\r\n");
  CHECK(diff_hunk_count(d) == 1);
  hunk_is(d, 0, 0, 1, 0, 1);
  diff_free(d);
}

static void test_hunks(void)
{
  const char *a = "one\ntwo\nthree\nfour\nfive\nsix\nseven\n";
  const char *b = "one\n2\nthree\nfour\nsix\nseven\neight\n";
  diff_t     *d = of(a, b);
  size_t      len;
  char       *m;

  CHECK(diff_hunk_count(d) == 3);
  hunk_is(d, 0, 1, 1, 1, 1);            /* two -> 2 */
  hunk_is(d, 1, 4, 1, 4, 0);            /* five gone */
  hunk_is(d, 2, 7, 0, 6, 1);            /* eight added */
  CHECK(diff_pending_count(d) == 3);
  CHECK(diff_line(d, 0, 4, &len) == a + 19 && len == 5);
  CHECK(diff_line(d, 0, 7, &len) == NULL && len == 0);

  diff_decide(d, 0, DIFF_ACCEPTED);
  diff_decide(d, 1, DIFF_REJECTED);
  CHECK(diff_pending_count(d) == 1 && diff_decision_at(d, 1) == DIFF_REJECTED);
  m = diff_merged(d, DIFF_REJECTED, &len);
  CHECK(m != NULL && strcmp(m, "one\n2\nthree\nfour\nfive\nsix\nseven\n") == 0 && len == strlen(m));
  free(m);
  m = diff_merged(d, DIFF_ACCEPTED, &len);
  CHECK(m != NULL && strcmp(m, "one\n2\nthree\nfour\nfive\nsix\nseven\neight\n") == 0);
  free(m);
  diff_decide(d, 0, DIFF_REJECTED);
  diff_decide(d, 1, DIFF_ACCEPTED);
  diff_decide(d, 2, DIFF_ACCEPTED);
  m = diff_merged(d, DIFF_REJECTED, &len);
  CHECK(m != NULL && strcmp(m, "one\ntwo\nthree\nfour\nsix\nseven\neight\n") == 0);
  free(m);
  diff_decide_all(d, DIFF_PENDING);
  CHECK(diff_pending_count(d) == 3);
  diff_decide(d, 9, DIFF_ACCEPTED);     /* no such hunk: nothing */
  diff_free(d);
}

/* Random texts of a few different lines: a correct script, and as short
 * as the longest common subsequence says it can be. */
static void test_random(void)
{
  for (int round = 0; round < 3000; round++) {
    char     a[400], b[400];
    int      la[64], lb[64], na = (int)rnd(40), nb = (int)rnd(40), lcs[65][65];
    unsigned letters = 2 + rnd(6);
    size_t   al = 0, bl = 0, edits;
    diff_t  *d;

    for (int i = 0; i < na; i++)
      al += (size_t)sprintf(a + al, "line %d\n", la[i] = (int)rnd(letters));
    for (int i = 0; i < nb; i++)
      bl += (size_t)sprintf(b + bl, "line %d\n", lb[i] = (int)rnd(letters + (round & 1)));
    if (na > 0 && rnd(4) == 0)
      a[--al] = 0;
    if (nb > 0 && rnd(4) == 0)
      b[--bl] = 0;
    /* A last line without its newline matches nothing with one. */
    if (al > 0 && a[al - 1] != '\n')
      la[na - 1] = 100;
    if (bl > 0 && b[bl - 1] != '\n')
      lb[nb - 1] = lb[nb - 1] + 200;
    if (al > 0 && a[al - 1] != '\n' && bl > 0 && b[bl - 1] != '\n' &&
        strcmp(strrchr(a, 'e'), strrchr(b, 'e')) == 0)
      la[na - 1] = lb[nb - 1];
    for (int i = 0; i <= na; i++) {
      for (int j = 0; j <= nb; j++) {
        if (i == 0 || j == 0)
          lcs[i][j] = 0;
        else if (la[i - 1] == lb[j - 1])
          lcs[i][j] = lcs[i - 1][j - 1] + 1;
        else
          lcs[i][j] = lcs[i - 1][j] > lcs[i][j - 1] ? lcs[i - 1][j] : lcs[i][j - 1];
      }
    }
    d = diff_buffers(a, al, b, bl);
    CHECK(d != NULL);
    edits = check_whole(d, a, al, b, bl);
    CHECK(edits == (size_t)(na + nb - 2 * lcs[na][nb]));
    diff_free(d);
  }
}

static void test_files(const char *work)
{
  char    an[512], bn[512];
  FILE   *f;
  diff_t *d;

  snprintf(an, sizeof an, "%s/difftest-a", work);
  snprintf(bn, sizeof bn, "%s/difftest-b", work);
  f = fopen(an, "wb");
  fputs("int main(void)\n{\n  return 0;\n}\n", f);
  fclose(f);
  f = fopen(bn, "wb");
  fputs("int main(void)\n{\n  puts(\"hello\");\n  return 0;\n}", f);
  fclose(f);
  d = diff_files(an, bn);
  CHECK(d != NULL && diff_hunk_count(d) == 2);
  if (d != NULL) {
    hunk_is(d, 0, 2, 0, 2, 1);
    hunk_is(d, 1, 3, 1, 4, 1);
    diff_free(d);
  }
  CHECK(diff_files(an, "/no/such/file") == NULL);
  remove(an);
  remove(bn);
}

/* 50,000 lines each way must take under a second, however alike. */
static char *big(int lines, int kind, unsigned edit_every, size_t *len)
{
  char  *t = malloc((size_t)lines * 48 + 1);
  size_t at = 0;

  for (int i = 0; i < lines; i++) {
    switch (kind) {
      case 0:                           /* a source file, edited here and there */
        if (edit_every != 0 && rnd(edit_every) == 0) {
          int what = (int)rnd(3);
          if (what == 0)
            continue;
          at += (size_t)sprintf(t + at, "  changed_%u(%d);\n", rnd(1000000), i);
          if (what == 1)
            break;
        }
        at += (size_t)sprintf(t + at, i % 7 == 0 ? "}\n" : i % 7 == 1 ? "\n" : "  call_%d(a, b, c);\n", i);
        break;
      case 1:                           /* nothing like the other */
        at += (size_t)sprintf(t + at, "%s %d %u\n", edit_every ? "left" : "right", i, rnd(1000000));
        break;
      case 2:                           /* the same few lines in another order */
        at += (size_t)sprintf(t + at, "word %u\n", rnd(edit_every));
        break;
      default:                          /* the same lines, each once, shuffled far */
        at += (size_t)sprintf(t + at, "n %u\n", (unsigned)(((unsigned long)i * (edit_every | 1)) % (unsigned)lines));
        break;
    }
  }
  *len = at;
  return t;
}

static void timed(const char *what, int kind, unsigned pa, unsigned pb)
{
  size_t          al, bl, edits;
  char           *a, *b;
  diff_t         *d;
  struct timespec t0, t1;
  double          s;

  seed = 99;
  a = big(50000, kind, pa, &al);
  seed = kind == 0 ? 99 : 7;
  b = big(50000, kind, pb, &bl);
  clock_gettime(CLOCK_MONOTONIC, &t0);
  d = diff_buffers(a, al, b, bl);
  clock_gettime(CLOCK_MONOTONIC, &t1);
  s = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) / 1e9;
  CHECK(d != NULL);
  edits = check_whole(d, a, al, b, bl);
  printf("  50,000 lines, %-28s %6.3f s  %zu hunks, %zu lines changed\n", what, s, diff_hunk_count(d), edits);
  CHECK(s < 1.0);
  diff_free(d);
  free(a);
  free(b);
}

int main(int argc, char **argv)
{
  test_edges();
  test_hunks();
  test_random();
  test_files(argc > 1 ? argv[1] : ".");
  timed("one line in 100 edited:", 0, 0, 100);
  timed("one line in 3 edited:", 0, 0, 3);
  timed("nothing in common:", 1, 1, 0);
  timed("40 different lines, shuffled:", 2, 40, 40);
  timed("5,000 different, shuffled:", 2, 5000, 5000);
  timed("each line once, reordered:", 3, 7919, 104729);
  printf("difftest: %d checks, %d failed\n", checks, failures);
  return failures != 0;
}
