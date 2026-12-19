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

/* mimetest: c.mime on the host.  mimetest [-latin1] file...: each
 * message as !Mail's reading window would show it. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mime.h"

int main(int argc, char *argv[])
{
  bool utf8 = true;

  for (int i = 1; i < argc; i++) {
    FILE  *f;
    char  *b, *t;
    long   n;

    if (strcmp(argv[i], "-latin1") == 0) {
      utf8 = false;
      continue;
    }
    if ((f = fopen(argv[i], "rb")) == NULL)
      return 1;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = malloc((size_t)n + 1);
    if (b == NULL || fread(b, 1, (size_t)n, f) != (size_t)n)
      return 1;
    fclose(f);
    t = mime_message_text(b, (size_t)n, utf8);
    printf("=== %s\n%s\n", argv[i], t != NULL ? t : "(NULL)");
    free(t);
    free(b);
  }
  return 0;
}
