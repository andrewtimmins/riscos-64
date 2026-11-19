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

/* testuser: the board test's account (Doc.Plans.SSH 9, step 5), made and
 * deleted through the Users module as root, since useradd is not built
 * yet (Doc.Plans.Users2 step 11).  Not in the ROM.
 *
 *   testuser create <name> <password>    Users_Create, not an administrator
 *   testuser delete <name>               Users_Delete with the home */

#include <stdio.h>
#include <string.h>

#include "kernel.h"
#include "swis.h"

#define Users_Create 0x81E05
#define Users_Delete 0x81E06

int main(int argc, char **argv)
{
  _kernel_oserror *e = NULL;
  long             uid = 0;

  if (argc == 4 && strcmp(argv[1], "create") == 0) {
    e = _swix(Users_Create, _INR(0, 3) | _OUT(0), argv[2], "SSH test", 0L, argv[3], &uid);
    if (e == NULL)
      printf("testuser: %s made, uid %ld\n", argv[2], uid);
  } else if (argc == 3 && strcmp(argv[1], "delete") == 0) {
    e = _swix(Users_Delete, _INR(0, 1), argv[2], 1L);
    if (e == NULL)
      printf("testuser: %s deleted with the home\n", argv[2]);
  } else {
    fprintf(stderr, "Syntax: testuser create <name> <password> | delete <name>\n");
    return 2;
  }
  if (e != NULL) {
    fprintf(stderr, "testuser: %s\n", e->errmess);
    return 1;
  }
  return 0;
}
