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

/* qrtest.c: c.qrcode on this computer.  "qrtest <text> [mask]" prints
 * the version, the mask, the penalty and the symbol a row a line ('1'
 * dark); test.qrcheck compares it with another encoder's and decodes it
 * with zbar. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qrcode.h"

int main(int argc, char *argv[])
{
  static qr_t q;
  int         mask = argc > 2 ? atoi(argv[2]) : -1;

  if (argc < 2)
    return 2;
  if (!qr_encode((const unsigned char *)argv[1], strlen(argv[1]), mask, &q)) {
    printf("too long\n");
    return 1;
  }
  printf("%d %d %ld\n", q.version, q.mask, qr_penalty(&q));
  for (int y = 0; y < q.size; y++) {
    for (int x = 0; x < q.size; x++)
      putchar(q.dark[y][x] ? '1' : '0');
    putchar('\n');
  }
  return 0;
}
