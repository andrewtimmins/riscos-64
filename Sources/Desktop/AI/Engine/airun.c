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
/* AIRun: runs one tool call (Doc.Plans.AI 4.1).
 *
 *   AIRun <call> <kind> <folder> <command line>
 *
 * The AI module starts it as the person who asked (OS_Process Start with
 * their ids), so the tool runs as them, never as the system.  kind is
 * command (a * command), obey (<folder>.Run, an Obey file, with the
 * command line as its parameters), basic (<folder>.Run in BASIC) or
 * program (<folder>.Run).  Its output goes to a file in the person's own
 * scrap directory; that text, at most 8 KB, goes back to the module with
 * AI_ToolResult, as a failure if the command gave an error. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel.h"
#include "swis.h"
#include "aiswi.h"

int aitool_main(int argc, char **argv);
static _kernel_oserror tool_failed = { 0, "The tool says it failed" };

int main(int argc, char **argv)
{
  static char cmd[4096], out[300], text[8200];
  long call;
  const char *kind, *folder;
  _kernel_oserror *e;
  size_t n = 0, len;
  FILE *f;
  char scrap[200] = "";

  if (argc < 4) {
    long s = 1;
    (void)_swix(OS_ReadSysInfo, _INR(0, 1) | _OUT(0), 87L, "AIRun: too few arguments", &s);
    return 1;
  }
  call = atol(argv[1]);
  kind = argv[2];
  folder = argv[3];
  if (_kernel_getenv("Wimp$ScrapDir", scrap, sizeof scrap) != NULL || scrap[0] == 0)
    snprintf(scrap, sizeof scrap, "%s", "<Wimp$ScrapDir>");
  snprintf(out, sizeof out, "%s.AIRun%ld", scrap, call);
  if (strcmp(kind, "obey") == 0) len = (size_t)snprintf(cmd, sizeof cmd, "Obey %s.Run", folder);
  else if (strcmp(kind, "basic") == 0) len = (size_t)snprintf(cmd, sizeof cmd, "BASIC -quit %s.Run", folder);
  else if (strcmp(kind, "program") == 0) len = (size_t)snprintf(cmd, sizeof cmd, "Run %s.Run", folder);
  else len = 0;
  for (int i = 4; i < argc && len < sizeof cmd - 64; i++) {
    const char *a = argv[i];
    bool q = strchr(a, ' ') != NULL || a[0] == 0;
    len += (size_t)snprintf(cmd + len, sizeof cmd - len, "%s%s%s%s", len ? " " : "", q ? "\"" : "", a, q ? "\"" : "");
  }
  /* AITool's own tools run here: a program run by OS_CLI would take
   * AIRun's place and never come back. */
  {
    const char *w = argv[4 < argc ? 4 : argc - 1];
    size_t wl = strlen(w);
    if (strcmp(kind, "command") == 0 && argc > 4 &&
        (strcmp(w, "AITool") == 0 || (wl > 7 && strcmp(w + wl - 7, ".AITool") == 0))) {
      char posix[400];
      extern int filename_to_posix(const char *, char *, size_t);
      int rc;
      fflush(stdout);
      if (filename_to_posix(out, posix, sizeof posix) < 0) snprintf(posix, sizeof posix, "%s", out);
      if (freopen(posix, "w", stdout) == NULL && freopen(out, "w", stdout) == NULL) return 1;
      (void)_kernel_setenv("AIRun$Out", out);    /* the desktop tools write here themselves (Engine.aidesk) */
      rc = aitool_main(argc - 4, argv + 4);
      fflush(stdout);
      e = rc != 0 ? &tool_failed : NULL;
      goto collect;
    }
  }
  snprintf(cmd + len, sizeof cmd - len, " { > %s }", out);
  e = _kernel_oscli(cmd) < 0 ? _kernel_last_oserror() : NULL;
collect:
  if ((f = fopen(out, "r")) == NULL) {
    char posix[400];
    extern int filename_to_posix(const char *, char *, size_t);
    if (filename_to_posix(out, posix, sizeof posix) >= 0) f = fopen(posix, "r");
  }
  if (f != NULL) {
    n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
  }
  text[n] = 0;
  /* the line ends redirected output has (LF CR) as plain LF */
  {
    size_t j = 0;
    for (size_t i = 0; i < n; i++)
      if (text[i] != '\r') text[j++] = text[i];
    text[j] = 0;
    n = j;
  }
  /* to the model as UTF-8: output that is not (file names, Latin 1 from
   * the desktop's alphabet) is taken as Latin 1 */
  {
    bool ok = true;
    for (size_t i = 0; i < n && ok; ) {
      unsigned char c = (unsigned char)text[i];
      int k = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
      if (k < 0 || i + (size_t)k >= n + (k ? 0 : 1)) { ok = k == 0; break; }
      for (int j = 1; j <= k; j++) if (((unsigned char)text[i + j] & 0xC0) != 0x80) ok = false;
      i += (size_t)k + 1;
    }
    if (!ok) {
      static char u[16400];
      size_t o = 0;
      for (size_t i = 0; i < n && o < sizeof u - 3; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c < 0x80) u[o++] = (char)c;
        else { u[o++] = (char)(0xC0 | (c >> 6)); u[o++] = (char)(0x80 | (c & 0x3F)); }
      }
      if (o > sizeof text - 200) o = sizeof text - 200;
      memcpy(text, u, o);
      n = o;
      text[n] = 0;
    }
  }
  if (e != NULL) {
    snprintf(text + n, sizeof text - n, "%s%s", n ? "\n" : "", e->errmess);
  } else if (n == 0) {
    snprintf(text, sizeof text, "%s", "Done (no output).");
  }
  (void)_swix(OS_File, _INR(0, 1), 6L, out);
  {
    _kernel_oserror *r = _swix(AI_ToolResult, _INR(1, 3), call, text, e != NULL ? 1L : 0L);
    char line[300];
    long s = 1;
    snprintf(line, sizeof line, "AIRun: call %ld: %s (%zu bytes)%s%s", call, cmd, n, r ? ": " : "", r ? r->errmess : "");
    (void)_swix(OS_ReadSysInfo, _INR(0, 1) | _OUT(0), 87L, line, &s);
  }
  return e != NULL ? 1 : 0;
}
