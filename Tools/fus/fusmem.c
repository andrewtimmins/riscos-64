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

/* fusmem: memory totals (OS_ReadSysInfo 64) and every task's memory, uid and login
 * session (OS_Process 4, 20, 25), to a file: the phase 0 and 1 measurements of
 * Doc.Plans.FastUserSwitching 14.  Build with the SDK: riscos64-cc -O1 -o fusmem
 * fusmem.c; run with *WimpTask <path>.fusmem <file>. */
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "kernel.h"
#include "swis.h"

int main(int argc, char *argv[])
{
  /* -logoff: what the task manager's Log off does (Desktop.Switcher
   * c.shutdown, shutdown_log_off), for a test with no mouse. */
  if (argc > 1 && strcmp(argv[1], "-logoff") == 0) {
    if (_swix(0x81E02 /* Users_LogOff */, _IN(0), 1L) != NULL)
      return 1;
    return _swix(0x42682 /* TaskManager_Shutdown */, _IN(0), 9L) != NULL ? 2 : 0;
  }
  /* Phase 3: -create <name> (an account with no password, not an
   * administrator: Users_Create), -delete <name> (Users_Delete), -switch
   * <name> (Users_SwitchSession, no password), -sessions <file> (Users_
   * Enumerate with R0 bit 30), -end <id> (Users_LogOff 8),
   * -console <file> (the kernel's console ids and login session). */
  if (argc > 2 && strcmp(argv[1], "-create") == 0)
    return _swix(0x81E05, _INR(0, 3), argv[2], argv[2], 0L, 0L) != NULL ? 3 : 0;
  if (argc > 2 && strcmp(argv[1], "-delete") == 0)
    return _swix(0x81E06, _INR(0, 1), argv[2], 1L) != NULL ? 3 : 0;
  if (argc > 2 && strcmp(argv[1], "-switch") == 0)
    return _swix(0x81E15, _INR(0, 2), 0L, argv[2], 0L) != NULL ? 3 : 0;
  if (argc > 2 && strcmp(argv[1], "-end") == 0)      /* Users_LogOff 8, login session */
    return _swix(0x81E02, _INR(0, 1), 8L, atol(argv[2])) != NULL ? 3 : 0;
  if (argc > 2 && strcmp(argv[1], "-console") == 0) {  /* the kernel's console: ids, session */
    FILE *o = fopen(argv[2], "w");
    uint32_t ids[6] = { 0 };
    long n = 0, s = -1;
    if (o == NULL) return 1;
    (void)_swix(OS_Process, _INR(0, 3) | _OUT(0), 20L, -1L, ids, (long)sizeof ids, &n);
    (void)_swix(OS_Process, _INR(0, 2) | _OUT(0), 25L, -1L, -1L, &s);
    fprintf(o, "console uid %u euid %u login session %ld\n", ids[0], ids[1], s);
    fclose(o);
    return 0;
  }
  /* Phase 4: -notify <title> (Notify_Send, from the caller's login
   * session), -notices <file> (Notify_Read: the caller's session's list),
   * -run <path> (*Filer_Run, routed to the caller's session's Filer), -cli <command>
   * (any * command, in the caller's session). */
  if (argc > 2 && strcmp(argv[1], "-notify") == 0)
    return _swix(0x82800 /* Notify_Send */, _INR(0, 7), 0x10L /* silent */, "fusmem", argv[2],
                 "phase 4", 0L, 0L, 0L, 0L) != NULL ? 3 : 0;
  if (argc > 2 && strcmp(argv[1], "-notices") == 0) {
    FILE *o = fopen(argv[2], "w");
    long s = -1;
    if (o == NULL) return 1;
    (void)_swix(OS_Process, _INR(0, 2) | _OUT(0), 25L, 0L, -1L, &s);
    fprintf(o, "login session %ld\n", s);
    for (long i = 0;; i++) {
      uint8_t rec[2048]; long nid = -1, count = 0;
      if (_swix(0x82802 /* Notify_Read */, _INR(0, 2) | _OUTR(0, 1), i, rec, (long)sizeof rec,
                &nid, &count) != NULL || nid < 0)
        break;
      fprintf(o, "notice %ld of %ld: id %ld title %.64s\n", i, count, nid, (const char *)rec + 48);
    }
    fclose(o);
    return 0;
  }
  if (argc > 2 && strcmp(argv[1], "-cli") == 0) {      /* the rest as one * command */
    char line[300] = "";
    for (int i = 2; i < argc; i++) {          /* quoted again where it had spaces */
      bool q = strchr(argv[i], ' ') != NULL;
      if (strlen(line) + strlen(argv[i]) + 4 >= sizeof line) break;
      if (q) strcat(line, "\"");
      strcat(line, argv[i]);
      strcat(line, q ? "\" " : " ");
    }
    return _swix(OS_CLI, _IN(0), line) != NULL ? 3 : 0;
  }
  if (argc > 2 && strcmp(argv[1], "-run") == 0) {
    char line[300];
    snprintf(line, sizeof line, "Filer_Run %s", argv[2]);
    return _swix(OS_CLI, _IN(0), line) != NULL ? 3 : 0;
  }
  if (argc > 2 && strcmp(argv[1], "-sessions") == 0) {
    FILE *o = fopen(argv[2], "w");
    long n = 1L << 30;
    uint8_t b[56];
    if (o == NULL) return 1;
    while (_swix(0x81E08, _INR(0, 2) | _OUT(0), n, b, (long)sizeof b, &n) == NULL && n != -1) {
      uint32_t w[4]; char nm[34];
      memcpy(w, b, 12); memcpy(nm, b + 12, 33); nm[33] = 0; memcpy(&w[3], b + 52, 4);
      fprintf(o, "session %u uid %u flags %u name %s tasks %u\n", w[0], w[1], w[2], nm, w[3]);
    }
    fclose(o);
    return 0;
  }
  uint64_t t[12];
  long size = 0;
  FILE *f = argc > 1 ? fopen(argv[1], "w") : stdout;
  if (f == NULL) return 1;
  memset(t, 0, sizeof t);
  if (_swix(OS_ReadSysInfo, _INR(0, 2) | _OUT(0), 64L, t, (long)sizeof t, &size) == NULL)
    fprintf(f, "ram %llu free %llu pagecache %llu images %llu blockcache %llu rma %llu sysheap %llu appspace %llu private %llu\n",
            (unsigned long long)t[0] >> 10, (unsigned long long)t[1] >> 10, (unsigned long long)t[2] >> 10,
            (unsigned long long)t[3] >> 10, (unsigned long long)t[4] >> 10, (unsigned long long)t[5] >> 10,
            (unsigned long long)t[6] >> 10, (unsigned long long)t[7] >> 10, (unsigned long long)t[8] >> 10);
  long id = 0;
  uint8_t info[72];
  while (_swix(OS_Process, _INR(0, 2) | _OUT(0), 4L, id, info, &id) == NULL && id != 0) {
    uint64_t mem; char name[33]; long ls = -1; uint32_t ids[6] = {0};
    memcpy(&mem, info + 16, 8); memcpy(name, info + 24, 32); name[32] = 0;
    (void)_swix(OS_Process, _INR(0, 2) | _OUT(0), 25L, id, -1L, &ls);
    (void)_swix(OS_Process, _INR(0, 3), 20L, id, ids, (long)sizeof ids);
    fprintf(f, "task %ld %-24s %8lluK uid %u session %ld\n", id, name, (unsigned long long)mem >> 10, (unsigned)ids[1], ls);
  }
  if (f != stdout) fclose(f);
  return 0;
}
