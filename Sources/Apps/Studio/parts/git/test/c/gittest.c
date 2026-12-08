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


/* gittest: git.h on this computer.
 *
 *   gittest replay <recorded>           the requests answered from files
 *                                       of git's output recorded earlier,
 *                                       with the worker thread and without
 *   gittest record <recorded> <folder>  the same requests put to this
 *                                       computer's git in <folder> (made
 *                                       by test/scenario), each answer
 *                                       saved for replay
 *   gittest live <folder>               the same, nothing saved
 *
 * The checks are the same in all three, so what is recorded is known to
 * be what the parsers were written for, and a new git can be tried by
 * running "live" against it. */

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "git.h"

static int failures, checks;

#define LIT(s) s, sizeof s - 1
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* --- names ----------------------------------------------------------------- */

static bool posix_is(const char *riscos, const char *want)
{
  char b[256];
  return git_name_to_posix(riscos, b, sizeof b) ? want != NULL && strcmp(b, want) == 0 : want == NULL;
}

static bool riscos_is(const char *posix, const char *want)
{
  char b[256];
  return git_name_to_riscos(posix, b, sizeof b) ? want != NULL && strcmp(b, want) == 0 : want == NULL;
}

static void test_names(void)
{
  char b[64], small[8];

  CHECK(git_name_swap("src/main.c", b, sizeof b) && strcmp(b, "src.main/c") == 0);
  CHECK(git_name_swap("Sources.c.main", b, sizeof b) && strcmp(b, "Sources/c/main") == 0);
  CHECK(git_name_swap("", b, sizeof b) && b[0] == 0);
  CHECK(!git_name_swap("too long for it", small, sizeof small));

  CHECK(posix_is("ADFS::HardDisc.$.Work.proj.c.main", "/ADFS/HardDisc/Work/proj/c/main"));
  CHECK(posix_is("ADFS::HardDisc.$.src.main/c", "/ADFS/HardDisc/src/main.c"));
  CHECK(posix_is("ADFS::HardDisc.$", "/ADFS/HardDisc"));
  CHECK(posix_is("RAM::RamDisc0.$.a", "/RAM/RamDisc0/a"));
  CHECK(posix_is("Resources:$.Apps.!Studio", "/Resources/Apps/!Studio"));
  CHECK(posix_is("Resources:$", "/Resources"));
  CHECK(posix_is("SDFS::Card 1.$./git.config", "/SDFS/Card 1/.git/config"));
  CHECK(posix_is("c.main", NULL));                  /* not whole */
  CHECK(posix_is("<Obey$Dir>.c.main", NULL));
  CHECK(posix_is("ADFS::HardDisc.@.x", NULL));
  CHECK(posix_is("ADFS::HardDisc", NULL));
  CHECK(posix_is("ADFS::HardDisc.$x", NULL));
  CHECK(!git_name_to_posix("ADFS::HardDisc.$.long", small, sizeof small));

  CHECK(riscos_is("/ADFS/HardDisc/Work/proj/c/main", "ADFS::HardDisc.$.Work.proj.c.main"));
  CHECK(riscos_is("/ADFS/HardDisc/src/main.c", "ADFS::HardDisc.$.src.main/c"));
  CHECK(riscos_is("/ADFS/HardDisc", "ADFS::HardDisc.$"));
  CHECK(riscos_is("/ADFS/HardDisc/", "ADFS::HardDisc.$"));
  CHECK(riscos_is("/ADFS//HardDisc//a/", "ADFS::HardDisc.$.a"));
  CHECK(riscos_is("/Resources/Apps/!Studio", "Resources:$.Apps.!Studio"));
  CHECK(riscos_is("/resources", "resources:$"));
  CHECK(riscos_is("/ADFS", NULL));                  /* no disc */
  CHECK(riscos_is("relative/name", NULL));
  CHECK(riscos_is("/", NULL));
  CHECK(!git_name_to_riscos("/ADFS/HardDisc/long", small, sizeof small));
  git_name_no_disc("Boot");
  CHECK(riscos_is("/Boot/Library", "Boot:$.Library"));
}

/* --- the parsers, on cases the scenario does not make ----------------------- */

static void test_parsers(void)
{
  static const char st[] =
    "# branch.oid (initial)\0# branch.head (detached)\0"
    "2 RM N... 100644 100644 100644 1111 2222 R087 new dir/b c.txt\0old.txt\0"
    "1 T. N... 100644 120000 120000 1111 2222 link\0"
    "1 AD N... 000000 100644 000000 0000 2222 added then gone\0"
    "2 C. N... 100644 100644 100644 1111 2222 C100 copy.c\0orig.c\0"
    "! build/\0";
  static const char df[] =
    "diff --git a/old.txt b/new dir/b c.txt\n"
    "similarity index 87%\n"
    "rename from old.txt\n"
    "rename to new dir/b c.txt\n"
    "index 1111..2222 100644\n"
    "--- a/old.txt\n"
    "+++ b/new dir/b c.txt\t\n"
    "@@ -3,2 +3 @@ heading\n"
    "--- a/looks like a header\n"
    "-+++ b/so does this\n"
    "+@@ -1 +1 @@ and this\n"
    "@@ -10,0 +10,3 @@\n"
    "+one\n+two\n+three\n"
    "diff --git a/mode b/mode\n"
    "old mode 100644\n"
    "new mode 100755\n"
    "diff --git \"a/tab\\there\" \"b/tab\\there\"\n"
    "--- \"a/tab\\there\"\n"
    "+++ \"b/tab\\there\"\n"
    "@@ -0,0 +1 @@\n"
    "+x\n"
    "diff --git a/caf\\303\\251 b/caf\\303\\251\n"
    "new file mode 100644\n"
    "--- /dev/null\n"
    "+++ \"b/caf\\303\\251\"\n"
    "@@ -0,0 +1,2 @@\n"
    "+a\n+b\n";
  git_status       *s = git_parse_status(st, sizeof st - 1);
  git_changes      *c = git_parse_diff(df, sizeof df - 1);
  git_branches     *b;
  git_log          *l;
  git_commit       *k;
  const git_file   *f;

  CHECK(s != NULL && s->count == 5 && s->branch == NULL && s->upstream == NULL && s->head[0] == 0);
  if (s != NULL && s->count == 5) {
    f = git_status_find(s, "new dir/b c.txt");
    CHECK(f != NULL && f->state == GIT_FILE_RENAMED && f->staged && f->unstaged &&
          f->old_name != NULL && strcmp(f->old_name, "old.txt") == 0);
    f = git_status_find(s, "link");
    CHECK(f != NULL && f->state == GIT_FILE_TYPE_CHANGED && f->staged && !f->unstaged);
    f = git_status_find(s, "added then gone");
    CHECK(f != NULL && f->state == GIT_FILE_DELETED);
    f = git_status_find(s, "copy.c");
    CHECK(f != NULL && f->state == GIT_FILE_COPIED && strcmp(f->old_name, "orig.c") == 0);
    f = git_status_find(s, "build");
    CHECK(f != NULL && f->state == GIT_FILE_IGNORED && f->folder && !f->staged && !f->unstaged);
    CHECK(git_status_find(s, "nothing") == NULL);
  }
  git_status_free(s);
  s = git_parse_status(LIT(""));
  CHECK(s != NULL && s->count == 0);
  git_status_free(s);
  CHECK(git_parse_status(LIT("fatal: not a git repository")) == NULL);
  CHECK(git_parse_status(LIT("1 .M N... 1 2 3 4\0")) == NULL);    /* cut short */
  CHECK(git_parse_status(LIT("2 R. N... 1 2 3 4 5 R100 name\0")) == NULL);   /* no old name */

  CHECK(c != NULL && c->count == 4);
  if (c != NULL && c->count == 4) {
    const git_file_changes *fc = git_changes_find(c, "new dir/b c.txt");

    CHECK(fc != NULL && fc->old_name != NULL && strcmp(fc->old_name, "old.txt") == 0 && fc->count == 2);
    if (fc != NULL && fc->count == 2) {
      CHECK(fc->lines[0].kind == GIT_LINES_MODIFIED && fc->lines[0].first == 3 && fc->lines[0].count == 1 &&
            fc->lines[0].old_first == 3 && fc->lines[0].old_count == 2);
      CHECK(fc->lines[1].kind == GIT_LINES_ADDED && fc->lines[1].first == 10 && fc->lines[1].count == 3);
    }
    fc = git_changes_find(c, "mode");
    CHECK(fc != NULL && fc->count == 0 && !fc->binary);
    fc = git_changes_find(c, "tab\there");
    CHECK(fc != NULL && fc->count == 1 && fc->lines[0].kind == GIT_LINES_ADDED && fc->lines[0].first == 1);
    fc = git_changes_find(c, "caf\303\251");
    CHECK(fc != NULL && fc->count == 1 && fc->lines[0].count == 2);
  }
  git_changes_free(c);
  c = git_parse_diff(LIT(""));
  CHECK(c != NULL && c->count == 0);
  git_changes_free(c);
  CHECK(git_parse_diff(LIT("diff --git a/x b/x\n--- a/x\n+++ b/x\n@@ -1,x +1 @@\n")) == NULL);

  b = git_parse_branches(LIT("*\t(HEAD detached at 1234abc)\t1234abc\t\n \tmain\t1234abc\torigin/main\n"));
  CHECK(b != NULL && b->count == 1 && b->current == -1 && strcmp(b->branches[0].upstream, "origin/main") == 0);
  git_branches_free(b);
  CHECK(git_parse_branches(LIT("* main\n")) == NULL);

  l = git_parse_log(LIT(""));
  CHECK(l != NULL && l->count == 0);
  git_log_free(l);
  CHECK(git_parse_log(LIT("abc\x1f" "A\x1f" "a@b\x1f" "12")) == NULL);

  k = git_parse_commit(LIT("[main (root-commit) 1a2b3c4] First: with [brackets]\n 1 file changed\n"));
  CHECK(k != NULL && k->root && strcmp(k->branch, "main") == 0 && strcmp(k->hash, "1a2b3c4") == 0 &&
        strcmp(k->subject, "First: with [brackets]") == 0);
  git_commit_free(k);
  k = git_parse_commit(LIT("[detached HEAD 99aa00b] Loose\n"));
  CHECK(k != NULL && !k->root && k->branch == NULL && strcmp(k->hash, "99aa00b") == 0);
  git_commit_free(k);
  CHECK(git_parse_commit(LIT("nothing to commit\n")) == NULL);
}

/* --- the runners ----------------------------------------------------------- */

static enum { REPLAY, RECORD, LIVE } mode;
static const char *recorded;            /* the folder of recordings */
static char        folder[4096];        /* the scenario's, RECORD and LIVE */
static int         sequence;            /* the request's number in the run */

typedef struct {
  int   number;
  void *inner;                          /* the system runner's */
} test_run;

static FILE *recording(int number, const char *what, const char *how)
{
  char name[768];

  snprintf(name, sizeof name, "%s/%02d.%s", recorded, number, what);
  return fopen(name, how);
}

static char *slurp(int number, const char *what, size_t *len)
{
  FILE  *f = recording(number, what, "rb");
  char  *text = malloc(1 << 20);
  size_t got = 0;

  if (f != NULL) {
    got = fread(text, 1, (1 << 20) - 1, f);
    fclose(f);
  } else {
    printf("FAIL: no recording %02d.%s\n", number, what);
    failures++;
  }
  text[got] = 0;
  if (len != NULL)
    *len = got;
  return text;
}

/* The words after "-C <top>", one to a line: the same for any folder. */
static char *words_of(const char *const *argv)
{
  char  *text = malloc(8192);
  size_t at = 0;

  for (int i = 0; argv[i] != NULL; i++)
    if (i != 5)
      at += (size_t)snprintf(text + at, 8192 - at, "%s\n", argv[i]);
  text[at] = 0;
  return text;
}

static bool test_available(git_runner *r)
{
  (void)r;
  return true;
}

static void *test_start(git_runner *r, const char *const *argv)
{
  test_run *run = calloc(1, sizeof *run);
  char     *words = words_of(argv);

  (void)r;
  run->number = ++sequence;
  CHECK(strcmp(argv[0], "git") == 0 && strcmp(argv[4], "-C") == 0);
  if (mode == REPLAY) {
    /* What is asked now must be what was asked when it was recorded. */
    char *then = slurp(run->number, "argv", NULL);
    CHECK(strcmp(then, words) == 0);
    if (strcmp(then, words) != 0)
      printf("  request %d asked:\n%s  recorded:\n%s", run->number, words, then);
    free(then);
  } else {
    git_runner *sys = git_system_runner();

    if (mode == RECORD) {
      FILE *f = recording(run->number, "argv", "wb");
      fputs(words, f);
      fclose(f);
    }
    run->inner = sys->start(sys, argv);
    CHECK(run->inner != NULL);
  }
  free(words);
  return run;
}

static void test_wait(git_runner *r, void *handle)
{
  test_run *run = handle;

  (void)r;
  if (mode == REPLAY)
    usleep(2000);                       /* long enough for a poll to find it not ended */
  else
    git_system_runner()->wait(git_system_runner(), run->inner);
}

static int test_finish(git_runner *r, void *handle, char **out, size_t *out_len, char **err)
{
  test_run *run = handle;
  int       code = -1;

  (void)r;
  if (mode == REPLAY) {
    char *c = slurp(run->number, "code", NULL);
    code = atoi(c);
    free(c);
    *out = slurp(run->number, "out", out_len);
    *err = slurp(run->number, "err", NULL);
  } else {
    code = git_system_runner()->finish(git_system_runner(), run->inner, out, out_len, err);
    if (mode == RECORD) {
      FILE *f = recording(run->number, "out", "wb");
      fwrite(*out, 1, *out_len, f);
      fclose(f);
      f = recording(run->number, "err", "wb");
      fputs(*err, f);
      fclose(f);
      f = recording(run->number, "code", "wb");
      fprintf(f, "%d\n", code);
      fclose(f);
    }
  }
  free(run);
  return code;
}

static git_runner test_runner = { test_available, test_start, test_wait, test_finish, NULL };

/* In replay there are no folders: these names "have a .git". */
static bool pretend_exists(const char *name)
{
  return strcmp(name, "/ADFS/HardDisc/Work/proj/.git") == 0 || strcmp(name, "/ADFS/HardDisc/Work/conflict/.git") == 0;
}

/* --- the requests ---------------------------------------------------------- */

static git_result *got;
static int         answers;
static git_repo   *answered_for;

static void keep(git_repo *repo, git_result *result, void *handle)
{
  CHECK(handle == (void *)&answers);
  answered_for = repo;
  git_result_free(got);
  got = result;
  git_result_keep(result);
  answers++;
}

/* Polls until everything asked has been answered; the last answer is in got. */
static git_result *wait_all(void)
{
  int polls = 0;

  CHECK(git_busy());
  CHECK(*git_pollword() != 0);
  while (git_poll()) {
    usleep(200);
    polls++;
  }
  CHECK(!git_busy());
  (void)polls;
  return got;
}

#define ASK(call) do { int before = answers; CHECK(call); r = wait_all(); CHECK(answers == before + 1); } while (0)

static bool lines_are(const git_file_changes *f, size_t i, git_lines_kind kind, size_t first, size_t count,
                      size_t old_first, size_t old_count)
{
  return f != NULL && i < f->count && f->lines[i].kind == kind && f->lines[i].first == first &&
         f->lines[i].count == count && f->lines[i].old_first == old_first && f->lines[i].old_count == old_count;
}

static void test_requests(bool threaded)
{
  git_repo               *repo, *conflict;
  git_result             *r;
  const git_file         *f;
  const git_file_changes *fc;
  char                    name[5000], top[5000];
  const char             *two[2] = { "Sources/c/main", "untracked.txt" };
  const char             *one[1] = { "untracked.txt" };

  sequence = 0;
  answers = 0;
  git_use_runner(&test_runner, threaded);
  CHECK(git_available());
  if (mode == REPLAY) {
    git_find_with(pretend_exists);
    repo = git_open("ADFS::HardDisc.$.Work.proj.Sources.c.main");
    CHECK(repo != NULL && strcmp(git_top(repo), "/ADFS/HardDisc/Work/proj") == 0);
    CHECK(repo != NULL && strcmp(git_top_riscos(repo), "ADFS::HardDisc.$.Work.proj") == 0);
    CHECK(git_open("ADFS::HardDisc.$.Elsewhere.c.main") == NULL);
    CHECK(git_open("c.main") == NULL);
    CHECK(git_riscos_name(repo, "src/main.c", name, sizeof name) &&
          strcmp(name, "ADFS::HardDisc.$.Work.proj.src.main/c") == 0);
    CHECK(git_riscos_name(repo, "", name, sizeof name) && strcmp(name, "ADFS::HardDisc.$.Work.proj") == 0);
    CHECK(git_relative_name(repo, "ADFS::HardDisc.$.Work.proj.src.main/c", name, sizeof name) &&
          strcmp(name, "src/main.c") == 0);
    CHECK(git_relative_name(repo, "ADFS::HardDisc.$.Work.proj", name, sizeof name) && name[0] == 0);
    CHECK(!git_relative_name(repo, "ADFS::HardDisc.$.Work.project.x", name, sizeof name));
    CHECK(!git_relative_name(repo, "ADFS::HardDisc.$.Work", name, sizeof name));
    conflict = git_open("ADFS::HardDisc.$.Work.conflict");
  } else {
    git_find_with(NULL);
    snprintf(name, sizeof name, "%s/proj/Sources/c/main", folder);
    snprintf(top, sizeof top, "%s/proj", folder);
    repo = git_open_posix(name);
    CHECK(repo != NULL && strcmp(git_top(repo), top) == 0);
    snprintf(name, sizeof name, "%s/conflict", folder);
    conflict = git_open_posix(name);
    CHECK(git_open_posix("/") == NULL);
  }
  CHECK(conflict != NULL);
  if (repo == NULL || conflict == NULL)
    return;

  /* The sidebar. */
  ASK(git_request_status(repo, keep, &answers));
  CHECK(r->request == GIT_STATUS && r->error == GIT_OK && r->exit_code == 0 && r->status != NULL && r->message[0] == 0);
  CHECK(answered_for == repo);
  if (r->status != NULL) {
    const git_status *s = r->status;

    CHECK(s->count == 11 && strcmp(s->branch, "main") == 0 && strcmp(s->upstream, "origin/main") == 0);
    CHECK(strlen(s->head) == 40 && s->ahead == 1 && s->behind == 0);
    f = git_status_find(s, "Sources/c/main");
    CHECK(f != NULL && f->state == GIT_FILE_MODIFIED && !f->staged && f->unstaged && f->index == '.' && f->worktree == 'M');
    f = git_status_find(s, "src/main.c");
    CHECK(f != NULL && f->state == GIT_FILE_MODIFIED && f->staged && f->unstaged);
    f = git_status_find(s, "new.c");
    CHECK(f != NULL && f->state == GIT_FILE_ADDED && f->staged && !f->unstaged);
    f = git_status_find(s, "gone.txt");
    CHECK(f != NULL && f->state == GIT_FILE_DELETED && !f->staged && f->unstaged);
    f = git_status_find(s, "new name.txt");
    CHECK(f != NULL && f->state == GIT_FILE_RENAMED && f->old_name != NULL && strcmp(f->old_name, "old name.txt") == 0);
    f = git_status_find(s, "untracked.txt");
    CHECK(f != NULL && f->state == GIT_FILE_UNTRACKED && !f->staged && f->unstaged && !f->folder);
    f = git_status_find(s, "notes");
    CHECK(f != NULL && f->state == GIT_FILE_UNTRACKED && f->folder);
    CHECK(git_status_find(s, "caf\303\251.txt") != NULL && git_status_find(s, "q\"uote.txt") != NULL);
    CHECK(git_status_find(s, "ReadMe") == NULL);
  }

  /* The margin of one file. */
  ASK(git_request_diff(repo, GIT_DIFF_UNSTAGED, "Sources/c/main", keep, &answers));
  CHECK(r->error == GIT_OK && r->changes != NULL && r->changes->count == 1);
  fc = git_changes_find(r->changes, "Sources/c/main");
  CHECK(fc != NULL && fc->count == 3 && !fc->binary && fc->old_name == NULL);
  CHECK(lines_are(fc, 0, GIT_LINES_MODIFIED, 2, 1, 2, 1));
  CHECK(lines_are(fc, 1, GIT_LINES_ADDED, 6, 2, 5, 0));
  CHECK(lines_are(fc, 2, GIT_LINES_DELETED, 9, 0, 8, 1));

  /* Every file's. */
  ASK(git_request_diff(repo, GIT_DIFF_UNSTAGED, NULL, keep, &answers));
  CHECK(r->error == GIT_OK && r->changes != NULL && r->changes->count == 7);
  fc = git_changes_find(r->changes, "bin.dat");
  CHECK(fc != NULL && fc->binary && fc->count == 0);
  fc = git_changes_find(r->changes, "gone.txt");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_DELETED, 0, 0, 1, 1));
  fc = git_changes_find(r->changes, "q\"uote.txt");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_MODIFIED, 1, 1, 1, 1));
  fc = git_changes_find(r->changes, "caf\303\251.txt");
  CHECK(fc != NULL && fc->count == 1);
  fc = git_changes_find(r->changes, "nonl.txt");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_MODIFIED, 1, 1, 1, 1));
  fc = git_changes_find(r->changes, "src/main.c");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_MODIFIED, 6, 1, 6, 1));
  CHECK(git_changes_find(r->changes, "new.c") == NULL);

  ASK(git_request_diff(repo, GIT_DIFF_STAGED, NULL, keep, &answers));
  CHECK(r->error == GIT_OK && r->changes != NULL && r->changes->count == 3);
  fc = git_changes_find(r->changes, "new.c");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_ADDED, 1, 1, 0, 0));
  fc = git_changes_find(r->changes, "new name.txt");
  CHECK(fc != NULL && fc->count == 0 && fc->old_name != NULL && strcmp(fc->old_name, "old name.txt") == 0);
  fc = git_changes_find(r->changes, "src/main.c");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_ADDED, 5, 1, 4, 0));

  ASK(git_request_diff(repo, GIT_DIFF_HEAD, "src/main.c", keep, &answers));
  fc = git_changes_find(r->changes, "src/main.c");
  CHECK(fc != NULL && fc->count == 1 && lines_are(fc, 0, GIT_LINES_MODIFIED, 5, 2, 5, 1));

  /* Branches and history. */
  ASK(git_request_branches(repo, keep, &answers));
  CHECK(r->error == GIT_OK && r->branches != NULL && r->branches->count == 2 && r->branches->current == 1);
  if (r->branches != NULL && r->branches->count == 2) {
    const git_branch *b = r->branches->branches;
    CHECK(strcmp(b[0].name, "feature") == 0 && !b[0].current && b[0].upstream == NULL && strlen(b[0].head) >= 7);
    CHECK(strcmp(b[1].name, "main") == 0 && b[1].current && strcmp(b[1].upstream, "origin/main") == 0);
  }

  ASK(git_request_log(repo, 10, NULL, keep, &answers));
  CHECK(r->error == GIT_OK && r->log != NULL && r->log->count == 2);
  if (r->log != NULL && r->log->count == 2) {
    const git_commit *c = r->log->commits;
    CHECK(strcmp(c[0].subject, "Second commit: the ReadMe") == 0 && strcmp(c[1].subject, "First commit") == 0);
    CHECK(strlen(c[0].hash) == 40 && strcmp(c[0].author, "Test Author") == 0 && strcmp(c[0].email, "author@example.org") == 0);
    CHECK(c[0].time == 1796729400 && c[1].time == 1796724000);
  }
  ASK(git_request_log(repo, 10, "Sources/c/main", keep, &answers));
  CHECK(r->error == GIT_OK && r->log != NULL && r->log->count == 1);

  /* The old side of the diff view. */
  ASK(git_request_show(repo, "HEAD", "Sources/c/main", keep, &answers));
  CHECK(r->error == GIT_OK && r->text != NULL && r->text_len == 71 && memcmp(r->text, "line 1\nline 2\n", 14) == 0);
  ASK(git_request_show(repo, NULL, "src/main.c", keep, &answers));
  CHECK(r->error == GIT_OK && r->text != NULL && strstr(r->text, "puts(\"staged\");\n  return 0;") != NULL);
  ASK(git_request_show(repo, "HEAD", "no/such/file", keep, &answers));
  CHECK(r->error == GIT_FAILED && r->exit_code != 0 && r->text == NULL && r->message[0] != 0);

  /* Staging; several asked at once are answered in order. */
  {
    int before = answers;

    CHECK(git_request_stage(repo, two, 2, keep, &answers));
    CHECK(git_request_unstage(repo, one, 1, keep, &answers));
    CHECK(git_request_status(repo, keep, &answers));
    CHECK(!git_request_stage(repo, two, 0, keep, &answers));
    r = wait_all();
    CHECK(answers == before + 3 && r->request == GIT_STATUS && r->status != NULL);
  }
  f = git_status_find(r->status, "Sources/c/main");
  CHECK(f != NULL && f->staged && !f->unstaged && f->index == 'M');
  f = git_status_find(r->status, "untracked.txt");
  CHECK(f != NULL && f->state == GIT_FILE_UNTRACKED && !f->staged);

  /* Committing. */
  ASK(git_request_commit(repo, "Third commit: \"quoted\" and $HOME; a second word", keep, &answers));
  CHECK(r->error == GIT_OK && r->commit != NULL);
  if (r->commit != NULL)
    CHECK(strcmp(r->commit->branch, "main") == 0 && !r->commit->root && strlen(r->commit->hash) >= 7 &&
          strcmp(r->commit->subject, "Third commit: \"quoted\" and $HOME; a second word") == 0);
  ASK(git_request_commit(repo, "Nothing staged", keep, &answers));
  CHECK(r->error == GIT_FAILED && r->exit_code == 1 && r->commit == NULL && strstr(r->message, "no changes added") != NULL);
  ASK(git_request_log(repo, 1, NULL, keep, &answers));
  CHECK(r->log != NULL && r->log->count == 1 && strncmp(r->log->commits[0].subject, "Third commit", 12) == 0);

  /* Branches. */
  ASK(git_request_checkout(repo, "topic", true, keep, &answers));
  CHECK(r->request == GIT_CHECKOUT && r->error == GIT_OK);
  ASK(git_request_branches(repo, keep, &answers));
  CHECK(r->branches != NULL && r->branches->count == 3 && r->branches->current == 2 &&
        strcmp(r->branches->branches[2].name, "topic") == 0);
  ASK(git_request_checkout(repo, "no-such-branch", false, keep, &answers));
  CHECK(r->error == GIT_FAILED && strstr(r->message, "no-such-branch") != NULL);
  ASK(git_request_checkout(repo, "main", false, keep, &answers));
  CHECK(r->error == GIT_OK);
  CHECK(!git_request_checkout(repo, "--force", false, keep, &answers));
  CHECK(!git_request_checkout(repo, "", false, keep, &answers));

  /* A merge stopped at a conflict. */
  ASK(git_request_status(conflict, keep, &answers));
  CHECK(answered_for == conflict && r->status != NULL && r->status->count == 1);
  f = git_status_find(r->status, "both.txt");
  CHECK(f != NULL && f->state == GIT_FILE_CONFLICTED && f->index == 'U' && f->worktree == 'U');
  ASK(git_request_diff(conflict, GIT_DIFF_UNSTAGED, NULL, keep, &answers));
  CHECK(r->error == GIT_OK && r->changes != NULL && r->changes->count == 1);
  fc = git_changes_find(r->changes, "both.txt");
  CHECK(fc != NULL && fc->count == 0);

  /* A repository closed with one request running and one waiting: neither
   * is answered, and the next repository's is.  (With no worker nothing
   * is left running by a poll, so there both are waiting, and the
   * recording of the one that would have run is passed over.) */
  {
    int before = answers;

    CHECK(git_request_status(conflict, keep, &answers));
    if (threaded)
      CHECK(git_poll());                /* started, not ended */
    else
      sequence++;
    CHECK(git_request_branches(conflict, keep, &answers));
    git_close(conflict);
    CHECK(git_request_branches(repo, keep, &answers));
    r = wait_all();
    CHECK(answers == before + 1 && r->request == GIT_BRANCHES && answered_for == repo);
  }

  /* Shut down with one running and one waiting: neither answered. */
  {
    int before = answers;

    CHECK(git_request_status(repo, keep, &answers));
    CHECK(git_request_status(repo, keep, &answers));
    if (threaded)
      CHECK(git_poll());
    git_shutdown();
    CHECK(!git_busy() && answers == before && !git_poll());
  }
  git_close(repo);
  git_result_free(got);
  got = NULL;
}

/* --- no git ---------------------------------------------------------------- */

static bool never(git_runner *r)
{
  (void)r;
  return false;
}

static void *must_not_start(git_runner *r, const char *const *argv)
{
  (void)r;
  (void)argv;
  CHECK(!"started with no git");
  return NULL;
}

static void test_unavailable(void)
{
  static git_runner none = { never, must_not_start, NULL, NULL, NULL };
  git_repo         *repo;
  git_result       *r;

  git_use_runner(&none, true);
  git_find_with(pretend_exists);
  CHECK(!git_available());
  repo = git_open("ADFS::HardDisc.$.Work.proj");        /* found without git */
  CHECK(repo != NULL);
  answers = 0;
  ASK(git_request_status(repo, keep, &answers));
  CHECK(r->error == GIT_UNAVAILABLE && r->status == NULL && r->message != NULL && r->message[0] == 0);
  git_close(repo);
  git_shutdown();
  git_result_free(got);
  got = NULL;

  /* The system's runner, told of a git that is not there. */
  git_use_runner(NULL, true);
  git_system_binary("/no/such/place/git");
  CHECK(!git_available());
  git_system_binary(NULL);
}

int main(int argc, char **argv)
{
  mode = argc > 1 && strcmp(argv[1], "record") == 0 ? RECORD : argc > 1 && strcmp(argv[1], "live") == 0 ? LIVE : REPLAY;
  if (argc < (mode == RECORD ? 4 : 3)) {
    fprintf(stderr, "gittest replay <recorded> | record <recorded> <folder> | live <folder>\n");
    return 2;
  }
  if (mode != LIVE)
    recorded = argv[2];
  if (mode != REPLAY) {
    if (realpath(argv[mode == RECORD ? 3 : 2], folder) == NULL)
      return 2;
    /* The scenario's git, whatever this user's own settings are. */
    setenv("GIT_CONFIG_GLOBAL", "/dev/null", 1);
    setenv("GIT_CONFIG_NOSYSTEM", "1", 1);
    setenv("GIT_AUTHOR_NAME", "Test Author", 1);
    setenv("GIT_AUTHOR_EMAIL", "author@example.org", 1);
    setenv("GIT_COMMITTER_NAME", "Test Author", 1);
    setenv("GIT_COMMITTER_EMAIL", "author@example.org", 1);
    setenv("GIT_AUTHOR_DATE", "2026-12-08T12:00:00Z", 1);
    setenv("GIT_COMMITTER_DATE", "2026-12-08T12:00:00Z", 1);
  }
  test_names();
  test_parsers();
  if (mode == REPLAY) {
    test_requests(true);
    test_requests(false);
    test_unavailable();
  } else {
    test_requests(true);
  }
  printf("gittest %s: %d checks, %d failed\n", mode == REPLAY ? "replay" : mode == RECORD ? "record" : "live", checks, failures);
  return failures != 0;
}
