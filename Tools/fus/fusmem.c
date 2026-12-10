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
#include <stdio.h>
#include <stdint.h>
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
