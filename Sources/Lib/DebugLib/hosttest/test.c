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

/* test.c: DebugLib's host tests (gmake hosttest).
 *
 *   test static <image> <prog.c>   the DWARF reader on an image built by
 *                                  any of the compilers: lines, functions,
 *                                  types, globals
 *   test live <image> <prog.c>     the whole engine against QEMU's user-mode
 *                                  GDB stub running the image: breakpoints,
 *                                  stepping, a structure, the stack, a
 *                                  watchpoint, changing a value, and a
 *                                  crash looked at post-mortem
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef DL_HOST
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "debuglib.h"

static int failures, checks;

#define CHECK(cond, ...)                                     \
  do {                                                       \
    checks++;                                                \
    if (!(cond)) {                                           \
      failures++;                                            \
      printf("FAIL %s:%d: ", __FILE__, __LINE__);            \
      printf(__VA_ARGS__);                                   \
      printf("\n");                                          \
    }                                                        \
  } while (0)

static const char *source;
static const char *remote_at;           /* test remote: host:port of a *GDBServer */
static const char *remote_program;      /* and the program's name there */
static bool        optimised;                /* not -O0: things are folded and moved */

/* The line holding "MARK <name>" in the program's source. */
static unsigned mark(const char *name)
{
  FILE    *f = dl_fopen(source);
  char     line[512], want[80];
  unsigned n = 0;
  snprintf(want, sizeof want, "MARK %s", name);
  if (f == NULL)
    return 0;
  while (fgets(line, sizeof line, f) != NULL) {
    n++;
    if (strstr(line, want) != NULL && strstr(line, want)[strlen(want)] <= ' ') {
      fclose(f);
      return n;
    }
  }
  fclose(f);
  return 0;
}

static const char *leaf(const char *p)
{
  const char *s = strrchr(p, '/');
  return s ? s + 1 : p;
}

static void test_static(dl_image *img)
{
  const char *file;
  unsigned    line, found;
  uint64_t    entry, body, addrs[8], lo, hi;
  size_t      n;

  CHECK(dl_image_has_debug(img), "no DWARF in %s", dl_image_path(img));
  /* Optimised, area is inlined into main: where it was put instead. */
  if (!dl_function_address(img, "area", &entry, &body)) {
    /* or folded away entirely, its result worked out by the compiler */
    printf("  area has %zu inlined copies\n", dl_function_addresses(img, "area", addrs, 8));
    CHECK(dl_function_address(img, "main", &entry, &body), "main not found");
    return;
  }
  CHECK(body >= entry, "area's body %llx before its entry %llx", (unsigned long long)body,
        (unsigned long long)entry);
  CHECK(dl_line_of(img, body, &file, &line), "no line for area's body");
  if (dl_line_of(img, body, &file, &line)) {
    CHECK(strcmp(leaf(file), "prog.c") == 0, "area's file is %s", file);
    CHECK(line == mark("area-first"), "area's body is line %u, wanted %u", line,
          mark("area-first"));
  }
  {
    const char *fn = dl_function_of(img, body, &lo, &hi);
    CHECK(fn != NULL && strcmp(fn, "area") == 0, "function of area's body: %s", fn ? fn : "none");
  }
  n = dl_line_addresses(img, "prog.c", mark("call-bump"), addrs, 8, &found);
  CHECK(n >= 1 && found == mark("call-bump"), "line call-bump: %zu places, found %u", n, found);
  if (n >= 1) {
    CHECK(dl_line_of(img, addrs[0], &file, &line) && line == found, "line of call-bump's address");
    const char *fn = dl_function_of(img, addrs[0], NULL, NULL);
    CHECK(fn != NULL && strcmp(fn, "main") == 0, "call-bump in %s", fn ? fn : "none");
  }
  /* A line with no code (a comment) moves to the next with code. */
  n = dl_line_addresses(img, "prog.c", mark("call-crash") - 2, addrs, 8, &found);
  CHECK(n >= 1 && found >= mark("call-crash") - 2, "a line moved on: %u", found);
  CHECK(dl_file_count(img) >= 1, "no files");
}

/* --- Live -------------------------------------------------------------- */

#ifdef DL_HOST
static pid_t qemu;
#endif

static void log_line(void *ctx, const char *line)
{
  (void)ctx;
  printf("    %s\n", line);
}

/* On this computer, QEMU's user-mode stub runs the image; on RISC OS
 * (dltest, built by gmake dltest), the Debugger module starts it. */
static dl_session *start(dl_image *img, const char *image, const char *arg, int port)
{
  dl_transport t;
  char         err[200];
  dl_session  *s;
#ifdef DL_HOST
  char         p[16];

  if (remote_at != NULL) {
    char host[128];
    char *colon;
    snprintf(host, sizeof host, "%s", remote_at);
    colon = strrchr(host, ':');
    if (colon == NULL) {
      printf("FAIL: %s is not host:port\n", remote_at);
      exit(1);
    }
    *colon = '\0';
    if (!dl_transport_tcp(host, atoi(colon + 1), &t, err, sizeof err)) {
      printf("FAIL: %s\n", err);
      exit(1);
    }
    (void)image;
    (void)port;
    s = dl_session_new(img, &t);
    if (getenv("DL_LOG") != NULL)
      dl_session_log(s, log_line, NULL);
    dl_session_set_program(s, remote_program);
    if (!dl_session_run(s, arg, err, sizeof err)) {
      printf("FAIL: run: %s\n", err);
      exit(1);
    }
    return s;
  }
  snprintf(p, sizeof p, "%d", port);
  qemu = fork();
  if (qemu == 0) {
    execlp("qemu-aarch64-static", "qemu-aarch64-static", "-g", p, image, arg, (char *)NULL);
    _exit(127);
  }
  for (int i = 0; i < 100; i++) {
    if (dl_transport_tcp("127.0.0.1", port, &t, err, sizeof err))
      break;
    usleep(50000);
    if (i == 99) {
      printf("FAIL: %s\n", err);
      exit(1);
    }
  }
  arg = NULL;                             /* QEMU has it already */
#else
  (void)image;
  (void)port;
  if (!dl_transport_local(&t, err, sizeof err)) {
    printf("FAIL: %s\n", err);
    exit(1);
  }
#endif
  s = dl_session_new(img, &t);
  if (getenv("DL_LOG") != NULL)
    dl_session_log(s, log_line, NULL);
  if (!dl_session_run(s, arg, err, sizeof err)) {
    printf("FAIL: run: %s\n", err);
    exit(1);
  }
  return s;
}

static void stop(dl_session *s)
{
  dl_session_kill(s);
  dl_session_free(s);
#ifdef DL_HOST
  if (remote_at == NULL) {
    int status;
    kill(qemu, SIGKILL);
    waitpid(qemu, &status, 0);
  }
#endif
}

static bool where_is(dl_session *s, unsigned want)
{
  const char *file;
  unsigned    line = 0;
  if (!dl_session_where(s, 0, &file, &line))
    return false;
  if (line != want)
    printf("  (at line %u, wanted %u: %s)\n", line, want, dl_session_status(s));
  return line == want;
}

static bool value_of(dl_session *s, int frame, const char *expr, char *out, size_t size)
{
  dl_scope sc;
  dl_value v;
  out[0] = '\0';
  if (!dl_session_scope(s, frame, &sc))
    return false;
  if (!dl_evaluate(&sc, expr, &v)) {
    snprintf(out, size, "error: %s", v.text);
    return false;
  }
  dl_format(&sc, &v, out, size);
  return true;
}

static void expect(dl_session *s, int frame, const char *expr, const char *want)
{
  char got[512];
  bool ok = value_of(s, frame, expr, got, sizeof got);
  CHECK(ok && strcmp(got, want) == 0, "%s is \"%s\", wanted \"%s\"", expr, got, want);
}

static void test_live(dl_image *img, const char *image)
{
  dl_session *s = start(img, image, NULL, 23456);
  char        err[200], buf[512];
  int         id;
  dl_frame    frames[16];
  int         n;

  CHECK(dl_session_state(s) == DL_STATE_STOPPED, "not stopped at the start");
  CHECK(dl_session_stop_reason(s) == DL_STOP_ENTRY, "not at the entry: %s", dl_session_status(s));
  printf("  %s\n", dl_session_status(s));

  /* A breakpoint on a function, run to it. */
  id = dl_break_function(s, "area", err, sizeof err);
  CHECK(id > 0, "break area: %s", err);
  CHECK(dl_session_continue(s), "continue");
  CHECK(dl_session_wait(s, 10000), "did not stop");
  CHECK(dl_session_stop_reason(s) == DL_STOP_BREAKPOINT, "not a breakpoint: %s",
        dl_session_status(s));
  CHECK(where_is(s, mark("area-first")), "not at area-first");
  printf("  %s\n", dl_session_status(s));

  /* The stack: area, then main. */
  n = dl_session_stack(s, frames, 16);
  CHECK(n >= 2, "stack has %d frames", n);
  if (n >= 2) {
    const char *f1 = dl_function_of(img, frames[1].pc - 1, NULL, NULL);
    const char *file;
    unsigned    line;
    CHECK(f1 != NULL && strcmp(f1, "main") == 0, "frame 1 is %s", f1 ? f1 : "?");
    CHECK(dl_session_where(s, 1, &file, &line) && line == mark("call-area"),
          "frame 1 line %u, wanted %u", line, mark("call-area"));
  }

  /* A structure through a pointer, and its members. */
  expect(s, 0, "b->x0", "10");
  expect(s, 0, "b->x1 - b->x0", "100");
  expect(s, 0, "*b", "{x0 = 10, y0 = 20, x1 = 110, y1 = 70}");
  expect(s, 1, "first.name", "\"first\"");
  expect(s, 1, "first.colour", "GREEN (5)");
  expect(s, 1, "first.depth", "42");
  expect(s, 1, "first.visible", "1");
  expect(s, 1, "first.scale", "1.5");
  expect(s, 1, "first.next->name", "\"second\"");
  expect(s, 1, "p->box.y1", "70");
  expect(s, 1, "sizeof(box_t)", "16");
  if (!optimised) {                       /* optimised, table is folded away */
    expect(s, 1, "table[4]", "8");
    expect(s, 1, "table[2] * (table[3] + 1)", "18");
  } else
    expect(s, 1, "table", "<optimised out>");
  expect(s, 1, "&first == p", "1");
  {
    char got[200];
    value_of(s, 1, "greeting", got, sizeof got);
    CHECK(strstr(got, "\"hello\"") != NULL, "greeting is %s", got);
  }

  /* The variables tree: main's locals include first, opened out. */
  {
    dl_scope    sc;
    const char *names[64];
    dl_value    vals[64];
    unsigned    k;
    bool        seen = false;
    CHECK(dl_session_scope(s, 1, &sc), "scope of main");
    k = dl_variables(&sc, false, names, vals, 64);
    for (unsigned i = 0; i < k && i < 64; i++)
      if (strcmp(names[i], "first") == 0) {
        unsigned c = dl_children(&sc, &vals[i]);
        char     name[64];
        dl_value m;
        seen = true;
        CHECK(c == 7, "first has %u members", c);
        CHECK(dl_child(&sc, &vals[i], 1, name, sizeof name, &m) && strcmp(name, "box") == 0,
              "member 1 is %s", name);
        CHECK(dl_children(&sc, &m) == 4, "box has %u members", dl_children(&sc, &m));
        dl_type_name(img, m.type, buf, sizeof buf);
        CHECK(strcmp(buf, "box_t") == 0, "box's type is %s", buf);
      }
    CHECK(seen, "first is not among main's %u locals", k);
  }

  /* Step over: to the next line; step out: back in main. */
  CHECK(dl_session_step_over(s) && dl_session_wait(s, 10000), "step over");
  CHECK(where_is(s, mark("area-first") + 1), "step over did not reach the next line");
  CHECK(dl_session_step_out(s) && dl_session_wait(s, 10000), "step out");
  {
    const char *fn = NULL;
    dl_regs     r;
    if (dl_session_registers(s, &r))
      fn = dl_function_of(img, r.pc, NULL, NULL);
    CHECK(fn != NULL && strcmp(fn, "main") == 0, "step out reached %s", fn ? fn : "?");
  }
  /* Step over the call to factorial; then step in to bump. */
  CHECK(dl_session_step_over(s) && dl_session_wait(s, 10000), "step over 2");
  CHECK(where_is(s, mark("call-fact")), "not at call-fact after stepping");
  CHECK(dl_session_step_over(s) && dl_session_wait(s, 10000), "step over factorial");
  CHECK(!where_is(s, mark("call-fact")) && !where_is(s, mark("fact-test")),
        "step over went into factorial or stayed");
  /* Run to the line calling bump, then step in. */
  CHECK(dl_session_run_to(s, "prog.c", mark("call-bump")) && dl_session_wait(s, 10000),
        "run to call-bump");
  CHECK(where_is(s, mark("call-bump")), "run to");
  expect(s, 0, "total", "5125");
  /* Change a value, and see it. */
  {
    dl_scope sc;
    dl_value v;
    CHECK(dl_session_scope(s, 0, &sc) && dl_evaluate(&sc, "total", &v), "total");
    CHECK(dl_assign(&sc, &v, "total + 1000", err, sizeof err), "assign: %s", err);
    expect(s, 0, "total", "6125");
  }
  CHECK(dl_session_step_in(s) && dl_session_wait(s, 10000), "step in");
  CHECK(where_is(s, mark("bump")), "step in did not reach bump");

  /* A watchpoint on counter. */
  id = dl_watch(s, "counter", DL_BP_WATCH_WRITE, err, sizeof err);
  CHECK(id > 0, "watch: %s", err);
  CHECK(dl_session_continue(s) && dl_session_wait(s, 10000), "continue to the watchpoint");
  CHECK(dl_session_stop_reason(s) == DL_STOP_WATCHPOINT, "not a watchpoint: %s",
        dl_session_status(s));
  printf("  %s\n", dl_session_status(s));
  expect(s, 0, "counter", "3");
  dl_break_remove(s, id);

  /* To the end. */
  CHECK(dl_session_continue(s) && dl_session_wait(s, 60000), "continue to the end");
  CHECK(dl_session_state(s) == DL_STATE_EXITED, "not ended: %s", dl_session_status(s));
  /* total was 228 (100 + 120 + 5 + ...), 1228 after the change. */
  printf("  %s\n", dl_session_status(s));
  stop(s);

  /* Post-mortem: a crash. */
  s = start(img, image, "crash", 23457);
  CHECK(dl_session_continue(s) && dl_session_wait(s, 10000), "continue to the crash");
  CHECK(dl_session_stop_reason(s) == DL_STOP_FAULT, "not a fault: %s", dl_session_status(s));
  {
    const char *file;
    unsigned    line = 0;
    const char *fn = NULL;
    dl_regs     r;
    if (dl_session_registers(s, &r))
      fn = dl_function_of(img, r.pc, NULL, NULL);
    CHECK(fn != NULL && strcmp(fn, "crash") == 0, "the fault is in %s", fn ? fn : "?");
    CHECK(dl_session_where(s, 1, &file, &line) && line == mark("call-crash"),
          "the fault's caller is line %u", line);
  }
  /* Optimised, GCC gives the faulting load the next line, and s is gone
   * from X0 by then: as GDB shows it too. */
  if (!optimised) {
    CHECK(where_is(s, mark("crash")), "the fault is not at the crash line");
    expect(s, 0, "s->name", "\"first\"");
    expect(s, 0, "s->next", "NULL");
  }
  expect(s, 1, "first.next", "NULL");
  if (!optimised) {
    char got[200];
    bool ok = value_of(s, 0, "s->next->box", got, sizeof got);
    CHECK(!ok && strstr(got, "NULL") != NULL, "s->next->box gave %s", got);
  }
  n = dl_session_stack(s, frames, 16);
  CHECK(n >= 2, "crash stack has %d frames", n);
  printf("  %s\n", dl_session_status(s));
  stop(s);
}

int main(int argc, char **argv)
{
  dl_image *img;
  setvbuf(stdout, NULL, _IONBF, 0);
  char      err[256];

  if (argc < 4) {
    fprintf(stderr, "test static|live <image> <prog.c> [-O0]\n"
                    "test remote <image> <prog.c> <host:port> <its name there> [-O0]\n");
    return 2;
  }
  source = argv[3];
  if (strcmp(argv[1], "remote") == 0) {
    if (argc < 6) {
      fprintf(stderr, "test remote <image> <prog.c> <host:port> <its name there> [-O0]\n");
      return 2;
    }
    static char *shifted[6];
    remote_at = argv[4];
    remote_program = argv[5];
    shifted[0] = argv[0];
    shifted[1] = (char *)"live";
    shifted[2] = argv[2];
    shifted[3] = argv[3];
    shifted[4] = argc > 6 ? argv[6] : NULL;
    argc = argc > 6 ? 5 : 4;
    argv = shifted;
  }
  /* An image built at -O0: its name says so, or the fourth argument does. */
  optimised = strstr(argv[2], "-O0") == NULL && !(argc > 4 && strcmp(argv[4], "-O0") == 0);
  img = dl_image_open(argv[2], err, sizeof err);
  if (img == NULL) {
    printf("FAIL: %s\n", err);
    return 1;
  }
  if (strcmp(argv[1], "static") == 0)
    test_static(img);
  else
    test_live(img, argv[2]);
  dl_image_close(img);
  printf("%s %s: %d checks, %d failed\n", argv[1], argv[2], checks, failures);
  return failures != 0;
}
