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
/* AIServe: the model for Linux programs on this computer (Doc.Plans.AI
 * 7.5): an OpenAI-compatible HTTP service on 127.0.0.1 only, port 8780
 * (setting http.port), while AI's setting "http" is on (off by default;
 * Configure, AI).  !Boot.Resources.!AI starts it at boot; it ends by
 * itself within five seconds of the setting going off.
 *
 *   GET  /v1/models              the model in use
 *   POST /v1/chat/completions    {"messages": [...], "stream": bool}:
 *                                the conversation's last user message,
 *                                with the earlier ones as context, asked
 *                                through AI_Ask without tools (tools stay
 *                                with the desktop, where Oak asks first);
 *                                the answer whole, or as server-sent
 *                                events, chat.completion.chunk.
 *
 * One request at a time; nothing is listened for but the loopback
 * address, so nothing outside the computer can reach it. */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <poll.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "kernel.h"
#include "swis.h"
#include "aijson.h"
#include "aiswi.h"

static bool setting_on(const char *key)
{
  char v[64] = "";
  if (_swix(AI_Settings, _INR(0, 3), 0L, key, v, (long)sizeof v) != NULL) return false;
  return !strcmp(v, "on") || !strcmp(v, "yes");
}

static int setting_int(const char *key, int def)
{
  char v[64] = "";
  if (_swix(AI_Settings, _INR(0, 3), 0L, key, v, (long)sizeof v) != NULL) return def;
  return atoi(v) > 0 ? atoi(v) : def;
}

static void send_all(int fd, const char *s, size_t n)
{
  while (n > 0) {
    ssize_t k = send(fd, s, n, 0);
    if (k <= 0) return;
    s += k;
    n -= (size_t)k;
  }
}

static void sends(int fd, const char *s) { send_all(fd, s, strlen(s)); }

static void quote(char *out, size_t size, const char *s, size_t n)
{
  size_t k = 0;
  for (size_t i = 0; i < n && k + 8 < size; i++) {
    unsigned char c = (unsigned char)s[i];
    if (c == '"' || c == '\\') { out[k++] = '\\'; out[k++] = (char)c; }
    else if (c == '\n') { out[k++] = '\\'; out[k++] = 'n'; }
    else if (c < 0x20) k += (size_t)snprintf(out + k, size - k, "\\u%04x", c);
    else out[k++] = (char)c;
  }
  out[k] = 0;
}

static void reply(int fd, int code, const char *type, const char *body)
{
  char h[256];
  snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
           code, code == 200 ? "OK" : code == 404 ? "Not Found" : "Bad Request", type, strlen(body));
  sends(fd, h);
  sends(fd, body);
}

static void chat(int fd, const char *body, size_t len)
{
  static char mem[512 * 1024], question[16384], context[24000], answer[32768], line[1500];
  aij_arena_t a = { mem, sizeof mem, 0 };
  aij_t *j = aij_parse(&a, body, len, NULL);
  const aij_t *msgs = aij_get(j, "messages");
  bool stream = aij_bool(j, "stream", false);
  long session = 0, req = 0, state = 0, n = 0;
  size_t clen = 0, alen = 0;
  _kernel_oserror *e;

  if (msgs == NULL || msgs->type != AIJ_ARRAY || msgs->count == 0) {
    reply(fd, 400, "application/json", "{\"error\":{\"message\":\"no messages\"}}");
    return;
  }
  question[0] = 0;
  for (const aij_t *m = msgs->child; m; m = m->next) {
    const char *role = aij_str(m, "role", "user"), *content = aij_str(m, "content", "");
    if (m->next == NULL && !strcmp(role, "user")) snprintf(question, sizeof question, "%s", content);
    else clen += (size_t)snprintf(context + clen, clen < sizeof context ? sizeof context - clen : 0, "%s: %s\n",
                                  role, content);
  }
  if (clen >= sizeof context) clen = sizeof context - 1;
  if (question[0] == 0) {
    reply(fd, 400, "application/json", "{\"error\":{\"message\":\"the last message must be the user's\"}}");
    return;
  }
  if ((e = _swix(AI_Session, _INR(0, 3) | _OUT(0), 0L, (long)AI_SESSION_NOHISTORY, 0L, "AIServe", &session)) != NULL ||
      (e = _swix(AI_Ask, _INR(0, 4) | _OUT(0), (long)(AI_ASK_NOHISTORY | (clen ? AI_ASK_CONTEXT : 0)), session,
                 question, clen ? context : NULL, (long)clen, &req)) != NULL) {
    char err[400], q[300];
    quote(q, sizeof q, e->errmess, strlen(e->errmess));
    snprintf(err, sizeof err, "{\"error\":{\"message\":\"%s\"}}", q);
    reply(fd, 503, "application/json", err);
    if (session) (void)_swix(AI_Session, _INR(0, 1), 1L, session);
    return;
  }
  if (stream)
    sends(fd, "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n");
  for (;;) {
    char buf[600];
    if (_swix(AI_Read, _INR(0, 4) | _OUTR(0, 1), (long)AI_READ_WAIT, req, buf, (long)sizeof buf, 100L, &state, &n) != NULL)
      break;
    if (n > 0) {
      /* the steps' lines (h.aiswi AI_MARK) are Oak's, not words */
      static bool in_mark;
      long k = 0;
      for (long i = 0; i < n; i++) {
        if (buf[i] == 0x1E) in_mark = true;
        if (!in_mark) buf[k++] = buf[i];
        else if (buf[i] == '\n') in_mark = false;
      }
      n = k;
      if (n == 0) continue;
      if (stream) {
        char q[1300];
        quote(q, sizeof q, buf, (size_t)n);
        snprintf(line, sizeof line, "data: {\"object\":\"chat.completion.chunk\",\"choices\":[{\"index\":0,\"delta\":"
                 "{\"content\":\"%s\"}}]}\n\n", q);
        sends(fd, line);
      } else if (alen + (size_t)n < sizeof answer) {
        memcpy(answer + alen, buf, (size_t)n);
        alen += (size_t)n;
      }
      continue;
    }
    if (state == AI_STATE_CONFIRM) (void)_swix(AI_Confirm, _INR(1, 2), req, 0L);
    if (state >= AI_STATE_FINISHED) break;
  }
  (void)_swix(AI_Session, _INR(0, 1), 1L, session);
  if (stream) {
    sends(fd, "data: {\"object\":\"chat.completion.chunk\",\"choices\":[{\"index\":0,\"delta\":{},\"finish_reason\":\"stop\"}]}\n\n"
              "data: [DONE]\n\n");
  } else {
    static char q[66000], out[70000];
    char model[80] = "";
    answer[alen] = 0;
    quote(q, sizeof q, answer, alen);
    (void)_swix(AI_Settings, _INR(0, 3), 0L, "model", model, (long)sizeof model);
    snprintf(out, sizeof out, "{\"id\":\"chatcmpl-%ld\",\"object\":\"chat.completion\",\"created\":%ld,\"model\":\"%s\","
             "\"choices\":[{\"index\":0,\"message\":{\"role\":\"assistant\",\"content\":\"%s\"},\"finish_reason\":\"stop\"}]}",
             req, (long)time(NULL), model, q);
    reply(fd, 200, "application/json", out);
  }
}

static void serve(int fd)
{
  static char req[256 * 1024];
  size_t got = 0, want = 0;
  char *end = NULL;
  while (got < sizeof req - 1) {
    ssize_t k = recv(fd, req + got, sizeof req - 1 - got, 0);
    if (k <= 0) break;
    got += (size_t)k;
    req[got] = 0;
    if (end == NULL && (end = strstr(req, "\r\n\r\n")) != NULL) {
      const char *cl = strcasestr(req, "Content-Length:");
      want = (size_t)(end + 4 - req) + (cl ? (size_t)atol(cl + 15) : 0);
    }
    if (end != NULL && got >= want) break;
  }
  if (end == NULL) return;
  if (!strncmp(req, "GET /v1/models", 14)) {
    char model[80] = "", out[300];
    (void)_swix(AI_Settings, _INR(0, 3), 0L, "model", model, (long)sizeof model);
    snprintf(out, sizeof out, "{\"object\":\"list\",\"data\":[{\"id\":\"%s\",\"object\":\"model\",\"owned_by\":\"local\"}]}",
             model);
    reply(fd, 200, "application/json", out);
  } else if (!strncmp(req, "POST /v1/chat/completions", 25)) {
    chat(fd, end + 4, got - (size_t)(end + 4 - req));
  } else {
    reply(fd, 404, "application/json", "{\"error\":{\"message\":\"not here: /v1/models and /v1/chat/completions\"}}");
  }
}

int main(void)
{
  struct sockaddr_in at;
  int one = 1, s;
  if (!setting_on("http")) return 0;
  s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  memset(&at, 0, sizeof at);
  at.sin_family = AF_INET;
  at.sin_port = htons((unsigned short)setting_int("http.port", 8780));
  at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);              /* this computer only */
  if (bind(s, (struct sockaddr *)&at, sizeof at) != 0 || listen(s, 4) != 0) return 1;
  for (;;) {
    struct pollfd p = { s, POLLIN, 0 };
    if (poll(&p, 1, 5000) <= 0) {
      if (!setting_on("http")) break;                      /* turned off in Configure */
      continue;
    }
    int c = accept(s, NULL, NULL);
    if (c < 0) continue;
    serve(c);
    close(c);
  }
  close(s);
  return 0;
}
