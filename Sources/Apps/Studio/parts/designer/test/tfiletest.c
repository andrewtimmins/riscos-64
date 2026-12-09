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

/* tfiletest.c: the Templates reader and writer on the host, against
 * files 32-bit RISC OS wrote (every name on the command line), because a
 * reader agreeing with its own writer proves nothing.
 *
 * For each file:
 *   - read and written back unchanged, it must be the same bytes;
 *   - every window, packed in the canonical layout and unpacked again,
 *     must be the same window (so an edited window loses nothing), and
 *     how many pack to exactly their original bytes is counted;
 *   - the whole file written with every window marked edited must read
 *     back as the same windows, names, kinds and fonts.
 * Then the pieces: validation strings, text, indirection, fonts, a file
 * made from nothing.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tfile.h"

static int failures;

#define CHECK(what) \
  do { \
    if (!(what)) { \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #what); \
      failures++; \
    } \
  } while (0)

static uint8_t *load(const char *name, size_t *size)
{
  FILE    *in = fopen(name, "rb");
  uint8_t *data;
  long     n;

  if (in == NULL)
    return NULL;
  fseek(in, 0, SEEK_END);
  n = ftell(in);
  fseek(in, 0, SEEK_SET);
  data = malloc(n > 0 ? (size_t)n : 1);
  if (data != NULL && fread(data, 1, (size_t)n, in) != (size_t)n) {
    free(data);
    data = NULL;
  }
  fclose(in);
  *size = (size_t)n;
  return data;
}

static unsigned files, identical, windows, canonical, unparsed, others, fonts_seen;

static void one_file(const char *name)
{
  size_t     size = 0, out_size = 0;
  uint8_t   *data = load(name, &size), *out = NULL;
  tf_file_t *f = NULL, *g = NULL;
  tf_error_t e;
  uint32_t   i;

  if (data == NULL) {
    printf("FAIL cannot read %s\n", name);
    failures++;
    return;
  }
  files++;
  if ((e = tf_read(data, size, &f)) != TF_OK) {
    printf("FAIL %s: %s\n", name, tf_error_text(e));
    failures++;
    free(data);
    return;
  }
  /* Unchanged: byte for byte. */
  CHECK(tf_write(f, &out, &out_size) == TF_OK);
  if (out != NULL && out_size == size && memcmp(out, data, size) == 0) {
    identical++;
  } else {
    printf("FAIL %s: written back differently (%zu bytes, was %zu)\n", name, out_size, size);
    failures++;
  }
  free(out);
  out = NULL;
  fonts_seen += f->nfonts;

  /* Each window through the canonical layout. */
  for (i = 0; i < f->nentries; i++) {
    tf_entry_t  *entry = &f->entries[i];
    uint8_t     *packed = NULL;
    uint32_t     bytes = 0;
    tf_window_t *again = NULL;

    if (entry->kind != TF_KIND_WINDOW) {
      others++;
      continue;
    }
    if (entry->win == NULL) {
      unparsed++;
      continue;
    }
    windows++;
    CHECK(tf_window_pack(entry->win, &packed, &bytes) == TF_OK);
    if (packed == NULL)
      continue;
    if (bytes == entry->raw_size && memcmp(packed, entry->raw, bytes) == 0)
      canonical++;
    CHECK(tf_window_unpack(packed, bytes, &again) == TF_OK);
    if (again == NULL || !tf_window_equal(entry->win, again)) {
      char n[TF_NAME + 1];

      tf_entry_name(entry, n);
      printf("FAIL %s: window %s changed by packing\n", name, n);
      failures++;
    }
    tf_window_free(again);
    free(packed);
    entry->dirty = true;
  }

  /* The whole file, every window rewritten. */
  CHECK(tf_write(f, &out, &out_size) == TF_OK);
  if (out != NULL && tf_read(out, out_size, &g) == TF_OK) {
    CHECK(g->nentries == f->nentries);
    CHECK(g->nfonts == f->nfonts);
    CHECK(g->nfonts == 0 || memcmp(g->fonts, f->fonts, (size_t)f->nfonts * TF_FONT) == 0);
    for (i = 0; i < f->nentries && i < g->nentries; i++) {
      CHECK(f->entries[i].kind == g->entries[i].kind);
      CHECK(memcmp(f->entries[i].name, g->entries[i].name, TF_NAME) == 0);
      if (f->entries[i].win != NULL)
        CHECK(g->entries[i].win != NULL &&
              tf_window_equal(f->entries[i].win, g->entries[i].win));
      else
        CHECK(f->entries[i].raw_size == g->entries[i].raw_size &&
              memcmp(f->entries[i].raw, g->entries[i].raw, f->entries[i].raw_size) == 0);
    }
  } else {
    printf("FAIL %s: the rewritten file does not read\n", name);
    failures++;
  }
  tf_free(g);
  free(out);
  tf_free(f);
  free(data);
}

static void pieces(void)
{
  char        got[64];
  char       *v;
  tf_icon_t   icon;
  tf_file_t  *f, *g = NULL;
  tf_entry_t  entry;
  uint8_t    *out = NULL;
  size_t      size = 0;
  uint32_t    w = 0, h = 0;

  /* Validation strings (s.Wimp05, findcommand). */
  CHECK(tf_valid_get("R5,3;Sgright,pgright", 'S', got, sizeof got) &&
        strcmp(got, "gright,pgright") == 0);
  CHECK(tf_valid_get("r6;nOK", 'N', got, sizeof got) && strcmp(got, "OK") == 0);
  CHECK(!tf_valid_get("Pptr_write;A0-9", 'N', got, sizeof got));
  /* An escaped semicolon is part of its command, and the N inside the A
   * command's argument is not a command. */
  CHECK(tf_valid_get("A0-9\\;N;Kta", 'K', got, sizeof got) && strcmp(got, "ta") == 0);
  CHECK(!tf_valid_get("A0-9\\;N;Kta", 'N', got, sizeof got));
  CHECK(!tf_valid_get(NULL, 'N', got, sizeof got));
  v = tf_valid_set("R5,3", 'N', "save");
  CHECK(v != NULL && strcmp(v, "R5,3;Nsave") == 0);
  free(v);
  v = tf_valid_set("R5,3;Nsave;Kta", 'N', "load");
  CHECK(v != NULL && strcmp(v, "R5,3;Nload;Kta") == 0);
  free(v);
  v = tf_valid_set("R5,3;Nsave;Kta", 'N', NULL);
  CHECK(v != NULL && strcmp(v, "R5,3;Kta") == 0);
  free(v);
  v = tf_valid_set(NULL, 'N', "first");
  CHECK(v != NULL && strcmp(v, "Nfirst") == 0);
  free(v);
  v = tf_valid_set("Nonly", 'N', NULL);
  CHECK(v != NULL && strcmp(v, "") == 0);
  free(v);

  /* Text in the icon, and what indirection does to it. */
  memset(&icon, 0, sizeof icon);
  icon.flags = TF_IF_TEXT | TF_IF_SPRITE;
  icon.text_term = icon.valid_term = -1;
  CHECK(tf_icon_set_text(&icon, "twelve chars") == TF_OK);
  tf_icon_text(&icon, got, sizeof got);
  CHECK(strcmp(got, "twelve chars") == 0);
  CHECK(tf_icon_set_text(&icon, "thirteen char") == TF_E_RANGE);
  CHECK(tf_icon_set_valid(&icon, "R5") == TF_E_RANGE);
  CHECK(tf_icon_set_text(&icon, "optoff") == TF_OK);
  CHECK(tf_icon_indirect(&icon, 4) == TF_OK);
  CHECK((icon.flags & TF_IF_INDIRECTED) != 0 && tf_icon_buffer(&icon) == 7);
  CHECK(icon.valid != NULL && strcmp(icon.valid, "Soptoff") == 0);
  tf_icon_text(&icon, got, sizeof got);
  CHECK(strcmp(got, "optoff") == 0);
  CHECK(tf_icon_indirect(&icon, 4) == TF_E_RANGE);
  CHECK(tf_icon_set_text(&icon, "a longer text than before") == TF_OK);
  CHECK(tf_icon_buffer(&icon) == 26);
  CHECK(tf_icon_set_buffer(&icon, 10) == TF_E_RANGE);
  CHECK(tf_icon_set_buffer(&icon, 40) == TF_OK && tf_icon_buffer(&icon) == 40);
  CHECK(tf_icon_set_valid(&icon, NULL) == TF_OK && icon.valid == NULL);
  tf_icon_free(&icon);

  /* A file made from nothing: one window, one font, read back. */
  f = tf_new();
  CHECK(f != NULL);
  memset(&entry, 0, sizeof entry);
  entry.kind = TF_KIND_WINDOW;
  tf_entry_set_name(&entry, "main");
  entry.win = tf_window_new();
  entry.win->flags = TF_WF_NEWFORMAT | TF_WF_TITLE_ICON | TF_WF_MOVEABLE;
  entry.win->title.flags = TF_IF_TEXT;
  entry.win->title.text_term = entry.win->title.valid_term = -1;
  CHECK(tf_icon_set_text(&entry.win->title, "Hello") == TF_OK);
  entry.win->icons = calloc(1, sizeof(tf_icon_t));
  entry.win->nicons = 1;
  entry.win->icons[0].flags = TF_IF_TEXT;
  entry.win->icons[0].text_term = entry.win->icons[0].valid_term = -1;
  CHECK(tf_icon_set_text(&entry.win->icons[0], "Name") == TF_OK);
  CHECK(tf_icon_indirect(&entry.win->icons[0], 20) == TF_OK);
  CHECK(tf_icon_set_valid(&entry.win->icons[0], "Nname") == TF_OK);
  CHECK(tf_insert(f, 0, &entry) == TF_OK);
  CHECK(tf_font_use(f, "Homerton.Medium", 192, 192) == 1);
  CHECK(tf_font_use(f, "Trinity.Medium", 160, 160) == 2);
  CHECK(tf_font_use(f, "Homerton.Medium", 192, 192) == 1);
  CHECK(tf_write(f, &out, &size) == TF_OK);
  /* 16 header, one index entry, the zero word, 88 + 32, "Name" and
   * "Nname" with their terminators, two fonts. */
  CHECK(size == 16 + 24 + 4 + 88 + 32 + 5 + 6 + 2 * 48);
  CHECK(out != NULL && tf_word(out) == size - 2 * 48);
  CHECK(out != NULL && tf_read(out, size, &g) == TF_OK);
  if (g != NULL) {
    CHECK(tf_find(g, "main") == 0 && tf_find(g, "other") == -1);
    CHECK(g->entries[0].win != NULL && tf_window_equal(g->entries[0].win, f->entries[0].win));
    CHECK(tf_font_get(g, 2, got, &w, &h) && strcmp(got, "Trinity.Medium") == 0 &&
          w == 160 && h == 160);
    CHECK(!tf_font_get(g, 3, got, &w, &h));
    /* The Wimp's own rule for where the icon's strings are. */
    CHECK(tf_word(out + 44 + 88 + 20) == 88 + 32 && tf_word(out + 44 + 88 + 24) == 88 + 32 + 5);
    CHECK(out[44 + 88 + 32 + 4] == 13);
  }
  tf_free(g);
  free(out);
  tf_free(f);

  /* Rubbish is refused, not followed. */
  {
    uint8_t junk[64];

    memset(junk, 0xFF, sizeof junk);
    CHECK(tf_read(junk, sizeof junk, &g) != TF_OK && g == NULL);
    CHECK(tf_read(junk, 8, &g) == TF_E_SHORT);
  }
}

int main(int argc, char **argv)
{
  int i;

  for (i = 1; i < argc; i++)
    one_file(argv[i]);
  pieces();
  printf("tfiletest: %u files, %u written back byte for byte; %u windows, %u already in "
         "the canonical layout, %u not parsed; %u other entries; %u fonts\n",
         files, identical, windows, canonical, unparsed, others, fonts_seen);
  if (argc > 1 && files == 0)
    failures++;
  printf(failures == 0 ? "tfiletest: passed\n" : "tfiletest: %d FAILED\n", failures);
  return failures == 0 ? 0 : 1;
}
