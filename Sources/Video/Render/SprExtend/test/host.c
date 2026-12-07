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

/* host.c: c.jpeg on the host.  t_jpeg FILE [OUT] decodes FILE and
 * prints "info W H SOF GREY WORKSPACE" and then "ok W H" (the pixels,
 * RGBA, to OUT) or "error N MESSAGE".  KernelLib's bands are done here
 * one after another, last first, so that a band that reads another's
 * output shows up as a difference from a run in one band (BANDS=1). */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "image.h"
#include "jpegv.h"
#include "kernel.h"
#include "simd.h"

bands_t *se_bands = (bands_t *)1;

int _kernel_simd_begin(void) { return -1; }
void _kernel_simd_end(void) {}

/* Never called: there is no SIMD claim. */
void jpegv_idct_block(const int32_t *coef, const uint16_t *quant, uint8_t *out, unsigned stride)
{
  (void)coef; (void)quant; (void)out; (void)stride;
  abort();
}

unsigned jpegv_colour_row(const uint8_t *y, const uint8_t *cb, const uint8_t *cr, int halved,
                          uint8_t *rgba, unsigned width)
{
  (void)y; (void)cb; (void)cr; (void)halved; (void)rgba; (void)width;
  abort();
}

unsigned bands_for(bands_t *b, uint64_t pixels, uint64_t per_band)
{
  const char *e = getenv("BANDS");
  uint64_t    n = pixels / per_band;

  (void)b;
  if (e != NULL)
    return (unsigned)atoi(e);
  return n < 2 ? 1u : n > 4 ? 4u : (unsigned)n;
}

void bands_run(bands_t *b, bands_fn_t *fn, void *ctx, unsigned bands)
{
  (void)b;
  for (unsigned k = bands; k-- > 0; )
    fn(ctx, k, bands);
}

/* image_alloc and image_free as c.image has them. */
#define SPRITE_ROOM 60u

uint8_t *image_alloc(image_t *im, unsigned width, unsigned height)
{
  size_t bytes = (size_t)width * height * 4u;

  im->block = NULL;
  im->rgb = NULL;
  if (bytes == 0 || bytes > IMAGE_DECODE_LIMIT || (im->block = malloc(SPRITE_ROOM + bytes)) == NULL)
    return NULL;
  im->rgb = (uint8_t *)im->block + SPRITE_ROOM;
  return im->rgb;
}

void image_free(image_t *im)
{
  free(im->block);
  im->block = NULL;
  im->rgb = NULL;
}

int main(int argc, char **argv)
{
  FILE            *f;
  uint8_t         *data;
  long             length;
  image_t          im;
  _kernel_oserror *e;

  if (argc < 2 || (f = fopen(argv[1], "rb")) == NULL)
    return 2;
  fseek(f, 0, SEEK_END);
  length = ftell(f);
  fseek(f, 0, SEEK_SET);
  /* Exactly the file's bytes: anything read past them is AddressSanitizer's. */
  data = malloc(length > 0 ? (size_t)length : 1u);
  if (fread(data, 1, (size_t)length, f) != (size_t)length)
    return 2;
  fclose(f);

  e = jpeg_info(data, (size_t)length, &im);
  printf("info %u %u %u %d %zu\n", im.width, im.height, im.sof, im.greyscale, im.workspace);
  if (e != NULL) {
    printf("error %X %s\n", (unsigned)e->errnum, e->errmess);
    free(data);
    return 0;
  }
  e = jpeg_decode(data, (size_t)length, &im);
  if (e != NULL) {
    printf("error %X %s\n", (unsigned)e->errnum, e->errmess);
  } else {
    printf("ok %u %u\n", im.width, im.height);
    if (argc > 2 && (f = fopen(argv[2], "wb")) != NULL) {
      fwrite(im.rgb, 4, (size_t)im.width * im.height, f);
      fclose(f);
    }
  }
  image_free(&im);
  free(data);
  return 0;
}
