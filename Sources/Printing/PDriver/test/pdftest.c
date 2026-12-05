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

/* pdftest: PDriver's PDF writer on this computer.  Two A4 pages drawn as
 * an application would through the driver's parts (c.vdu, c.draw,
 * c.sprite): page 1 a red rectangle at the bottom left (OS_Plot 96+5),
 * a blue Draw-filled triangle with a curve, a stroked dashed green path,
 * VDU 5 text "Hello", a 4bpp sprite of 8x8 with a mask; page 2 two-up:
 * the same rectangle given twice, the second rotated a quarter turn. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pdriver.h"

void pd_job_fail(pd_job_t *job, const char *text) { (void)job; fprintf(stderr, "fail: %s\n", text); }
void pd_date(char out[24]) { strcpy(out, "D:20261205020000"); }
void pd_busy(bool on) { (void)on; }

static FILE *out;
static _kernel_oserror *wr(void *ctx, const void *p, size_t n)
{
  (void)ctx;
  fwrite(p, 1, n, out);
  return NULL;
}

static void rect(pd_job_t *job, int id, int x0, int y0, int x1, int y1, int a, int b, int c, int d,
                 int px, int py)
{
  pd_rect_t *r = &job->rects[job->nrects++];
  r->id = id;
  r->box[0] = x0; r->box[1] = y0; r->box[2] = x1; r->box[3] = y1;
  r->matrix[0] = a; r->matrix[1] = b; r->matrix[2] = c; r->matrix[3] = d;
  r->pos[0] = px; r->pos[1] = py;
  r->bg = 0xFFFFFF00u;
}

static void draw_things(pd_job_t *job)
{
  /* red rectangle with OS_Plot */
  vdu_set_colour(job, false, 0x0000FF00u, 0);
  vdu_plot(job, 4, 100, 100);
  vdu_plot(job, 96 + 5, 400, 300);
  /* blue fill, Draw path: triangle with a curve, in Draw units */
  {
    int32_t path[] = { 2, 500 * 256, 100 * 256, 8, 900 * 256, 100 * 256,
                       6, 900 * 256, 300 * 256, 800 * 256, 500 * 256, 700 * 256, 500 * 256,
                       5, 0, 0 };
    uint64_t r[10] = { 0 };
    bool taken;
    r[0] = (uint64_t)(uintptr_t)path;
    vdu_set_colour(job, false, 0xFF000000u, 0);
    draw_intercept(job, r, 2, &taken);
  }
  /* green stroke, dashed, thick */
  {
    int32_t path[] = { 2, 100 * 256, 600 * 256, 8, 900 * 256, 700 * 256, 0, 0 };
    int32_t dash[] = { 0, 2, 20 * 256, 10 * 256 };
    uint8_t cj[16] = { 1, 1, 1, 0, 0, 0, 1, 0 };
    uint64_t r[10] = { 0 };
    bool taken;
    r[0] = (uint64_t)(uintptr_t)path;
    r[4] = 8 * 256;
    r[5] = (uint64_t)(uintptr_t)cj;
    r[6] = (uint64_t)(uintptr_t)dash;
    vdu_set_colour(job, false, 0x00CC0000u, 0);
    draw_intercept(job, r, 4, &taken);
  }
  /* VDU 5 text in black */
  {
    const char *s = "\x12\x00\x00" "\x05" "\x19\x04\x64\x00\x20\x03" "Hello, RISC OS";
    vdu_set_colour(job, false, 0, 0);
    for (size_t i = 0; i < 3 + 1 + 6 + 14; i++)
      vdu_byte(job, (unsigned char)s[i]);
  }
  /* a circle outline */
  vdu_set_colour(job, false, 0x80008000u, 0);
  vdu_plot(job, 4, 1100, 400);
  vdu_plot(job, 144 + 5, 1200, 400);
  /* sprite: 8x8 4bpp, new format 90 dpi, with a 1bpp mask; a checker */
  {
    static uint32_t area[256];
    uint32_t *sp;
    memset(area, 0, sizeof area);
    area[0] = sizeof area; area[1] = 1; area[2] = 16; area[3] = 16 + 44 + 64 + 32;
    sp = area + 4;
    sp[0] = 44 + 64 + 32;
    memcpy(&sp[1], "check\0\0\0\0\0\0\0", 12);
    sp[4] = 0; sp[5] = 7; sp[6] = 0; sp[7] = 31;
    sp[8] = 44; sp[9] = 44 + 32; sp[10] = 1 | (90 << 1) | (90 << 14) | (3u << 27);
    for (int y = 0; y < 8; y++) {
      uint32_t w = 0;
      for (int x = 0; x < 8; x++)
        w |= (uint32_t)(((x ^ y) & 1) ? 11 : 8) << (4 * x);
      sp[11 + y] = w;
      sp[11 + 8 + y] = (y == 0 || y == 7) ? 0x7E : 0xFF;
    }
    uint64_t r[10] = { 0 };
    int32_t scale[4] = { 8, 8, 1, 1 };
    bool taken;
    r[0] = 256 + 52;
    r[1] = (uint64_t)(uintptr_t)area;
    r[2] = (uint64_t)(uintptr_t)"check";
    r[3] = 1100; r[4] = 600; r[5] = 8;
    r[6] = (uint64_t)(uintptr_t)scale;
    sprite_intercept(job, r, &taken);
  }
}

int main(int argc, char **argv)
{
  pd_job_t *job = calloc(1, sizeof *job);
  int32_t a4[6] = { 595276, 841890, 0, 0, 595276, 841890 };

  memcpy(job->page, a4, sizeof a4);
  strcpy(job->title, "pdftest");
  job->g.charw = 16;
  job->g.charh = 32;

  /* page 1: the box at 2 cm, 2 cm, natural size */
  pdf_new_page(job);
  job->in_page = true;
  rect(job, 1, 0, 0, 1400, 1000, 65536, 0, 0, 65536, 56693, 56693);
  vdu_reset_rectangle(job, &job->rects[0]);
  draw_things(job);
  vdu_end_rectangle(job);
  job->in_page = false;
  job->nrects = 0;

  /* page 2: two-up, the second rotated by a quarter turn and half size */
  pdf_new_page(job);
  job->in_page = true;
  rect(job, 1, 0, 0, 1400, 1000, 32768, 0, 0, 32768, 28346, 500000);
  rect(job, 2, 0, 0, 1400, 1000, 0, 32768, -32768, 0, 400000, 100000);
  for (unsigned i = 0; i < 2; i++) {
    vdu_reset_rectangle(job, &job->rects[i]);
    draw_things(job);
    vdu_end_rectangle(job);
  }
  job->in_page = false;

  out = fopen(argc > 1 ? argv[1] : "test.pdf", "wb");
  if (out == NULL)
    return 1;
  _kernel_oserror *e = pdf_write_document(job, wr, NULL);
  fclose(out);
  if (e != NULL) {
    fprintf(stderr, "error %s\n", e->errmess);
    return 1;
  }
  printf("pdftest: %u pages, %u images written\n", job->npages, job->nimages);
  pdf_free_job_pages(job);
  free(job);
  return 0;
}
