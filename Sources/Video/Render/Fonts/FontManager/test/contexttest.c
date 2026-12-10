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


/* contexttest.c: host test of the per-thread current state (c.context).
 *
 * The fault it is for (09/12/2026): the current font and colours were one
 * set for the machine, and on a pre-emptive desktop another task's
 * ColourTrans_SetFontColours came between a task's own and its
 * Font_Paint, so words were painted in the other's colours.  Here the
 * interleavings that did it are played through font_ctx_select, which is
 * all font_lock does to choose: whatever thread B sets between A's
 * setting and A's painting, A finds what A set. */

#include <stdio.h>
#include <string.h>

#include "font.h"

void font_putdata_mono(font_out_t *o)
{
  (void)o;
}

static unsigned failures;

#define CHECK(what) \
  do { \
    if (!(what)) { \
      printf("contexttest: FAILED line %d: %s\n", __LINE__, #what); \
      failures++; \
    } \
  } while (0)

/* What ColourTrans_SetFontColours leaves in a thread's state: the RGB
 * colours, a pseudo-palette entry and the table marked invalid. */
static void set_colours(uint32_t bg, uint32_t fg)
{
  font_ctx->backcolour = 0;
  font_ctx->forecolour = (uint8_t)(fg & 15u);
  font_ctx->aliascolours = 14;
  font_ctx->setoutputdataflag = 0;
  font_ctx->currentRGB_b = bg;
  font_ctx->colours.currentRGB_f = fg;
  font_ctx->currentRGB_a = 14;
  font_ctx->pseudopalettes[fg & 15u].backRGB = bg;
  font_ctx->pseudopalettes[fg & 15u].foreRGB = fg;
  for (unsigned i = 0; i < 16; i++)
    font_ctx->pseudopalettes[fg & 15u].table[i] = fg + i;
  font_ctx->pseudopalette_made[fg & 15u] = true;
}

/* What Font_Paint's setoutputdata then reads. */
static bool paints_in(uint32_t bg, uint32_t fg)
{
  const font_psb_t *p = &font_ctx->pseudopalettes[font_ctx->forecolour];

  return font_ctx->currentRGB_b == bg && font_ctx->colours.currentRGB_f == fg &&
         font_ctx->pseudopalette_made[font_ctx->forecolour] && p->backRGB == bg &&
         p->foreRGB == fg && p->table[15] == fg + 15;
}

int main(void)
{
  /* initcache's state, for a caller that is no thread */
  font_ctx_select(0);
  CHECK(font_ctx->backcolour == 0 && font_ctx->forecolour == 1 && font_ctx->aliascolours == 14);
  CHECK(font_ctx->currentRGB_a == FONT_INVALID_RGB);
  CHECK(font_ctx->future.rgb_a == FONT_INVALID_RGB && font_ctx->future.fcol == 1);
  CHECK(font_ctx->current == 0);
  CHECK(font_ctx->blend_putdata == font_putdata_mono);
  CHECK(font_ctx->blend_outputdata == font_ctx->colours.outputdata);
  CHECK(font_ctx_count() == 1);

  /* A sets its colours and font; B, new, finds what A left (5.30's one
   * state), with a table pointer of its own */
  font_ctx_select(100);
  set_colours(0xFFFFFF00u, 0x00000000u);
  font_ctx->current = 7;
  font_ctx->future.font = 7;
  {
    const font_ctx_t *a = font_ctx;

    font_ctx_select(200);
    CHECK(font_ctx != a);
    CHECK(paints_in(0xFFFFFF00u, 0x00000000u) && font_ctx->current == 7);
    CHECK(font_ctx->blend_outputdata == font_ctx->colours.outputdata);
    CHECK(a->blend_outputdata == a->colours.outputdata);
  }

  /* the race: B sets other colours, the same pseudo-palette entry, and
   * another font between A's setting and A's paint */
  set_colours(0x11111100u, 0xEEEEEE00u + 0u);     /* entry 0, as A's */
  font_ctx->current = 9;
  font_ctx->setoutputdataflag = 1;                /* and painted: its table valid */
  font_ctx->colours.outputdata[15] = 0xEEEEEE00u;
  font_ctx->colours.bitsperpixel = 8;             /* into a sprite of another depth */
  font_ctx->clean_lines = false;
  font_ctx_select(100);
  CHECK(paints_in(0xFFFFFF00u, 0x00000000u));
  CHECK(font_ctx->current == 7 && font_ctx->future.font == 7);
  CHECK(font_ctx->setoutputdataflag == 0);        /* A's table is still to be made */
  CHECK(font_ctx->colours.bitsperpixel == 0 && font_ctx->clean_lines);
  /* and B's are B's still */
  font_ctx_select(200);
  CHECK(paints_in(0x11111100u, 0xEEEEEE00u) && font_ctx->current == 9);
  CHECK(font_ctx->setoutputdataflag == 1 && font_ctx->colours.outputdata[15] == 0xEEEEEE00u);

  /* many interleavings: each thread always finds its own */
  for (unsigned round = 0; round < 1000; round++) {
    uint64_t t = 1000 + (round * 7u) % 40u;
    uint32_t fg = (uint32_t)t << 8;

    font_ctx_select(t);
    if (round >= 40)
      CHECK(paints_in(~fg & 0xFFFFFF00u, fg));
    set_colours(~fg & 0xFFFFFF00u, fg);
  }
  CHECK(font_ctx_count() == 43);

  /* a task's end gives its state back; the current one's contents stay
   * for the next new thread to find */
  font_ctx_select(100);
  font_ctx_forget(100);
  CHECK(font_ctx_count() == 42);
  font_ctx_select(300);
  CHECK(paints_in(0xFFFFFF00u, 0x00000000u) && font_ctx->current == 7);
  CHECK(font_ctx->blend_outputdata == font_ctx->colours.outputdata);
  font_ctx_forget(555);                           /* one that has none */
  CHECK(font_ctx_count() == 43);

  /* tasks (tport, from tfont's dbdc09ba8): a thread's task is noted once;
   * a task's end gives back the state of every thread of it, and the lock
   * a thread of it held is known as the task's */
  {
    unsigned before;

    font_ctx_select(1001);
    font_ctx_set_task(77);
    font_ctx_select(1002);
    font_ctx_set_task(77);
    font_ctx_select(1003);
    CHECK(font_ctx_task() == 0);
    font_ctx_set_task(88);
    CHECK(font_ctx_task() == 88);
    CHECK(font_ctx_thread_of_task(1001, 77) && font_ctx_thread_of_task(1002, 77));
    CHECK(!font_ctx_thread_of_task(1003, 77) && !font_ctx_thread_of_task(1001, 0));
    CHECK(!font_ctx_thread_of_task(424242, 77));
    before = font_ctx_count();
    font_ctx_task_ended(77, 0);
    CHECK(font_ctx_count() == before - 2);
    CHECK(!font_ctx_thread_of_task(1001, 77) && font_ctx_thread_of_task(1003, 88));
    font_ctx_task_ended(88, 1003);
    CHECK(font_ctx_count() == before - 3);
    font_ctx_select(200);
  }

  /* more threads than states: the one used longest ago goes, the ones in
   * use stay.  200 is kept in use throughout. */
  for (uint64_t t = 5000; t < 5000 + 3 * FONT_CONTEXTS; t++) {
    font_ctx_select(200);
    CHECK(paints_in(0x11111100u, 0xEEEEEE00u) && font_ctx->current == 9);
    font_ctx_select(t);
    set_colours(0, (uint32_t)t << 8);
  }
  CHECK(font_ctx_count() == FONT_CONTEXTS);
  /* the latest are still there */
  for (uint64_t t = 5000 + 3 * FONT_CONTEXTS - 100; t < 5000 + 3 * FONT_CONTEXTS; t++) {
    font_ctx_select(t);
    CHECK(paints_in(0, (uint32_t)t << 8));
  }
  /* an early one lost its own and starts as a new thread does: with the
   * last caller's */
  font_ctx_select(5000);
  CHECK(paints_in(0, (uint32_t)(5000 + 3 * FONT_CONTEXTS - 1) << 8));
  CHECK(font_ctx_switches() > 0);

  if (failures != 0) {
    printf("contexttest: %u FAILED\n", failures);
    return 1;
  }
  printf("contexttest: passed (%u states, %llu changes of thread)\n", font_ctx_count(),
         (unsigned long long)font_ctx_switches());
  return 0;
}
