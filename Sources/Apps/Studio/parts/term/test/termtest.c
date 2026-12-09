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

/* termtest: the screen, the sessions' protocol, the Problems model and
 * the throwback receiver on the host (gmake test).  The desktop is a
 * port that keeps what was sent and started. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "term.h"
#include "blocks.h"

static unsigned failed, checked;

#define CHECK(what) do { checked++; if (!(what)) { failed++; \
  printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #what); } } while (0)

/* --- the screen ------------------------------------------------------------ */

static char     title[64];
static unsigned bells;
static char     reply[64];
static uint64_t changed_first, changed_end;

static void on_changed(void *c, uint64_t first, uint64_t end)
{
  (void)c;
  changed_first = first;
  changed_end = end;
}
static void on_bell(void *c) { (void)c; bells++; }
static void on_title(void *c, const char *t) { (void)c; snprintf(title, sizeof title, "%s", t); }
static void on_reply(void *c, const char *b, size_t n)
{
  (void)c;
  memcpy(reply, b, n);
  reply[n] = 0;
}

static const term_screen_events_t screen_events = { on_changed, on_bell, on_title, on_reply };

static void put(term_screen_t *sc, const char *text)
{
  term_screen_write(sc, text, strlen(text));
}

static const char *text_of(term_screen_t *sc, uint64_t serial)
{
  static char text[512];

  (void)term_screen_text(sc, serial, text, sizeof text);
  return text;
}

static void test_screen(void)
{
  term_screen_t     *sc = term_screen_new(20, 5, 8);
  const term_cell_t *cells;
  unsigned           length, column, i;
  uint64_t           serial;
  bool               visible;
  char               buffer[32];

  term_screen_watch(sc, &screen_events, NULL);
  CHECK(term_screen_first(sc) == 0 && term_screen_end(sc) == 1);

  /* CR, LF, BS and overwriting */
  put(sc, "hello\r\nworld");
  CHECK(term_screen_end(sc) == 2);
  CHECK(strcmp(text_of(sc, 0), "hello") == 0);
  CHECK(strcmp(text_of(sc, 1), "world") == 0);
  CHECK(changed_first == 0 && changed_end == 2);
  put(sc, "\b\b\bXY");
  CHECK(strcmp(text_of(sc, 1), "woXYd") == 0);
  put(sc, "\rW");
  CHECK(strcmp(text_of(sc, 1), "WoXYd") == 0);
  CHECK(changed_first == 1 && changed_end == 2);
  /* a bare line feed is a new line by default; RISC OS's LF CR too */
  put(sc, "\nunix\n\rriscos");
  CHECK(strcmp(text_of(sc, 2), "unix") == 0 && strcmp(text_of(sc, 3), "riscos") == 0);
  term_screen_set_newline(sc, false);
  put(sc, "\nx");
  CHECK(strcmp(text_of(sc, 4), "      x") == 0);
  term_screen_set_newline(sc, true);
  /* DEL rubs out; a progress line rewritten with CR and erase */
  put(sc, "\r\nabc\177\177");
  CHECK(strcmp(text_of(sc, 5), "a") == 0);
  put(sc, "\r 10%\r\033[K100%");
  CHECK(strcmp(text_of(sc, 5), "100%") == 0);
  /* TAB */
  put(sc, "\r\033[2Ka\tb");
  CHECK(strcmp(text_of(sc, 5), "a       b") == 0);

  /* scrollback: 8 lines kept, serial numbers go on */
  put(sc, "\r\nl6\r\nl7\r\nl8\r\nl9");
  CHECK(term_screen_end(sc) == 10 && term_screen_first(sc) == 2);
  CHECK(term_screen_line(sc, 1, &length) == NULL);
  CHECK(strcmp(text_of(sc, 2), "unix") == 0 && strcmp(text_of(sc, 9), "l9") == 0);
  term_screen_cursor(sc, &serial, &column, &visible);
  CHECK(serial == 9 && column == 2 && visible);

  /* colours and attributes */
  put(sc, "\r\n\033[1;31mR\033[0;4;92mG\033[38;5;196mP\033[48;2;1;2;3mT\033[39;49;24mD\033[7mV\033[m.");
  cells = term_screen_line(sc, 10, &length);
  CHECK(length == 7);
  CHECK(cells[0].ch == 'R' && cells[0].fg == (TERM_COLOUR_INDEXED | 1) &&
        cells[0].bg == TERM_COLOUR_DEFAULT && cells[0].attr == TERM_BOLD);
  CHECK(cells[1].fg == (TERM_COLOUR_INDEXED | 10) && cells[1].attr == TERM_UNDERLINE);
  CHECK(cells[2].fg == 0xFF0000);
  CHECK(cells[3].fg == 0xFF0000 && cells[3].bg == 0x010203 && cells[3].attr == TERM_UNDERLINE);
  CHECK(cells[4].fg == TERM_COLOUR_DEFAULT && cells[4].bg == TERM_COLOUR_DEFAULT &&
        cells[4].attr == 0);
  CHECK(cells[5].attr == TERM_REVERSE);
  CHECK(cells[6].attr == 0 && cells[6].ch == '.');
  put(sc, "\033[38;5;7mi\033[38;5;244mg\033[m");
  cells = term_screen_line(sc, 10, &length);
  CHECK(cells[7].fg == (TERM_COLOUR_INDEXED | 7) && cells[8].fg == 0x808080);

  /* a sequence split across writes, and ones we do not know dropped */
  put(sc, "\r\n\033[3");
  put(sc, "2mg\033[?2004h\033[>c\033(B\033Pq\033\\ok");
  cells = term_screen_line(sc, 11, &length);
  CHECK(length == 3 && cells[0].fg == (TERM_COLOUR_INDEXED | 2));
  CHECK(strcmp(text_of(sc, 11), "gok") == 0);
  put(sc, "\033[0m");

  /* UTF-8, split; and Latin-1 */
  put(sc, "\r\n\xC2\xA3" "5 \xE2\x82");
  put(sc, "\xAC \xF0\x9F\x98\x80 \xFFz");
  cells = term_screen_line(sc, 12, &length);
  CHECK(length == 9 && cells[0].ch == 0xA3 && cells[3].ch == 0x20AC && cells[5].ch == 0x1F600 &&
        cells[7].ch == 0xFFFD);
  CHECK(strcmp(text_of(sc, 12), "\xC2\xA3" "5 \xE2\x82\xAC \xF0\x9F\x98\x80 \xEF\xBF\xBDz") == 0);
  CHECK(term_screen_text(sc, 12, buffer, 4) == 17 && strlen(buffer) == 3);
  term_screen_set_utf8(sc, false);
  put(sc, "\r\n\xA3");
  cells = term_screen_line(sc, 13, &length);
  CHECK(length == 1 && cells[0].ch == 0xA3);
  term_screen_set_utf8(sc, true);

  /* wrapping at the right-hand edge */
  put(sc, "\r\n0123456789ABCDEFGHIJKL");
  CHECK(strcmp(text_of(sc, 14), "0123456789ABCDEFGHIJ") == 0 && term_screen_wrapped(sc, 14));
  CHECK(strcmp(text_of(sc, 15), "KL") == 0 && !term_screen_wrapped(sc, 15));

  /* cursor movement within the screen (the last 5 lines), erasing */
  put(sc, "\033[2J\033[H");
  term_screen_cursor(sc, &serial, &column, NULL);
  CHECK(serial == 11 && column == 0 && term_screen_end(sc) == 16);
  for (i = 11; i < 16; i++)
    CHECK(text_of(sc, i)[0] == 0);
  CHECK(strcmp(text_of(sc, 10), "RGPTDV.ig") == 0);       /* scrollback is not the screen */
  put(sc, "one\033[3;5Hthree\033[A\033[2Dup\033[5;1Hfive\033[1;1H\033[99B\033[99C");
  CHECK(strcmp(text_of(sc, 11), "one") == 0);
  CHECK(strcmp(text_of(sc, 13), "    three") == 0);
  CHECK(strcmp(text_of(sc, 12), "       up") == 0);
  CHECK(strcmp(text_of(sc, 15), "five") == 0);
  term_screen_cursor(sc, &serial, &column, NULL);
  CHECK(serial == 15 && column == 19);
  put(sc, "\033[6n");
  CHECK(strcmp(reply, "\033[5;20R") == 0);
  put(sc, "\033[3;1H\033[1P\033[2@\033[3;8H\033[1K\033[3;10H\033[K");
  CHECK(strcmp(text_of(sc, 13), "        e") == 0);
  put(sc, "\033[3;1Habcdef\033[3;3H\033[2P\033[1@");
  CHECK(strcmp(text_of(sc, 13), "ab ef  e") == 0);
  put(sc, "\033[2;1H\033[J");
  CHECK(text_of(sc, 12)[0] == 0 && text_of(sc, 15)[0] == 0 && strcmp(text_of(sc, 11), "one") == 0);
  put(sc, "\033[3J");
  CHECK(term_screen_first(sc) == 11 && term_screen_end(sc) == 16);

  /* title, bell, cursor visibility */
  put(sc, "\033]0;make all\007\007\033]2;second\033\\\033[?25l");
  CHECK(strcmp(title, "second") == 0 && bells == 1);
  term_screen_cursor(sc, NULL, NULL, &visible);
  CHECK(!visible);

  term_screen_clear(sc);
  CHECK(term_screen_first(sc) == 16 && term_screen_end(sc) == 17);
  /* nothing a program sends may break it */
  srand(1);
  for (i = 0; i < 200000; i++) {
    char c = (char)(rand() % 6 == 0 ? 27 : rand() % 5 == 0 ? "[;?0123456789HJKmABCDPX@"[rand() % 24]
                                                         : rand() & 0xFF);

    term_screen_write(sc, &c, 1);
  }
  CHECK(term_screen_end(sc) - term_screen_first(sc) <= 8);
  term_screen_resize(sc, 10, 3);
  put(sc, "\033[H0123456789abc");
  term_screen_free(sc);
}

/* --- sessions -------------------------------------------------------------- */

static uint32_t sent[32][64];
static int      sent_event[32];
static int32_t  sent_to[32];
static unsigned sent_count;
static char     started[4][1024];
static unsigned started_count;
static bool     start_fails;

static bool port_send(void *c, int event, int32_t to, uint32_t *block)
{
  (void)c;
  if (sent_count < 32) {
    memcpy(sent[sent_count], block, block[0]);
    sent_event[sent_count] = event;
    sent_to[sent_count++] = to;
  }
  return true;
}

static bool port_start(void *c, const char *command)
{
  (void)c;
  if (start_fails)
    return false;
  snprintf(started[started_count++ & 3], sizeof started[0], "%s", command);
  return true;
}

static term_state_t last_state;
static unsigned     outputs, inputs, states;
static bool         adopt_answer;

static void ev_output(void *c, term_session_t *s, uint64_t f, uint64_t e)
{
  (void)c; (void)s; (void)f; (void)e;
  outputs++;
}
static void ev_state(void *c, term_session_t *s, term_state_t st) { (void)c; (void)s; last_state = st; states++; }
static void ev_input(void *c, term_session_t *s) { (void)c; (void)s; inputs++; }
static bool ev_adopt(void *c, const char *command) { (void)c; (void)command; return adopt_answer; }

#define ME 0x4B4A0001

/* A message as the Wimp delivers it. */
static bool deliver(term_manager_t *m, int32_t sender, uint32_t action, const void *data,
                    size_t size)
{
  uint32_t block[64];

  memset(block, 0, sizeof block);
  block[0] = (uint32_t)(20 + ((size + 3) & ~(size_t)3));
  block[1] = (uint32_t)sender;
  block[2] = 0x1234;
  block[4] = action;
  if (size != 0)
    memcpy(&block[5], data, size);
  return term_manager_message(m, 17, block);
}

/* Output as the module sends it: the count, then the bytes (ours
 * c.taskwin:374-382). */
static bool output(term_manager_t *m, int32_t sender, const char *text)
{
  struct { uint32_t count; char bytes[232]; } data;

  memset(&data, 0, sizeof data);
  data.count = (uint32_t)strlen(text);
  memcpy(data.bytes, text, data.count);
  return deliver(m, sender, Message_TaskWindowOutput, &data, 4 + data.count);
}

static void test_sessions(void)
{
  static const term_port_t   port = { NULL, port_send, port_start };
  static const term_events_t events = { ev_output, ev_state, NULL, NULL, ev_input, ev_adopt };
  term_manager_t *m = term_manager_new(ME, &port, &events, NULL);
  term_options_t  options = { 0 };
  term_session_t *a, *b, *c;
  uint32_t        id, word;
  char            big[500], text[64];
  size_t          cursor;
  unsigned        i;

  /* a prompt: the old-style command, eight hex digits each */
  a = term_session_open(m, NULL);
  CHECK(a != NULL && term_session_count(m) == 1 && term_session_at(m, 0) == a);
  id = term_session_id(a);
  snprintf(text, sizeof text, "ShellCLI_Task %08X %08X", (unsigned)ME, (unsigned)id);
  CHECK(strcmp(started[0], text) == 0);
  CHECK(term_session_state(a) == TERM_STARTING && term_session_task(a) == 0);

  /* typed before it has said who it is: kept, sent at Ego */
  term_input_type(a, "help", 4);
  term_input_key(a, TERM_KEY_ENTER);
  CHECK(sent_count == 0);
  word = id;
  CHECK(deliver(m, 0x5001, Message_TaskWindowEgo, &word, 4));
  CHECK(term_session_state(a) == TERM_RUNNING && term_session_task(a) == 0x5001);
  CHECK(last_state == TERM_RUNNING);
  CHECK(sent_count == 1 && sent_to[0] == 0x5001 && sent_event[0] == 17);
  CHECK(sent[0][0] == 32 && sent[0][4] == Message_TaskWindowInput && sent[0][5] == 5 &&
        memcmp(&sent[0][6], "help\r", 5) == 0);

  /* its output, by its task handle */
  CHECK(output(m, 0x5001, "*help\r\n\033[1mBold\033[m"));
  CHECK(outputs == 1);
  CHECK(term_screen_text(term_session_screen(a), 0, text, sizeof text) == 5 &&
        strcmp(text, "*help") == 0);
  CHECK(output(m, 0x7777, "from a stranger"));           /* ours to take, nobody's to show */
  CHECK(outputs == 1);

  /* a second, with a command */
  options.command = "gcc -o \"my prog\" c.main";
  options.name = "Compile";
  options.quit = true;
  options.wimpslot = 640;
  b = term_session_open(m, &options);
  CHECK(b != NULL && term_session_count(m) == 2 && term_session_id(b) != id);
  snprintf(text, sizeof text, "&%08X -txt &%08X", (unsigned)ME, (unsigned)term_session_id(b));
  CHECK(strncmp(started[1], "TaskWindow \"gcc -o \"\"my prog\"\" c.main\" -wimpslot 640K "
                            "-name \"Compile\" -ctrl -quit -task ", 86) == 0);
  CHECK(strstr(started[1], text) != NULL && strcmp(term_session_name(b), "Compile") == 0);
  word = term_session_id(b);
  deliver(m, 0x5002, Message_TaskWindowEgo, &word, 4);
  output(m, 0x5002, "\033]0;cc1\007compiling");
  CHECK(strcmp(term_session_title(b), "cc1") == 0 && strcmp(term_session_title(a), "Terminal") == 0);
  CHECK(term_screen_end(term_session_screen(a)) == 2);    /* a's is untouched */

  /* Escape, suspend, resume, kill */
  sent_count = 0;
  term_session_escape(b);
  CHECK(sent_count == 1 && sent[0][0] == 28 && sent[0][5] == 1 && (sent[0][6] & 0xFF) == 27);
  term_session_suspend(b);
  CHECK(sent[1][0] == 20 && sent[1][4] == Message_TaskWindowSuspend && sent_to[1] == 0x5002);
  CHECK(term_session_state(b) == TERM_SUSPENDED);
  term_session_resume(b);
  CHECK(sent[2][4] == Message_TaskWindowResume && term_session_state(b) == TERM_RUNNING);
  term_session_kill(b);
  CHECK(sent_count == 4 && sent[3][0] == 20 && sent[3][4] == Message_TaskWindowMorite);
  CHECK(term_session_state(b) == TERM_RUNNING);          /* until it says so */
  word = 0x5002;                                         /* 5.30 puts the child here, ours the txt */
  CHECK(deliver(m, 0x5002, Message_TaskWindowMorio, &word, 4));
  CHECK(term_session_state(b) == TERM_ENDED && term_session_task(b) == 0 && last_state == TERM_ENDED);
  sent_count = 0;
  term_session_send(b, "x", 1);
  CHECK(sent_count == 0);                                /* nothing to a dead one */

  /* a long paste is split at 232 bytes */
  memset(big, 'p', sizeof big);
  term_session_send(a, big, sizeof big);
  CHECK(sent_count == 3 && sent[0][5] == 232 && sent[0][0] == 256 && sent[1][5] == 232 &&
        sent[2][5] == 36 && sent[2][0] == 60);

  /* the input line and its history */
  sent_count = 0;
  inputs = 0;
  term_input_type(a, "cat", 3);
  term_input_key(a, TERM_KEY_LEFT);
  term_input_key(a, TERM_KEY_BACKSPACE);
  term_input_type(a, "\xC3\xA9", 2);                     /* e acute: one character */
  CHECK(strcmp(term_input_text(a, &cursor), "c\xC3\xA9t") == 0 && cursor == 3);
  term_input_key(a, TERM_KEY_LEFT);
  CHECK((term_input_text(a, &cursor), cursor) == 1);
  term_input_key(a, TERM_KEY_DELETE);
  term_input_key(a, TERM_KEY_HOME);
  term_input_key(a, TERM_KEY_RIGHT);
  term_input_type(a, "a", 1);
  term_input_key(a, TERM_KEY_END);
  CHECK(strcmp(term_input_text(a, &cursor), "cat") == 0 && cursor == 3 && inputs == 10);
  term_input_key(a, TERM_KEY_ENTER);
  CHECK(sent_count == 1 && sent[0][5] == 4 && memcmp(&sent[0][6], "cat\r", 4) == 0);
  CHECK(term_input_text(a, NULL)[0] == 0);
  term_input_type(a, "dir", 3);
  term_input_key(a, TERM_KEY_ENTER);
  term_input_type(a, "dir", 3);                          /* the same again is kept once */
  term_input_key(a, TERM_KEY_ENTER);
  term_input_key(a, TERM_KEY_ENTER);                     /* an empty line is sent, not kept */
  CHECK(sent_count == 4 && sent[3][5] == 1);
  CHECK(term_history_count(a) == 3 && strcmp(term_history_at(a, 0), "help") == 0 &&
        strcmp(term_history_at(a, 2), "dir") == 0);
  term_input_type(a, "half", 4);
  term_input_key(a, TERM_KEY_UP);
  CHECK(strcmp(term_input_text(a, NULL), "dir") == 0);
  term_input_key(a, TERM_KEY_UP);
  term_input_key(a, TERM_KEY_UP);
  term_input_key(a, TERM_KEY_UP);                        /* stops at the oldest */
  CHECK(strcmp(term_input_text(a, NULL), "help") == 0);
  term_input_key(a, TERM_KEY_DOWN);
  CHECK(strcmp(term_input_text(a, NULL), "cat") == 0);
  term_input_key(a, TERM_KEY_DOWN);
  term_input_key(a, TERM_KEY_DOWN);                      /* back to what was being typed */
  CHECK(strcmp(term_input_text(a, NULL), "half") == 0);
  term_input_key(a, TERM_KEY_CLEAR);
  CHECK(term_input_text(a, NULL)[0] == 0);
  sent_count = 0;
  term_input_type(a, "one\r\ntwo\nthr", 12);             /* pasted lines */
  CHECK(sent_count == 2 && memcmp(&sent[1][6], "two\r", 4) == 0 &&
        strcmp(term_input_text(a, NULL), "thr") == 0);
  term_input_key(a, TERM_KEY_CLEAR);
  /* raw: keys go as they are typed */
  sent_count = 0;
  term_input_set_raw(a, true);
  term_input_type(a, "q", 1);
  term_input_key(a, TERM_KEY_UP);
  CHECK(sent_count == 2 && sent[0][5] == 1 && sent[1][5] == 3 && memcmp(&sent[1][6], "\033[A", 3) == 0);
  term_input_set_raw(a, false);

  /* the cursor position report goes back as input */
  sent_count = 0;
  output(m, 0x5001, "\033[6n");
  CHECK(sent_count == 1 && sent[0][4] == Message_TaskWindowInput && sent_to[0] == 0x5001);

  /* a short or lying block does no harm */
  {
    uint32_t block[8] = { 24, 0x5001, 0, 0, Message_TaskWindowOutput, 5000, 0, 0 };

    CHECK(term_manager_message(m, 17, block));
    block[0] = 12;
    CHECK(!term_manager_message(m, 17, block));
    block[0] = 20;
    block[4] = 0x12345;
    CHECK(!term_manager_message(m, 17, block));
    block[4] = Message_TaskWindowOutput;
    CHECK(!term_manager_message(m, 19, block));
  }

  /* NewTask: taken only if the program says so; acknowledged, started */
  sent_count = 0;
  started_count = 0;
  adopt_answer = false;
  CHECK(deliver(m, 0x6001, Message_TaskWindowNewTask, "TaskWindow -connect 00006001 -editor", 37));
  CHECK(sent_count == 0 && started_count == 0 && term_session_count(m) == 2);
  adopt_answer = true;
  deliver(m, 0x6001, Message_TaskWindowNewTask, "TaskWindow -connect 00006001 -editor", 37);
  c = term_session_at(m, 2);
  CHECK(c != NULL && sent_count == 1 && sent_event[0] == 19 && sent_to[0] == 0x6001 &&
        sent[0][3] == 0x1234);
  snprintf(big, sizeof big, "TaskWindow -connect 00006001 -editor %08X %08X ", (unsigned)ME,
           c != NULL ? (unsigned)term_session_id(c) : 0);
  CHECK(started_count == 1 && strcmp(started[0], big) == 0);

  /* a child that goes without Morio: the Wimp says its task closed */
  word = term_session_id(c);
  deliver(m, 0x6001, Message_TaskWindowEgo, &word, 4);
  CHECK(term_session_state(c) == TERM_RUNNING);
  CHECK(deliver(m, 0x6001, Message_TaskCloseDown, NULL, 0));
  CHECK(term_session_state(c) == TERM_ENDED);
  CHECK(!deliver(m, 0x9999, Message_TaskCloseDown, NULL, 0));

  /* kill before Ego is done at Ego; close kills and forgets */
  term_session_close(c);
  term_session_close(b);
  CHECK(term_session_count(m) == 1);
  b = term_session_open(m, NULL);
  sent_count = 0;
  term_session_kill(b);
  CHECK(sent_count == 0);
  word = term_session_id(b);
  deliver(m, 0x5003, Message_TaskWindowEgo, &word, 4);
  CHECK(sent_count == 1 && sent[0][4] == Message_TaskWindowMorite && sent_to[0] == 0x5003);
  sent_count = 0;
  term_session_close(a);
  CHECK(sent_count == 1 && sent[0][4] == Message_TaskWindowMorite && sent_to[0] == 0x5001);
  CHECK(term_session_count(m) == 1);

  /* a start that fails leaves nothing; a control character in a command
   * is refused */
  start_fails = true;
  CHECK(term_session_open(m, NULL) == NULL && term_session_count(m) == 1);
  start_fails = false;
  options.command = "bad\ncommand";
  CHECK(term_session_open(m, &options) == NULL && term_session_count(m) == 1);
  for (i = 0; term_manager_messages()[i] != 0; i++)
    ;
  CHECK(i == 5);
  sent_count = 0;
  term_manager_free(m);                                  /* the one left is told to die */
  CHECK(sent_count == 1 && sent[0][4] == Message_TaskWindowMorite);
}

/* --- problems -------------------------------------------------------------- */

static unsigned changes;
static void on_problems(void *c) { (void)c; changes++; }

static uint64_t add(problems_t *p, const char *file, uint32_t line, uint32_t column,
                    problem_severity_t severity, const char *text, uint32_t from)
{
  problem_t problem = { 0 };

  problem.file = file;
  problem.line = line;
  problem.column = column;
  problem.severity = severity;
  problem.text = text;
  problem.from = from;
  return problems_add(p, &problem);
}

static bool full(void *c, const char *name, char *out, size_t size)
{
  (void)c;
  if (strcmp(name, "c/main") != 0)
    return false;
  snprintf(out, size, "ADFS::4.$.c.main");
  return true;
}

static void test_problems(void)
{
  problems_t      *p = problems_new();
  const problem_t *q;
  unsigned         first, count;
  uint64_t         id, id2;

  problems_watch(p, on_problems, NULL);
  CHECK(problems_count(p) == 0 && problems_step(p, NULL, 0, 0, 1) == -1);
  add(p, "c.main", 40, 0, PROBLEM_ERROR, "e40", PROBLEM_FROM_THROWBACK);
  add(p, "h.defs", 7, 2, PROBLEM_WARNING, "w7", PROBLEM_FROM_THROWBACK);
  add(p, "c.main", 12, 9, PROBLEM_WARNING, "w12b", PROBLEM_FROM_BUILD);
  add(p, "c.main", 12, 3, PROBLEM_WARNING, "w12a", PROBLEM_FROM_BUILD);
  add(p, "c.main", 12, 3, PROBLEM_NOTE, "n12", PROBLEM_FROM_BUILD);
  id = add(p, "c.main", 3, 0, PROBLEM_SERIOUS, "s3", PROBLEM_FROM_THROWBACK);
  CHECK(problems_count(p) == 6 && changes == 6 && problems_generation(p) == 6);
  /* files as they came, then line, column, arrival */
  CHECK(strcmp(problems_at(p, 0)->text, "s3") == 0 && problems_at(p, 0)->id == id);
  CHECK(strcmp(problems_at(p, 1)->text, "w12a") == 0);
  CHECK(strcmp(problems_at(p, 2)->text, "n12") == 0);
  CHECK(strcmp(problems_at(p, 3)->text, "w12b") == 0);
  CHECK(strcmp(problems_at(p, 4)->text, "e40") == 0);
  CHECK(strcmp(problems_at(p, 5)->file, "h.defs") == 0 && problems_at(p, 6) == NULL);
  CHECK(problems_files(p) == 2);
  CHECK(strcmp(problems_file(p, 0, &first, &count), "c.main") == 0 && first == 0 && count == 5);
  CHECK(strcmp(problems_file(p, 1, &first, &count), "h.defs") == 0 && first == 5 && count == 1);
  CHECK(problems_file(p, 2, NULL, NULL) == NULL);
  CHECK(problems_count_of(p, PROBLEM_WARNING) == 3 && problems_count_of(p, PROBLEM_ERROR) == 1 &&
        problems_count_of(p, PROBLEM_SERIOUS) == 1 && problems_count_of(p, PROBLEM_NOTE) == 1);

  /* next and previous, past notes, round the ends */
  CHECK(problems_step(p, NULL, 0, 0, 1) == 0 && problems_step(p, NULL, 0, 0, -1) == 5);
  CHECK(problems_step(p, "C.Main", 3, 0, 1) == 1);       /* names: case is not told apart */
  CHECK(problems_step(p, "c.main", 12, 3, 1) == 3);      /* the note is passed */
  CHECK(problems_step(p, "c.main", 12, 9, -1) == 1);
  CHECK(problems_step(p, "c.main", 3, 0, -1) == 5);
  CHECK(problems_step(p, "h.defs", 7, 2, 1) == 0);
  CHECK(problems_step(p, "c.main", 20, 0, 1) == 4 && problems_step(p, "c.main", 20, 0, -1) == 3);
  CHECK(problems_step(p, "c.other", 1, 0, 1) == 0);

  /* the same from a second source is one problem, and its column is taken */
  id2 = add(p, "c.main", 40, 5, PROBLEM_ERROR, "e40", PROBLEM_FROM_BUILD);
  q = problems_at(p, 4);
  CHECK(problems_count(p) == 6 && q->id == id2 && q->column == 5 &&
        q->from == (PROBLEM_FROM_THROWBACK | PROBLEM_FROM_BUILD));
  add(p, "c.main", 40, 6, PROBLEM_ERROR, "e40", PROBLEM_FROM_BUILD);   /* another column: another */
  CHECK(problems_count(p) == 7);

  /* clearing by source and by file */
  problems_clear(p, PROBLEM_FROM_BUILD);
  CHECK(problems_count(p) == 3 && problems_at(p, 1)->from == PROBLEM_FROM_THROWBACK);
  changes = 0;
  problems_clear(p, PROBLEM_FROM_BUILD);
  CHECK(changes == 0);
  problems_clear_file(p, "C.MAIN", PROBLEM_FROM_THROWBACK);
  CHECK(problems_count(p) == 1 && problems_files(p) == 1 &&
        strcmp(problems_file(p, 0, &first, &count), "h.defs") == 0 && first == 0 && count == 1);
  /* a file that comes back is after the ones that stayed */
  add(p, "c.main", 1, 0, PROBLEM_ERROR, "again", PROBLEM_FROM_BUILD);
  CHECK(strcmp(problems_at(p, 1)->text, "again") == 0);
  problems_clear(p, ~0u);
  CHECK(problems_count(p) == 0 && problems_files(p) == 0);

  /* the program's names: two spellings, one file */
  problems_names(p, full, NULL);
  add(p, "c/main", 5, 2, PROBLEM_ERROR, "x", PROBLEM_FROM_BUILD);
  add(p, "ADFS::4.$.c.main", 5, 0, PROBLEM_ERROR, "x", PROBLEM_FROM_THROWBACK);
  CHECK(problems_count(p) == 1 && strcmp(problems_at(p, 0)->file, "ADFS::4.$.c.main") == 0 &&
        problems_at(p, 0)->from == 3);
  CHECK(problems_step(p, "c/main", 1, 0, 1) == 0);
  problems_free(p);
}

/* --- throwback ------------------------------------------------------------- */

#define HELLO_C "ADFS::HardDisc4.$.Work.Hello.c.hello"
#define HELLO_H "ADFS::HardDisc4.$.Work.Hello.h.hello"

static bool play(term_throwback_t *t, unsigned index)
{
  uint32_t block[64];

  memset(block, 0, sizeof block);
  memcpy(block, recorded[index].bytes, recorded[index].size);
  block[1] = 0x7001;                        /* the tool; the Wimp fills these in */
  block[2] = 0x100 + index;
  return term_throwback_message(t, block);
}

/* Our extension, as h.term lays it out. */
static bool position(term_throwback_t *t, uint32_t line, uint32_t column, uint32_t end_line,
                     uint32_t end_column, uint32_t kind, const char *name)
{
  uint32_t block[64];

  memset(block, 0, sizeof block);
  block[0] = (uint32_t)(44 + ((strlen(name) + 4) & ~(size_t)3));
  block[4] = Message_ThrowbackPosition;
  block[6] = line;
  block[7] = column;
  block[8] = end_line;
  block[9] = end_column;
  block[10] = kind;
  strcpy((char *)&block[11], name);
  return term_throwback_message(t, block);
}

static void test_throwback(void)
{
  problems_t       *p = problems_new();
  term_throwback_t *t = term_throwback_new(p);
  const problem_t  *q;
  unsigned          i;
  uint32_t          other[5] = { 20, 0, 0, 0, 0x42587 };

  CHECK(sizeof recorded / sizeof recorded[0] == 13);
  CHECK(!term_throwback_active(t));
  /* the standard messages alone */
  for (i = 0; i < 13; i++) {
    CHECK(play(t, i));
    if (i == 0)
      CHECK(term_throwback_active(t));
  }
  CHECK(!term_throwback_active(t));
  CHECK(!term_throwback_message(t, other));
  CHECK(problems_count(p) == 5 && problems_files(p) == 2);
  q = problems_at(p, 0);                    /* sent with no line: the text moved up */
  CHECK(strcmp(q->file, HELLO_C) == 0 && q->line == 0 && q->severity == PROBLEM_ERROR &&
        strcmp(q->text, "ld: undefined reference to 'frob'") == 0);
  q = problems_at(p, 1);
  CHECK(q->line == 12 && q->column == 0 && q->severity == PROBLEM_WARNING &&
        strcmp(q->text, "unused variable 'count' [-Wunused-variable]") == 0 &&
        q->from == PROBLEM_FROM_THROWBACK);
  q = problems_at(p, 2);
  CHECK(q->line == 30 && q->severity == PROBLEM_INFO &&
        strcmp(q->text, "in expansion of macro 'CHECK'") == 0);
  q = problems_at(p, 3);
  CHECK(q->line == 47 && q->severity == PROBLEM_ERROR &&
        strcmp(q->text, "expected ';' before 'return'") == 0);
  q = problems_at(p, 4);
  CHECK(strcmp(q->file, HELLO_H) == 0 && q->line == 3 && q->severity == PROBLEM_SERIOUS);

  /* the tool at the file again: Processing clears what it said of it,
   * and this time each message has its position before it */
  play(t, 0);
  play(t, 1);
  CHECK(problems_count(p) == 1 && strcmp(problems_at(p, 0)->file, HELLO_H) == 0);
  play(t, 2);
  CHECK(position(t, 47, 3, 47, 9, 1, ""));
  play(t, 3);
  play(t, 4);
  position(t, 12, 7, 0, 0, 0, "-Wunused-variable");
  play(t, 5);
  play(t, 8);
  position(t, 30, 5, 0, 0, 4, "");          /* a note on the one before */
  play(t, 9);
  play(t, 2);
  position(t, 99, 1, 0, 0, 1, "");          /* not this message's line: not used */
  play(t, 3);
  play(t, 12);
  CHECK(problems_count(p) == 4);
  q = problems_at(p, 1);                    /* h.hello stayed, so c.hello is after it */
  CHECK(strcmp(q->file, HELLO_C) == 0 && q->line == 12 && q->column == 7 &&
        strcmp(q->name, "-Wunused-variable") == 0 && q->severity == PROBLEM_WARNING);
  q = problems_at(p, 2);
  CHECK(q->line == 30 && q->column == 5 && q->severity == PROBLEM_NOTE);
  q = problems_at(p, 3);                    /* the same error twice is one, with its column */
  CHECK(q->line == 47 && q->column == 3 && q->end_line == 47 && q->end_column == 9 &&
        q->severity == PROBLEM_ERROR && q->name[0] == 0);
  CHECK(problems_step(p, HELLO_C, 12, 7, 1) == 3);       /* past the note */

  /* blocks that are not what they say */
  {
    uint32_t block[64];

    memset(block, 0xFF, sizeof block);      /* no terminator anywhere */
    block[0] = 256;
    block[4] = Message_ThrowbackErrorsIn;
    CHECK(term_throwback_message(t, block));
    block[4] = Message_ThrowbackErrorDetails;
    block[5] = 1;
    block[6] = 1;
    CHECK(term_throwback_message(t, block));
    block[0] = 100000;
    CHECK(term_throwback_message(t, block));
    block[0] = 16;
    CHECK(!term_throwback_message(t, block));
    block[0] = 24;
    block[4] = Message_ThrowbackPosition;
    CHECK(term_throwback_message(t, block));
  }
  for (i = 0; term_throwback_messages()[i] != 0; i++)
    ;
  CHECK(i == 8);
  term_throwback_free(t);
  problems_free(p);
}

/* GCC's lines, as -fdiagnostics-plain-output prints them. */
static void test_diagnostics(void)
{
  problems_t      *p = problems_new();
  const problem_t *q;

  CHECK(term_diagnostic_line(p, "/ADFS/HardDisc4/Work", "c/main.c:47:5: error: expected ';' before 'return'"));
  CHECK(term_diagnostic_line(p, NULL, "c/main.c:12:9: warning: unused variable 'n' [-Wunused-variable]"));
  CHECK(term_diagnostic_line(p, NULL, "c/main.c:12:9: note: declared here"));
  CHECK(term_diagnostic_line(p, NULL, "c/main.c:1:10: fatal error: stdioo.h: No such file or directory"));
  CHECK(term_diagnostic_line(p, "ADFS::HardDisc4.$.Work", "Makefile:3: *** missing separator.  Stop."));
  CHECK(term_diagnostic_line(p, "ADFS::HardDisc4.$.Work", "ADFS::HardDisc4.$.Work.c.main:8:1: warning: w"));
  CHECK(!term_diagnostic_line(p, NULL, "In file included from c/main.c:3:"));
  CHECK(!term_diagnostic_line(p, NULL, "make: *** [Makefile:12: all] Error 1"));
  CHECK(!term_diagnostic_line(p, NULL, "gcc -c -o o/main.o c/main.c"));
  CHECK(!term_diagnostic_line(p, NULL, "   12 |   int n;"));
  CHECK(!term_diagnostic_line(p, NULL, "time: 12:30:15"));
  CHECK(!term_diagnostic_line(p, NULL, ""));
  CHECK(!term_diagnostic_line(p, NULL, ":3:"));
  CHECK(problems_count(p) == 6 && problems_files(p) == 4);
  q = problems_at(p, 0);
  CHECK(strcmp(q->file, "/ADFS/HardDisc4/Work/c/main.c") == 0 && q->line == 47 && q->column == 5 &&
        q->severity == PROBLEM_ERROR && strcmp(q->text, "expected ';' before 'return'") == 0 &&
        q->from == PROBLEM_FROM_BUILD);
  q = problems_at(p, 1);
  CHECK(strcmp(q->file, "c/main.c") == 0 && q->line == 1 && q->column == 10 &&
        q->severity == PROBLEM_SERIOUS);
  q = problems_at(p, 2);
  CHECK(q->severity == PROBLEM_WARNING && strcmp(q->name, "-Wunused-variable") == 0 &&
        strcmp(q->text, "unused variable 'n' [-Wunused-variable]") == 0);
  CHECK(problems_at(p, 3)->severity == PROBLEM_NOTE);
  q = problems_at(p, 4);
  CHECK(strcmp(q->file, "ADFS::HardDisc4.$.Work.Makefile") == 0 && q->line == 3 && q->column == 0 &&
        strcmp(q->text, "missing separator.  Stop.") == 0);
  CHECK(strcmp(problems_at(p, 5)->file, "ADFS::HardDisc4.$.Work.c.main") == 0);
  problems_free(p);
  /* make's own word that it stopped: a problem when no tool's message
   * was understood, so a failed build never counts no errors */
  {
    problems_t *m = problems_new();

    CHECK(term_diagnostic_line(m, "ADFS::HardDisc4.$.Work", "make: *** [Makefile:12: hello] Error 1"));
    CHECK(problems_count(m) == 1 && problems_at(m, 0)->severity == PROBLEM_ERROR &&
          strcmp(problems_at(m, 0)->file, "ADFS::HardDisc4.$.Work.Makefile") == 0 &&
          strcmp(problems_at(m, 0)->text, "make stopped: [Makefile:12: hello] Error 1") == 0);
    CHECK(!term_diagnostic_line(m, NULL, "make[1]: *** [Makefile:12: hello] Error 1"));
    CHECK(term_diagnostic_line(m, "/w", "make[2]: *** No rule to make target 'x'.  Stop."));
    CHECK(problems_count(m) == 2 && strcmp(problems_at(m, 1)->file, "/w/Makefile") == 0);
    CHECK(!term_diagnostic_line(m, NULL, "make: Entering directory '/w'"));
    CHECK(!term_diagnostic_line(m, NULL, "makefile.c:3: nothing"));
    problems_free(m);
  }
}

/* --- building -------------------------------------------------------------- */

static unsigned build_started, build_finished, build_errors, build_warnings;

static void on_started(void *c, term_session_t *s) { (void)c; (void)s; build_started++; }
static void on_finished(void *c, unsigned errors, unsigned warnings)
{
  (void)c;
  build_finished++;
  build_errors = errors;
  build_warnings = warnings;
}

static void test_build(void)
{
  static const term_port_t         port = { NULL, port_send, port_start };
  static const term_build_events_t events = { on_started, on_finished };
  term_manager_t      *m = term_manager_new(ME, &port, NULL, NULL);
  problems_t          *p = problems_new();
  term_throwback_t    *t = term_throwback_new(p);
  term_build_t        *b = term_build_new(m, p, &events, NULL);
  term_build_options_t options = { "/ADFS/HardDisc4/Work/Hello", NULL, NULL };
  term_session_t      *s;
  char                 command[128];
  uint32_t             word;

  CHECK(term_build_command(&options, command, sizeof command) == 34 &&
        strcmp(command, "make -C /ADFS/HardDisc4/Work/Hello") == 0);
  options.target = "run";
  term_build_command(&options, command, sizeof command);
  CHECK(strcmp(command, "make -C /ADFS/HardDisc4/Work/Hello run") == 0);
  options.command = "amu -f %d.Makefile 100%% %x";
  options.folder = "ADFS::4.$.Hello";
  term_build_command(&options, command, sizeof command);
  CHECK(strcmp(command, "amu -f ADFS::4.$.Hello.Makefile 100% %x") == 0);
  CHECK(term_build_command(&options, command, 8) == 39 && strcmp(command, "amu -f ") == 0);

  options.command = NULL;
  options.target = NULL;
  options.folder = "/ADFS/HardDisc4/Work/Hello";
  add(p, "old", 1, 0, PROBLEM_ERROR, "from the last build", PROBLEM_FROM_BUILD);
  started_count = 0;
  CHECK(term_build_session(b) == NULL && !term_build_running(b));
  CHECK(term_build_start(b, &options));
  CHECK(term_build_running(b) && !term_build_start(b, &options));
  CHECK(problems_count(p) == 0);
  s = term_build_session(b);
  CHECK(s != NULL && strcmp(term_session_name(s), "Build") == 0);
  CHECK(strncmp(started[0], "TaskWindow \"make -C /ADFS/HardDisc4/Work/Hello\" -name \"Build\" "
                            "-ctrl -quit -task &", 80) == 0);
  word = term_session_id(s);
  deliver(m, 0x5010, Message_TaskWindowEgo, &word, 4);
  CHECK(build_started == 1);
  /* output in pieces, with colour: shown and read */
  output(m, 0x5010, "gcc -c c/hello.c\r\nc/hello.c:47:5: \033[01;31merror: \033[mexpected ';' bef");
  CHECK(problems_count(p) == 0);
  output(m, 0x5010, "ore 'return'\nc/hello.c:12:9: warning: unused variable 'count' [-Wunused-variable]\n");
  CHECK(problems_count(p) == 2);
  CHECK(strcmp(problems_at(p, 1)->file, "/ADFS/HardDisc4/Work/Hello/c/hello.c") == 0 &&
        problems_at(p, 1)->column == 5 &&
        strcmp(problems_at(p, 1)->text, "expected ';' before 'return'") == 0);
  CHECK(term_screen_text(term_session_screen(s), 1, command, sizeof command) > 0 &&
        strncmp(command, "c/hello.c:47:5: error: expected", 31) == 0);
  /* throwback from the same tools lands in the same list */
  play(t, 6);                               /* the serious error in h.hello */
  play(t, 7);
  output(m, 0x5010, "make: *** [Makefile:9: o/hello.o] Error 1");
  CHECK(build_finished == 0);
  word = 0;
  deliver(m, 0x5010, Message_TaskWindowMorio, &word, 4);
  CHECK(build_finished == 1 && build_errors == 2 && build_warnings == 1 && !term_build_running(b));
  CHECK(term_build_session(b) == s && term_session_state(s) == TERM_ENDED);

  /* again: the list is cleared, the old session replaced; and stopped */
  CHECK(term_build_start(b, &options));
  CHECK(problems_count(p) == 0 && term_session_count(m) == 1);
  s = term_build_session(b);
  word = term_session_id(s);
  deliver(m, 0x5011, Message_TaskWindowEgo, &word, 4);
  sent_count = 0;
  term_build_stop(b);
  CHECK(sent_count == 2 && sent[0][4] == Message_TaskWindowInput && (sent[0][6] & 0xFF) == 27 &&
        sent[1][4] == Message_TaskWindowMorite);
  deliver(m, 0x5011, Message_TaskCloseDown, NULL, 0);
  CHECK(build_finished == 2 && build_errors == 0 && !term_build_running(b));
  start_fails = true;
  CHECK(!term_build_start(b, &options) && !term_build_running(b));
  start_fails = false;

  term_build_free(b);
  term_throwback_free(t);
  term_manager_free(m);
  problems_free(p);
}

int main(void)
{
  int pass;

  /* Twice: nothing may be left behind by the first. */
  for (pass = 0; pass < 2; pass++) {
    title[0] = reply[0] = 0;
    bells = outputs = inputs = states = changes = 0;
    sent_count = started_count = 0;
    build_started = build_finished = 0;
    test_screen();
    test_sessions();
    test_problems();
    test_throwback();
    test_diagnostics();
    test_build();
  }
  printf("termtest: %u checks, %u failed\n", checked, failed);
  return failed != 0;
}
