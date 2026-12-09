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

/* modeltest.c: the Designer's editing model and its exports on the host.
 *
 * With a real Templates file (the first argument): an edit and its undo
 * must leave a file that is written byte for byte as it was read, and an
 * edit must change only the window it was made to.  Then, on a window
 * made here: the palette, selection, dragging with the grid, aligning,
 * distributing, duplicating, deleting, renumbering, properties, names in
 * the N command (and the indirection naming forces), undo and redo, the
 * windows of a file, and the C header and BASIC library.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "export.h"
#include "model.h"

static int failures, checks;

#define CHECK(what) \
  do { \
    checks++; \
    if (!(what)) { \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #what); \
      failures++; \
    } \
  } while (0)

static bool box_is(const dm_t *m, uint32_t icon, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
  const int32_t *b = dm_window(m)->icons[icon].box;

  if (b[0] == x0 && b[1] == y0 && b[2] == x1 && b[3] == y1)
    return true;
  printf("  icon %u is %d,%d,%d,%d\n", (unsigned)icon, b[0], b[1], b[2], b[3]);
  return false;
}

static bool same_bytes(const tf_file_t *f, const uint8_t *data, size_t size)
{
  uint8_t *out = NULL;
  size_t   n = 0;
  bool     same = tf_write(f, &out, &n) == TF_OK && n == size && memcmp(out, data, size) == 0;

  free(out);
  return same;
}

static void real_file(const char *name)
{
  FILE      *in = fopen(name, "rb");
  uint8_t   *data, *out = NULL;
  size_t     size, n = 0;
  tf_file_t *f = NULL, *g = NULL;
  dm_t      *m;
  uint32_t   i, edited = 0;
  bool       found = false;
  int32_t    was[4];

  if (in == NULL) {
    printf("FAIL cannot open %s\n", name);
    failures++;
    return;
  }
  data = malloc(1 << 20);
  size = fread(data, 1, 1 << 20, in);
  fclose(in);
  CHECK(tf_read(data, size, &f) == TF_OK);
  if (f == NULL)
    return;
  m = dm_new(f);
  for (i = 0; i < f->nentries && !found; i++)
    if (f->entries[i].win != NULL && f->entries[i].win->nicons >= 3) {
      edited = i;
      found = true;
    }
  CHECK(found);
  if (found) {
    CHECK(dm_choose(m, (int)edited) == DM_OK);
    CHECK(!dm_modified(m) && !dm_can_undo(m));
    memcpy(was, dm_window(m)->icons[1].box, sizeof was);
    dm_select(m, 1, DM_SELECT_ONLY);
    CHECK(dm_nudge(m, 4, -8) == DM_OK);
    CHECK(dm_modified(m) && dm_can_undo(m) && strcmp(dm_undo_name(m), "Move") == 0);
    CHECK(box_is(m, 1, was[0] + 4, was[1] - 8, was[2] + 4, was[3] - 8));
    CHECK(!same_bytes(f, data, size));

    /* Written and read back: the edited window is the model's, and every
     * other entry is the bytes it was. */
    CHECK(tf_write(f, &out, &n) == TF_OK && tf_read(out, n, &g) == TF_OK);
    if (g != NULL) {
      CHECK(g->nentries == f->nentries);
      for (i = 0; i < f->nentries && i < g->nentries; i++) {
        if (i == edited)
          CHECK(g->entries[i].win != NULL &&
                tf_window_equal(g->entries[i].win, f->entries[i].win));
        else
          CHECK(g->entries[i].raw_size == f->entries[i].raw_size &&
                memcmp(g->entries[i].raw, f->entries[i].raw, f->entries[i].raw_size) == 0);
      }
    }
    tf_free(g);
    free(out);

    /* Undone, the file is the one that was read, to the byte. */
    CHECK(dm_undo(m) == DM_OK);
    CHECK(!dm_modified(m) && dm_can_redo(m) && !dm_can_undo(m));
    CHECK(same_bytes(f, data, size));
    CHECK(dm_redo(m) == DM_OK && dm_modified(m));
    CHECK(box_is(m, 1, was[0] + 4, was[1] - 8, was[2] + 4, was[3] - 8));
    CHECK(dm_undo(m) == DM_OK && same_bytes(f, data, size));

    /* So is a rename undone, a window added and undone, one deleted and
     * undone, and a name given and taken back by undo. */
    CHECK(dm_window_rename(m, "renamed") == DM_OK && !same_bytes(f, data, size));
    CHECK(dm_undo(m) == DM_OK && same_bytes(f, data, size));
    CHECK(dm_window_new(m, "extra") == DM_OK && dm_current(m) == (int)f->nentries - 1);
    CHECK(dm_undo(m) == DM_OK && same_bytes(f, data, size) && dm_current(m) == (int)edited);
    CHECK(dm_window_delete(m) == DM_OK && !same_bytes(f, data, size));
    CHECK(dm_undo(m) == DM_OK && same_bytes(f, data, size) && dm_current(m) == (int)edited);
    for (i = 0; i < dm_window(m)->nicons; i++)
      if ((dm_window(m)->icons[i].flags & TF_IF_TEXT) != 0)
        break;
    if (i < dm_window(m)->nicons) {
      char got[DM_NAME_MAX + 1];

      CHECK(dm_icon_set_name(m, i, "first_text") == DM_OK);
      CHECK(dm_icon_name(m, i, got) && strcmp(got, "first_text") == 0);
      CHECK(dx_named(f) == 1);
      CHECK(dm_undo(m) == DM_OK && same_bytes(f, data, size) && dx_named(f) == 0);
    }
  }
  dm_free(m);
  tf_free(f);
  free(data);
}

static void made_window(void)
{
  tf_file_t *f = tf_new();
  dm_t      *m = dm_new(f);
  uint32_t   icon = 99, k, label, writable, action, option, sprite;
  char       got[64];
  int32_t    box[4];
  int        over;

  CHECK(dm_add_icon(m, DM_KIND_LABEL, 0, 0, &icon) == DM_E_NO_WINDOW);
  CHECK(dm_window_new(m, "anametoolong1") == DM_E_TOO_LONG);
  CHECK(dm_window_new(m, "two words") == DM_E_NAME);
  CHECK(dm_window_new(m, "prefs") == DM_OK);
  CHECK(dm_window_new(m, "prefs") == DM_E_DUPLICATE);
  CHECK(dm_current(m) == 0 && dm_window(m) != NULL && dm_window(m)->nicons == 0);
  tf_icon_text(&dm_window(m)->title, got, sizeof got);
  CHECK(strcmp(got, "prefs") == 0);

  /* The palette: every kind packs and unpacks to itself. */
  dm_set_grid(m, 8, true);
  for (k = 0; k < DM_KIND_COUNT; k++) {
    CHECK(dm_add_icon(m, (dm_kind_t)k, 13, -11 - 100 * (int32_t)k, &icon) == DM_OK);
    CHECK(icon == k && dm_selection_count(m) == 1 && dm_selected(m, k));
    /* 13 snaps to 16, -11 to -8. */
    CHECK(dm_window(m)->icons[k].box[0] == 16);
    CHECK(dm_window(m)->icons[k].box[3] % 8 == 0);
    CHECK(dm_kind_name((dm_kind_t)k)[0] != '\0');
  }
  {
    uint8_t     *packed = NULL;
    uint32_t     bytes = 0;
    tf_window_t *again = NULL;

    CHECK(tf_window_pack(dm_window(m), &packed, &bytes) == TF_OK);
    CHECK(tf_window_unpack(packed, bytes, &again) == TF_OK);
    CHECK(again != NULL && tf_window_equal(again, dm_window(m)));
    tf_window_free(again);
    free(packed);
  }
  label = DM_KIND_LABEL;
  writable = DM_KIND_WRITABLE;
  action = DM_KIND_ACTION;
  option = DM_KIND_OPTION;
  sprite = DM_KIND_SPRITE;
  CHECK(dm_window(m)->icons[writable].flags == 0x0700F135u);
  CHECK(strcmp(dm_window(m)->icons[writable].valid, "Pptr_write") == 0);
  CHECK(tf_icon_buffer(&dm_window(m)->icons[writable]) == 64);
  CHECK(dm_window(m)->icons[action].flags == 0x1701313Du);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "R5,3") == 0);
  CHECK((dm_window(m)->icons[label].flags & TF_IF_INDIRECTED) == 0);
  CHECK(strcmp(dm_window(m)->icons[option].valid, "Soptoff,opton") == 0);

  /* Hit testing and selection. */
  CHECK(box_is(m, action, 16, -364, 176, -312));
  CHECK(dm_icon_at(m, 20, -320) == (int)action);
  CHECK(dm_icon_at(m, 2000, 2000) == -1);
  dm_select_none(m);
  CHECK(dm_selection_count(m) == 0 && dm_selection_first(m) == -1);
  CHECK(dm_handle_at(m, 20, -320, 4, &over) == DM_H_MOVE && over == (int)action);
  dm_select(m, action, DM_SELECT_ONLY);
  CHECK(dm_handle_at(m, 177, -338, 4, &over) == DM_H_E && over == (int)action);
  CHECK(dm_handle_at(m, 14, -310, 4, &over) == DM_H_NW);
  CHECK(dm_handle_at(m, 96, -366, 4, &over) == DM_H_S);
  dm_select(m, label, DM_SELECT_TOGGLE);
  CHECK(dm_selection_count(m) == 2);
  dm_select(m, label, DM_SELECT_TOGGLE);
  CHECK(dm_selection_count(m) == 1 && dm_selection_first(m) == (int)action);
  box[0] = 0; box[1] = -200; box[2] = 600; box[3] = 0;
  dm_select_box(m, box, false);
  CHECK(dm_selection_count(m) == 2 && dm_selected(m, label) && dm_selected(m, writable));
  dm_select_all(m);
  CHECK(dm_selection_count(m) == DM_KIND_COUNT);

  /* A move by a drag: the selection's top left corner lands on the grid
   * however the pointer got there, and the whole drag is one step. */
  dm_select(m, action, DM_SELECT_ONLY);
  {
    unsigned steps = 0;

    while (dm_can_undo(m) && steps < 1000) {       /* count what is there */
      dm_undo(m);
      steps++;
    }
    while (dm_can_redo(m))
      dm_redo(m);
    dm_select(m, action, DM_SELECT_ONLY);
    CHECK(dm_drag_begin(m, DM_H_MOVE, 100, -330) == DM_OK && dm_dragging(m));
    CHECK(!dm_drag_to(m, 101, -331));              /* not far enough to leave the grid */
    CHECK(dm_drag_to(m, 105, -330));
    CHECK(box_is(m, action, 24, -364, 184, -312));
    CHECK(dm_drag_to(m, 131, -297));               /* +31, +33 */
    CHECK(box_is(m, action, 48, -332, 208, -280));
    dm_drag_end(m);
    CHECK(!dm_dragging(m) && strcmp(dm_undo_name(m), "Move") == 0);
    CHECK(dm_undo(m) == DM_OK && box_is(m, action, 16, -364, 176, -312));
    CHECK(dm_redo(m) == DM_OK && box_is(m, action, 48, -332, 208, -280));
    CHECK(dm_undo(m) == DM_OK);
    {
      unsigned now = 0;

      while (dm_can_undo(m) && now < 1000) {
        dm_undo(m);
        now++;
      }
      CHECK(now == steps);                         /* the drag was one step, now undone */
      while (now-- > 0)
        dm_redo(m);
    }
  }
  /* A drag that ends where it began is no step at all, nor one cancelled. */
  dm_select(m, action, DM_SELECT_ONLY);
  {
    const char *before = dm_undo_name(m);

    CHECK(dm_drag_begin(m, DM_H_MOVE, 0, 0) == DM_OK);
    CHECK(dm_drag_to(m, 40, 40));
    CHECK(dm_drag_to(m, 0, 0));
    dm_drag_end(m);
    CHECK(dm_undo_name(m) == before && box_is(m, action, 16, -364, 176, -312));
    CHECK(dm_drag_begin(m, DM_H_MOVE, 0, 0) == DM_OK);
    CHECK(dm_drag_to(m, 40, 40));
    dm_drag_cancel(m);
    CHECK(dm_undo_name(m) == before && box_is(m, action, 16, -364, 176, -312));
  }

  /* Sizing: the dragged edge snaps, the rest stay; an edge stops short
   * of the one opposite. */
  CHECK(dm_drag_begin(m, DM_H_E, 176, -338) == DM_OK);
  CHECK(dm_drag_to(m, 199, -300));
  CHECK(box_is(m, action, 16, -364, 200, -312));
  CHECK(dm_drag_to(m, -500, -300));
  CHECK(box_is(m, action, 16, -364, 16 + DM_MIN_SIZE, -312));
  dm_drag_end(m);
  CHECK(strcmp(dm_undo_name(m), "Resize") == 0);
  CHECK(dm_undo(m) == DM_OK && box_is(m, action, 16, -364, 176, -312));
  CHECK(dm_drag_begin(m, DM_H_SW, 16, -364) == DM_OK);
  CHECK(dm_drag_to(m, 5, -375));
  CHECK(box_is(m, action, 8, -376, 176, -312));
  dm_drag_end(m);
  CHECK(dm_undo(m) == DM_OK);
  /* With the grid off, exactly where it is put. */
  dm_set_grid(m, 8, false);
  CHECK(dm_drag_begin(m, DM_H_MOVE, 0, 0) == DM_OK && dm_drag_to(m, 3, -5));
  dm_drag_end(m);
  CHECK(box_is(m, action, 19, -369, 179, -317));
  CHECK(dm_undo(m) == DM_OK);
  dm_set_grid(m, 8, true);
  CHECK(dm_nudge(m, 1, 0) == DM_OK && box_is(m, action, 17, -364, 177, -312));
  CHECK(dm_undo(m) == DM_OK);

  /* Aligning: to the selection's own box. */
  CHECK(dm_align(m, DM_ALIGN_LEFT) == DM_E_NOTHING);
  box[0] = 100; box[1] = -40; box[2] = 300; box[3] = 0;
  CHECK(dm_icon_set_box(m, label, box) == DM_OK);
  dm_select(m, label, DM_SELECT_ONLY);
  dm_select(m, action, DM_SELECT_ADD);          /* 16,-364,176,-312 */
  CHECK(dm_align(m, DM_ALIGN_RIGHT) == DM_OK);
  CHECK(box_is(m, label, 100, -40, 300, 0) && box_is(m, action, 140, -364, 300, -312));
  CHECK(dm_undo(m) == DM_OK && box_is(m, action, 16, -364, 176, -312));
  CHECK(dm_align(m, DM_ALIGN_LEFT) == DM_OK && box_is(m, label, 16, -40, 216, 0));
  CHECK(dm_undo(m) == DM_OK);
  CHECK(dm_align(m, DM_ALIGN_HCENTRE) == DM_OK);
  CHECK(box_is(m, label, 58, -40, 258, 0) && box_is(m, action, 78, -364, 238, -312));
  CHECK(dm_undo(m) == DM_OK);
  CHECK(dm_align(m, DM_ALIGN_TOP) == DM_OK && box_is(m, action, 16, -52, 176, 0));
  CHECK(dm_undo(m) == DM_OK);
  CHECK(dm_align(m, DM_ALIGN_BOTTOM) == DM_OK && box_is(m, label, 100, -364, 300, -324));
  CHECK(dm_undo(m) == DM_OK);
  CHECK(dm_align(m, DM_ALIGN_VCENTRE) == DM_OK);
  CHECK(box_is(m, label, 100, -202, 300, -162) && box_is(m, action, 16, -208, 176, -156));
  CHECK(dm_undo(m) == DM_OK);
  CHECK(dm_same_size(m, true, true) == DM_OK && box_is(m, action, 16, -352, 216, -312));
  CHECK(dm_undo(m) == DM_OK);

  /* Distributing: three icons 40 wide at 0, 50 and 200 end up with the
   * same gap, the outer two where they were; and down the window. */
  CHECK(dm_distribute(m, false) == DM_E_NOTHING);
  box[0] = 0; box[1] = -40; box[2] = 40; box[3] = 0;
  CHECK(dm_icon_set_box(m, 0, box) == DM_OK);
  box[0] = 50; box[2] = 90; box[1] = -100; box[3] = -90;
  CHECK(dm_icon_set_box(m, 2, box) == DM_OK);
  box[0] = 200; box[2] = 240; box[1] = -300; box[3] = -240;
  CHECK(dm_icon_set_box(m, 1, box) == DM_OK);
  dm_select(m, 0, DM_SELECT_ONLY);
  dm_select(m, 1, DM_SELECT_ADD);
  dm_select(m, 2, DM_SELECT_ADD);
  CHECK(dm_distribute(m, false) == DM_OK);
  CHECK(box_is(m, 0, 0, -40, 40, 0) && box_is(m, 2, 100, -100, 140, -90) &&
        box_is(m, 1, 200, -300, 240, -240));
  /* Heights 40, 10 and 60 in 300: gaps of 95. */
  CHECK(dm_distribute(m, true) == DM_OK);
  CHECK(box_is(m, 0, 0, -40, 40, 0) && box_is(m, 2, 100, -145, 140, -135) &&
        box_is(m, 1, 200, -300, 240, -240));
  CHECK(dm_undo(m) == DM_OK && dm_undo(m) == DM_OK && box_is(m, 2, 50, -100, 90, -90));

  /* Properties. */
  CHECK(dm_icon_set_button(m, action, 16) == DM_E_RANGE);
  CHECK(dm_icon_set_button(m, action, 11) == DM_OK);
  CHECK(dm_window(m)->icons[action].flags == 0x1701B13Du);
  CHECK(dm_icon_set_esg(m, action, 5) == DM_OK);
  CHECK(dm_window(m)->icons[action].flags == 0x1705B13Du);
  CHECK(dm_icon_set_colours(m, action, 11, 0) == DM_OK);
  CHECK(dm_window(m)->icons[action].flags == 0x0B05B13Du);
  CHECK(dm_icon_set_flags(m, action, TF_IF_SHADED, TF_IF_SHADED) == DM_OK);
  CHECK((dm_window(m)->icons[action].flags & TF_IF_SHADED) != 0);
  CHECK(dm_icon_set_flags(m, action, TF_IF_INDIRECTED, 0) == DM_E_RANGE);
  CHECK(dm_undo(m) == DM_OK && dm_undo(m) == DM_OK && dm_undo(m) == DM_OK &&
        dm_undo(m) == DM_OK);
  CHECK(dm_window(m)->icons[action].flags == 0x1701313Du);
  CHECK(dm_icon_set_text(m, action, "A much longer caption") == DM_OK);
  CHECK(tf_icon_buffer(&dm_window(m)->icons[action]) == 22);
  CHECK(dm_icon_set_text(m, label, "thirteen char") == DM_E_TOO_LONG);
  CHECK(dm_icon_set_command(m, action, 'R', "6,3") == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "R6,3") == 0);
  CHECK(dm_icon_set_command(m, action, 'K', "ta") == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "R6,3;Kta") == 0);
  CHECK(dm_icon_set_command(m, action, 'R', NULL) == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "Kta") == 0);
  CHECK(dm_undo(m) == DM_OK && dm_undo(m) == DM_OK && dm_undo(m) == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "R5,3") == 0);
  CHECK(dm_icon_set_font(m, action, "Homerton.Bold", 192, 192) == DM_OK);
  CHECK((dm_window(m)->icons[action].flags >> 24) == 1 &&
        (dm_window(m)->icons[action].flags & TF_IF_FANCYFONT) != 0 && f->nfonts == 1);
  CHECK(dm_icon_set_colours(m, action, 7, 1) == DM_E_RANGE);
  CHECK(dm_icon_clear_font(m, action, 7, 1) == DM_OK);
  CHECK(dm_window(m)->icons[action].flags == 0x1701313Du);

  /* Names.  An indirected text icon just gains the command. */
  CHECK(dm_icon_set_name(m, action, "9lives") == DM_E_NAME);
  CHECK(dm_icon_set_name(m, action, "has space") == DM_E_NAME);
  CHECK(dm_icon_set_name(m, action, "Save") == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "R5,3;NSave") == 0);
  CHECK(dm_icon_name(m, action, got) && strcmp(got, "Save") == 0);
  /* A label that is not indirected becomes so, saying what it said. */
  CHECK(dm_icon_set_text(m, label, "Time server") == DM_OK);
  CHECK(!dm_icon_name(m, label, got));
  CHECK(dm_icon_set_name(m, label, "save") == DM_E_DUPLICATE);
  CHECK(dm_icon_set_name(m, label, "TimeLabel") == DM_OK);
  CHECK((dm_window(m)->icons[label].flags & TF_IF_INDIRECTED) != 0);
  CHECK(dm_window(m)->icons[label].flags == (0x17000211u | TF_IF_INDIRECTED));
  tf_icon_text(&dm_window(m)->icons[label], got, sizeof got);
  CHECK(strcmp(got, "Time server") == 0);
  CHECK(tf_icon_buffer(&dm_window(m)->icons[label]) == 12);
  CHECK(strcmp(dm_window(m)->icons[label].valid, "NTimeLabel") == 0);
  /* One undo takes the name and the indirection back together. */
  CHECK(dm_undo(m) == DM_OK);
  CHECK((dm_window(m)->icons[label].flags & TF_IF_INDIRECTED) == 0);
  tf_icon_text(&dm_window(m)->icons[label], got, sizeof got);
  CHECK(strcmp(got, "Time server") == 0 && dm_window(m)->icons[label].valid == NULL);
  CHECK(dm_redo(m) == DM_OK && dm_icon_name(m, label, got) && strcmp(got, "TimeLabel") == 0);
  /* A text-and-sprite icon that was not indirected keeps its sprite. */
  CHECK(dm_add_icon(m, DM_KIND_SPRITE, 400, -400, &icon) == DM_OK);
  CHECK(dm_icon_set_flags(m, icon, TF_IF_TEXT, TF_IF_TEXT) == DM_OK);
  CHECK(dm_icon_set_name(m, icon, "Picture") == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[icon].valid, "Sfile_xxx;NPicture") == 0);
  /* An icon with no text has nowhere to keep one. */
  CHECK(dm_icon_set_name(m, sprite, "Nowhere") == DM_E_NOT_TEXT);
  CHECK(dm_icon_set_name(m, sprite, "") == DM_OK);
  /* Taking a name away leaves the rest of the string. */
  CHECK(dm_icon_set_name(m, action, "") == DM_OK);
  CHECK(strcmp(dm_window(m)->icons[action].valid, "R5,3") == 0 &&
        !dm_icon_name(m, action, got));
  CHECK(dm_undo(m) == DM_OK && dm_icon_name(m, action, got));

  /* Duplicates have no name; deleting renumbers; renumbering moves. */
  dm_select(m, action, DM_SELECT_ONLY);
  dm_select(m, label, DM_SELECT_ADD);
  k = dm_window(m)->nicons;
  CHECK(dm_duplicate(m) == DM_OK && dm_window(m)->nicons == k + 2);
  CHECK(dm_selection_count(m) == 2 && dm_selected(m, k) && dm_selected(m, k + 1));
  CHECK(!dm_icon_name(m, k, got) && !dm_icon_name(m, k + 1, got));
  CHECK(strcmp(dm_window(m)->icons[k + 1].valid, "R5,3") == 0);
  CHECK(dm_window(m)->icons[k + 1].box[0] == dm_window(m)->icons[action].box[0] + 16);
  CHECK(dm_delete(m) == DM_OK && dm_window(m)->nicons == k && dm_selection_count(m) == 0);
  CHECK(dm_undo(m) == DM_OK && dm_undo(m) == DM_OK && dm_window(m)->nicons == k);
  CHECK(dm_renumber(m, action, 0) == DM_OK);
  CHECK(dm_icon_name(m, 0, got) && strcmp(got, "Save") == 0);
  CHECK(dm_icon_name(m, 1, got) && strcmp(got, "TimeLabel") == 0);
  CHECK(dm_renumber(m, 0, 5) == DM_OK && dm_icon_name(m, 5, got) && strcmp(got, "Save") == 0);
  CHECK(dm_icon_name(m, 0, got) && strcmp(got, "TimeLabel") == 0);
  CHECK(dm_renumber(m, 0, 99) == DM_E_RANGE);

  /* The window itself. */
  CHECK(dm_window_set_title(m, "Preferences for everything") == DM_OK);
  CHECK((dm_window(m)->title.flags & TF_IF_INDIRECTED) != 0);
  tf_icon_text(&dm_window(m)->title, got, sizeof got);
  CHECK(strcmp(got, "Preferences for everything") == 0);
  CHECK(dm_window_set_flags(m, TF_WF_CLOSE_ICON | TF_WF_BACK_ICON, TF_WF_CLOSE_ICON) == DM_OK);
  CHECK(dm_window(m)->flags == (0x84000012u | TF_WF_CLOSE_ICON));
  CHECK(dm_window_set_colour(m, TF_COL_WORK_BG, 0) == DM_OK && dm_window(m)->colours[3] == 0);
  CHECK(dm_window_set_colour(m, 9, 0) == DM_E_RANGE);
  CHECK(dm_window_set_min(m, 200, 100) == DM_OK && dm_window(m)->min_width == 200);
  CHECK(dm_window_set_work_button(m, 10) == DM_OK && dm_window(m)->work_flags == 0xA000u);
  box[0] = 0; box[1] = -900; box[2] = 1200; box[3] = 0;
  CHECK(dm_window_set_extent(m, box) == DM_OK && dm_window(m)->extent[1] == -900);
  box[2] = -1;
  CHECK(dm_window_set_extent(m, box) == DM_E_RANGE);
  CHECK(dm_window_rename(m, "choices") == DM_OK && tf_find(f, "choices") == 0);
  CHECK(dm_window_duplicate(m, "choices") == DM_E_DUPLICATE);
  CHECK(dm_window_duplicate(m, "second") == DM_OK && f->nentries == 2 && dm_current(m) == 1);
  CHECK(tf_window_equal(f->entries[0].win, f->entries[1].win));
  CHECK(dm_icon_set_name(m, 0, "") == DM_OK);

  /* The exports: icon 5 of "choices" is Save, icon 0 TimeLabel, and the
   * copy "second" kept Save and lost TimeLabel just now. */
  {
    char    *header = NULL;
    uint8_t *basic = NULL;
    size_t   size = 0, at;
    unsigned lines = 0, last = 0;
    bool     save = false, def = false, endproc = false;

    CHECK(dx_named(f) == 5);
    CHECK(dx_c_header(f, "Templates", &header, &size) == TF_OK);
    CHECK(header != NULL && strlen(header) == size);
    CHECK(strstr(header, "#ifndef TEMPLATES_ICONS_H\n#define TEMPLATES_ICONS_H\n") != NULL);
    CHECK(strstr(header, "\n/* Window \"choices\" */\n#define CHOICES_TIMELABEL 0\n"
                         "#define CHOICES_SAVE 5\n") != NULL);
    CHECK(strstr(header, "#define SECOND_SAVE 5\n") != NULL);
    CHECK(strstr(header, "SECOND_TIMELABEL") == NULL);
    CHECK(strstr(header, "#define CHOICES_PICTURE ") != NULL);
    CHECK(strstr(header, "\n#endif\n") != NULL);
    free(header);

    /* The BASIC library read as BASIC reads it: CR, line number, length. */
    CHECK(dx_basic(f, "Templates", &basic, &size) == TF_OK);
    for (at = 0; basic != NULL && at + 1 < size && basic[at] == 13 && basic[at + 1] != 0xFF;) {
      unsigned number = (unsigned)(basic[at + 1] << 8) | basic[at + 2], length = basic[at + 3];
      char     text[256];

      CHECK(length >= 4 && at + length <= size && number > last);
      if (length < 4)
        break;
      last = number;
      memcpy(text, basic + at + 4, length - 4);
      text[length - 4] = '\0';
      CHECK(strchr(text, 13) == NULL);
      if (strcmp(text, "choices_save%=5") == 0)
        save = true;
      if (strcmp(text, "\xDD \xF2templates_icons") == 0)
        def = true;
      if (strcmp(text, "\xE1") == 0)
        endproc = true;
      lines++;
      at += length;
    }
    CHECK(basic != NULL && at + 2 == size && basic[at] == 13 && basic[at + 1] == 0xFF);
    CHECK(save && def && endproc && lines == 4 + 2 + 5 + 1);
    free(basic);
  }

  /* Windows undone and redone; saved and modified. */
  dm_saved(m);
  CHECK(!dm_modified(m));
  CHECK(dm_window_delete(m) == DM_OK && f->nentries == 1 && dm_current(m) == 0);
  CHECK(dm_modified(m));
  CHECK(dm_undo(m) == DM_OK && f->nentries == 2 && dm_current(m) == 1 && !dm_modified(m));
  CHECK(dm_undo(m) == DM_OK && dm_modified(m));     /* the name taken from the copy */
  CHECK(dm_redo(m) == DM_OK && !dm_modified(m));
  /* A new edit after an undo forgets what could have been redone. */
  CHECK(dm_undo(m) == DM_OK && dm_can_redo(m));
  CHECK(dm_window_set_scroll(m, 0, -8) == DM_OK && !dm_can_redo(m) && dm_modified(m));
  CHECK(dm_redo(m) == DM_E_NOTHING);

  /* Everything written and read back is what the model holds. */
  {
    uint8_t   *out = NULL;
    size_t     size = 0;
    tf_file_t *g = NULL;

    CHECK(tf_write(f, &out, &size) == TF_OK && tf_read(out, size, &g) == TF_OK);
    if (g != NULL) {
      CHECK(g->nentries == 2 && g->nfonts == 1 && tf_find(g, "second") == 1);
      CHECK(tf_window_equal(g->entries[0].win, f->entries[0].win));
      CHECK(tf_window_equal(g->entries[1].win, f->entries[1].win));
    }
    tf_free(g);
    free(out);
  }

  /* Undo has a limit and does not mind reaching it. */
  for (k = 0; k < DM_UNDO_MAX + 50; k++)
    CHECK(dm_window_set_scroll(m, (int32_t)k, 0) == DM_OK);
  for (k = 0; dm_can_undo(m); k++)
    CHECK(dm_undo(m) == DM_OK);
  CHECK(k == DM_UNDO_MAX && dm_window(m)->scroll[0] == 49);

  dm_free(m);
  tf_free(f);
}

int main(int argc, char **argv)
{
  int i;

  for (i = 1; i < argc; i++)
    real_file(argv[i]);
  made_window();
  printf("modeltest: %d checks\n", checks);
  printf(failures == 0 ? "modeltest: passed\n" : "modeltest: %d FAILED\n", failures);
  return failures == 0 ? 0 : 1;
}
