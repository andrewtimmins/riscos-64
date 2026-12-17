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
/* t_json: c.aijson on this computer (gmake test). */
#include <stdio.h>
#include <string.h>
#include "aijson.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
  static char mem[65536], out[4096];
  aij_arena_t a = { mem, sizeof mem, 0 };
  const char *t = "{\"name\": \"files_find\", \"arguments\": {\"name\": \"Let\\\"ter\", \"n\": 42, \"ok\": true, "
                  "\"u\": \"\\u00e9\\ud83d\\ude00\", \"l\": [1, 2, {\"x\": null}]}}";
  aij_t *v = aij_parse(&a, t, (size_t)-1, NULL);
  CHECK(v != NULL && v->type == AIJ_OBJECT);
  CHECK(!strcmp(aij_str(v, "name", ""), "files_find"));
  const aij_t *g = aij_get(v, "arguments");
  CHECK(!strcmp(aij_str(g, "name", ""), "Let\"ter"));
  CHECK(aij_num(g, "n", 0) == 42);
  CHECK(aij_bool(g, "ok", false));
  CHECK(!strcmp(aij_str(g, "u", ""), "\xc3\xa9\xf0\x9f\x98\x80"));
  CHECK(aij_get(g, "l")->count == 3);
  aij_write(v, out, sizeof out);
  aij_arena_t b = { mem + 32768, 32768, 0 };
  CHECK(aij_parse(&b, out, (size_t)-1, NULL) != NULL);
  a.used = 0;
  aij_t *c = aij_find_object(&a, "Sure. <tool_call>\n{\"name\": \"x\", \"arguments\": {}}\n</tool_call>", "<tool_call>");
  CHECK(c != NULL && !strcmp(aij_str(c, "name", ""), "x"));
  CHECK(aij_parse(&a, "{\"a\": }", (size_t)-1, NULL) == NULL);
  CHECK(aij_parse(&a, "[1, 2", (size_t)-1, NULL) == NULL);
  printf("t_json: %s\n", fails ? "FAILED" : "all passed");
  return fails != 0;
}
