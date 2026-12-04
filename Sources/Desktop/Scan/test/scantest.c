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

/* scantest: !Scan's image code (c.scanimg) on SANE's own test backend,
 * built for the host from the same release as the port (GNUmakefile).
 * Each mode the test backend makes (colour in one frame and in three,
 * grey at 8 and 16 bits, line art) is scanned, kept, written as PNG,
 * JPEG and Sprite, and read back and compared: the PNG by libpng, exactly;
 * the JPEG by libjpeg, its size and the mean difference; the Sprite by the
 * reader here, exactly, with its mode word's type and dpi. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <jpeglib.h>
#include <png.h>
#include <sane/sane.h>

#include "scanimg.h"

static int checks, failed;

#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                           printf(__VA_ARGS__); printf("\n"); } } while (0)

static scanimg_t img;

static SANE_Int option(SANE_Handle h, const char *name)
{
  const SANE_Option_Descriptor *d;

  for (SANE_Int i = 1; (d = sane_get_option_descriptor(h, i)) != NULL; i++)
    if (d->name != NULL && strcmp(d->name, name) == 0)
      return i;
  return -1;
}

static void set_string(SANE_Handle h, const char *name, const char *value)
{
  SANE_Int i = option(h, name);
  char     v[64];

  snprintf(v, sizeof v, "%s", value);
  CHECK(i > 0 && sane_control_option(h, i, SANE_ACTION_SET_VALUE, v, NULL) == SANE_STATUS_GOOD,
        "set %s to %s", name, value);
}

static void set_word(SANE_Handle h, const char *name, SANE_Word value)
{
  SANE_Int i = option(h, name);

  CHECK(i > 0 && sane_control_option(h, i, SANE_ACTION_SET_VALUE, &value, NULL) == SANE_STATUS_GOOD,
        "set %s to %d", name, value);
}

/* A scan into img, as !Scan reads one. */
static bool scan(SANE_Handle h)
{
  SANE_Parameters p;
  SANE_Byte       buf[4096];
  SANE_Int        n;
  SANE_Status     s;

  scanimg_free(&img);
  do {
    if (sane_start(h) != SANE_STATUS_GOOD || sane_get_parameters(h, &p) != SANE_STATUS_GOOD)
      return false;
    if (!scanimg_frame(&img, p.format, p.depth, p.bytes_per_line, p.pixels_per_line, p.lines, 75))
      return false;
    while ((s = sane_read(h, buf, sizeof buf, &n)) == SANE_STATUS_GOOD)
      scanimg_data(&img, buf, (size_t)n);
    if (s != SANE_STATUS_EOF)
      return false;
  } while (!p.last_frame);
  sane_cancel(h);
  scanimg_end(&img);
  return true;
}

static void check_png(const char *path)
{
  png_image pi;
  uint8_t  *back;

  memset(&pi, 0, sizeof pi);
  pi.version = PNG_IMAGE_VERSION;
  CHECK(png_image_begin_read_from_file(&pi, path), "PNG %s read", path);
  pi.format = img.channels == 1 ? PNG_FORMAT_GRAY : PNG_FORMAT_RGB;
  back = malloc(PNG_IMAGE_SIZE(pi));
  CHECK(back != NULL && png_image_finish_read(&pi, NULL, back, 0, NULL), "PNG %s pixels", path);
  CHECK((int)pi.width == img.width && (int)pi.height == img.height, "PNG %s size %ux%u, not %dx%d",
        path, pi.width, pi.height, img.width, img.height);
  CHECK(back != NULL && memcmp(back, img.pixels, (size_t)img.width * img.height * img.channels) == 0,
        "PNG %s pixels differ", path);
  free(back);
}

static void check_jpeg(const char *path)
{
  struct jpeg_decompress_struct d;
  struct jpeg_error_mgr         e;
  FILE                         *f = fopen(path, "rb");
  long                          diff = 0, n = 0;

  CHECK(f != NULL, "JPEG %s opened", path);
  if (f == NULL)
    return;
  d.err = jpeg_std_error(&e);
  jpeg_create_decompress(&d);
  jpeg_stdio_src(&d, f);
  jpeg_read_header(&d, TRUE);
  jpeg_start_decompress(&d);
  CHECK((int)d.output_width == img.width && (int)d.output_height == img.height &&
        d.output_components == img.channels, "JPEG %s shape", path);
  CHECK(d.density_unit == 1 && d.X_density == 75, "JPEG %s density %d %d", path, d.density_unit,
        d.X_density);
  {
    uint8_t *row = malloc((size_t)d.output_width * d.output_components);
    while (d.output_scanline < d.output_height) {
      const uint8_t *want = img.pixels + (size_t)d.output_scanline * img.width * img.channels;
      jpeg_read_scanlines(&d, &row, 1);
      for (unsigned i = 0; i < d.output_width * d.output_components; i++, n++)
        diff += abs((int)row[i] - (int)want[i]);
    }
    free(row);
  }
  jpeg_finish_decompress(&d);
  jpeg_destroy_decompress(&d);
  fclose(f);
  CHECK(n > 0 && diff / n < 32, "JPEG %s mean difference %ld", path, n ? diff / n : -1);
}

static uint32_t get32(const uint8_t *p)
{
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* A sprite file read as a RISC OS program would: the area's offsets with
 * no size word, then the first sprite. */
static void check_sprite(const char *path)
{
  FILE    *f = fopen(path, "rb");
  uint8_t *d;
  long     n;

  CHECK(f != NULL, "Sprite %s opened", path);
  if (f == NULL)
    return;
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  rewind(f);
  d = malloc((size_t)n);
  CHECK(fread(d, 1, (size_t)n, f) == (size_t)n, "Sprite read");
  fclose(f);
  CHECK(get32(d) == 1 && get32(d + 4) == 16 && get32(d + 8) == (uint32_t)n + 4,
        "Sprite %s area header %u %u %u", path, get32(d), get32(d + 4), get32(d + 8));
  {
    const uint8_t *s = d + get32(d + 4) - 4;
    uint32_t       mode = get32(s + 40), type = mode >> 27;
    unsigned       bpp = type == 6 ? 32 : type == 4 ? 8 : 0;
    unsigned       words = get32(s + 16) + 1, lines = get32(s + 20) + 1;
    unsigned       lastbit = get32(s + 28);
    const uint8_t *pix = s + get32(s + 32);
    int            width = (int)((words * 32 - (31 - lastbit)) / (bpp ? bpp : 1));
    bool           same = true;

    CHECK(get32(s) == (uint32_t)(n - 12), "Sprite %s size", path);
    CHECK(bpp == (img.channels == 1 ? 8u : 32u), "Sprite %s type %u", path, type);
    CHECK(((mode >> 1) & 0x1FFF) == 75 && ((mode >> 14) & 0x1FFF) == 75, "Sprite %s dpi", path);
    CHECK(width == img.width && (int)lines == img.height, "Sprite %s %dx%u, not %dx%d", path,
          width, lines, img.width, img.height);
    if (bpp == 8)
      CHECK(get32(s + 32) == 44 + 2048 && get32(s + 44 + 8 * 200) == 0xC8C8C800u,
            "Sprite %s palette", path);
    for (int y = 0; y < img.height && same && width == img.width; y++)
      for (int x = 0; x < img.width && same; x++) {
        const uint8_t *want = img.pixels + ((size_t)y * img.width + x) * img.channels;
        if (bpp == 8)
          same = pix[(size_t)y * words * 4 + x] == want[0];
        else
          same = memcmp(pix + ((size_t)y * words + x) * 4, want, 3) == 0;
      }
    CHECK(same, "Sprite %s pixels differ", path);
  }
  free(d);
}

static void round_trip(const char *what)
{
  char path[256];

  CHECK(img.pixels != NULL && img.height > 0, "%s: an image", what);
  if (img.pixels == NULL)
    return;
  snprintf(path, sizeof path, "%s.png", what);
  CHECK(scanimg_png(&img, path) == 0, "%s: PNG written", what);
  check_png(path);
  snprintf(path, sizeof path, "%s.jpg", what);
  CHECK(scanimg_jpeg(&img, path, 90) == 0, "%s: JPEG written", what);
  check_jpeg(path);
  snprintf(path, sizeof path, "%s.spr", what);
  CHECK(scanimg_sprite(&img, path) == 0, "%s: Sprite written", what);
  check_sprite(path);
}

int main(void)
{
  SANE_Int            version;
  const SANE_Device **list;
  SANE_Handle         h;

  CHECK(sane_init(&version, NULL) == SANE_STATUS_GOOD, "sane_init");
  CHECK(sane_get_devices(&list, SANE_TRUE) == SANE_STATUS_GOOD && list[0] != NULL, "devices");
  CHECK(sane_open("test:0", &h) == SANE_STATUS_GOOD, "open test:0");

  /* A small area, so the files are small: 40 by 30 mm at 75 dpi. */
  set_word(h, "resolution", SANE_FIX(75));
  set_word(h, "br-x", SANE_FIX(40));
  set_word(h, "br-y", SANE_FIX(30));
  set_string(h, "test-picture", "Color pattern");

  set_string(h, "mode", "Color");
  set_word(h, "depth", 8);
  CHECK(scan(h), "colour scan");
  CHECK(img.channels == 3 && img.width == 118 && img.height == 88, "colour %dx%d", img.width,
        img.height);
  round_trip("colour");

  /* Three frames, red, green and blue, into one image. */
  {
    scanimg_t one;
    set_word(h, "three-pass", SANE_TRUE);
    one = img;
    one.pixels = malloc((size_t)img.width * img.height * 3);
    memcpy(one.pixels, img.pixels, (size_t)img.width * img.height * 3);
    CHECK(scan(h), "three-pass scan");
    CHECK(img.channels == 3 && memcmp(one.pixels, img.pixels, (size_t)img.width * img.height * 3) == 0,
          "three frames make the one-frame image");
    free(one.pixels);
    set_word(h, "three-pass", SANE_FALSE);
    round_trip("threepass");
  }

  set_word(h, "depth", 16);
  CHECK(scan(h), "16-bit colour scan");
  CHECK(img.channels == 3 && img.width == 118, "16-bit colour %dx%d", img.width, img.height);
  round_trip("colour16");

  set_string(h, "mode", "Gray");
  set_word(h, "depth", 8);
  set_string(h, "test-picture", "Grid");
  CHECK(scan(h), "grey scan");
  CHECK(img.channels == 1, "grey has one channel");
  round_trip("grey");

  set_string(h, "mode", "Gray");
  set_word(h, "depth", 1);
  CHECK(scan(h), "line art scan");
  {
    bool two = true;
    for (size_t i = 0; i < (size_t)img.width * img.height; i++)
      two = two && (img.pixels[i] == 0 || img.pixels[i] == 255);
    CHECK(two, "line art is black and white");
  }
  round_trip("lineart");

  /* The preview's sprite area: 32 bpp, its header right. */
  {
    size_t   n = 0;
    uint8_t *a = scanimg_sprite_area(&img, &n);
    CHECK(a != NULL && get32(a) == n && get32(a + 4) == 1 && get32(a + 8) == 16 &&
          get32(a + 12) == n && (get32(a + 16 + 40) >> 27) == 6, "preview sprite area");
    free(a);
  }

  sane_close(h);
  sane_exit();
  scanimg_free(&img);
  printf("scantest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
