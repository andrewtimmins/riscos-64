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

/* stubs.c: what c.window calls outside itself, for the host test: the
 * tool sizes are the board's (1920 by 1080, two OS units a pixel), the
 * screen 3840 by 2160, regions and buffers nothing. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wimp.h"
#include "buffers.h"

_kernel_oserror wimp_err_bad_handle = { 0x288, "BadHandle" };
_kernel_oserror wimp_err_bad_parent = { 0x2AA, "BadParent" };
_kernel_oserror wimp_err_owner_window = { 0x29B, "OwnerWindow" };

static wimp_tools_t tools = {
  .dx = 2, .dy = 2, .xypixelsize = 2,
  .title_height = 44, .vscroll_width = 44, .hscroll_height = 44,
  .back_width = 44, .close_width = 44, .iconise_width = 44,
  .left_width = 44, .right_width = 44, .up_height = 44, .down_height = 44,
  .scroll_minlength = 32, .scroll_minxbar = 32, .scroll_minybar = 32,
  .iconbar_height = 132,
};
const wimp_tools_t *wimp_tools(void) { return &tools; }
/* The Classic icon bar's window, 132 high (desktest makes the icon bar). */
static wimp_iconbar_def_t iconbar_def = { .visible_y1 = 132, .extent_y1 = 132 };
const wimp_iconbar_def_t *wimp_tools_iconbar(void) { return &iconbar_def; }
void *wimp_buffer_get(unsigned bytes) { return calloc(1, bytes ? bytes : 1); }
void wimp_buffer_free(void *b) { free(b); }
bool wimp_buffer_holds(const void *b) { (void)b; return true; }
_kernel_oserror *wimp_buffer_error(void) { static _kernel_oserror e = { 0, "nomem" }; return &e; }
_kernel_oserror *wimp_buffers_describe(void) { return NULL; }
void wimp_win_buffer_retire(void *a) { free(a); }
void wimp_composite_all(void) {}
bool wimp_config_iconbar_flipped(void) { return false; }
void wimp_icon_drop_sprites(wimp_win_t *w) { (void)w; }
void wimp_icon_hold_text(wimp_win_t *w, unsigned i) { (void)w; (void)i; }
bool wimp_icon_set_text(wimp_win_t *w, unsigned i, const char *s, size_t n, size_t room)
{ (void)w; (void)i; (void)s; (void)n; (void)room; return true; }
void wimp_icon_drop_texts(wimp_win_t *w) { (void)w; }
bool wimp_iconise_button(void) { return false; }
void wimp_input_window_gone(wimp_win_t *w) { (void)w; }
void wimp_log(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); fputc('\n', stderr); }
void wimp_mark_screen(const wimp_box_t *b) { (void)b; }
void wimp_mark_window(wimp_win_t *w, const wimp_box_t *b) { (void)w; (void)b; }
void wimp_nocaret(wimp_win_t *w) { (void)w; }
void wimp_open_flush(void) {}
void wimp_open_mark(wimp_win_t *w) { (void)w; }
void wimp_region_add(wimp_region_t *r, const wimp_box_t *b) { (void)r; (void)b; }
const wimp_box_t *wimp_region_box(int at) { static wimp_box_t b; (void)at; return &b; }
void wimp_region_clear(wimp_region_t *r) { *r = REGION_NONE; }
void wimp_region_copy(wimp_region_t *to, wimp_region_t from) { (void)from; *to = REGION_NONE; }
bool wimp_region_empty(wimp_region_t r) { (void)r; return true; }
int wimp_region_first(wimp_region_t r) { (void)r; return REGION_NONE; }
void wimp_region_intersect_box(wimp_region_t *r, const wimp_box_t *b) { (void)r; (void)b; }
int wimp_region_next(int at) { (void)at; return REGION_NONE; }
void wimp_region_subtract(wimp_region_t *r, const wimp_box_t *b) { (void)r; (void)b; }
void wimp_region_subtract_region(wimp_region_t *r, wimp_region_t l) { (void)r; (void)l; }
bool wimp_region_take(wimp_region_t *r, wimp_box_t *o) { (void)r; (void)o; return false; }
void wimp_region_translate(wimp_region_t r, int32_t x, int32_t y) { (void)r; (void)x; (void)y; }
void wimp_screen_box(wimp_box_t *b) { b->x0 = 0; b->y0 = 0; b->x1 = 3840; b->y1 = 2160; }
const void *wimp_sprites_bad_area(const char **w) { (void)w; return NULL; }
bool wimp_task_anyone_wants(uint32_t a) { (void)a; return false; }
unsigned wimp_task_broadcast(uint32_t r, const void *b, size_t n) { (void)r; (void)b; (void)n; return 0; }
void wimp_task_bye(uint32_t a) { (void)a; }
/* The calling task (leaktest sets it, the others leave it NULL). */
wimp_task_t *stub_calling;
wimp_task_t *wimp_task_calling(void) { return stub_calling; }
void wimp_task_wake(wimp_task_t *t) { (void)t; }
unsigned wimp_text_width(const char *s) { return 16u * (unsigned)strlen(s); }
uint32_t wimp_threed_flags(void) { return 0; }
const char *wimp_valid_command(const char *v, char l) { (void)v; (void)l; return NULL; }
/* Since the drag test was written: surfaces, menus, the canvas, the
 * effects and the lock screen, none of which these tests have. */
void wimp_surface_window_gone(wimp_win_t *w) { (void)w; }
void wimp_menu_window_gone(const wimp_win_t *w) { (void)w; }
void wimp_canvas_box(wimp_box_t *b) { wimp_screen_box(b); }
void effects_opened(const wimp_win_t *w) { (void)w; }
void effects_closing(const wimp_win_t *w, bool to_bar) { (void)w; (void)to_bar; }
void effects_slide(const wimp_win_t *w) { (void)w; }
void wimp_overview_toggle(void) {}
bool wimp_screenlock_allows(const wimp_win_t *w) { (void)w; return true; }
/* Login sessions (c.session, built with WIMP_HOST_TEST): the task list
 * and what a switch calls outside it, which leaktest.c looks at. */
wimp_task_t *stub_tasks;
wimp_task_t *wimp_task_first(void) { return stub_tasks; }
int          stub_drag_cancels;
void         wimp_drag_cancel(void) { stub_drag_cancels++; }
uint32_t     stub_errorbox_session;
uint32_t     wimp_errorbox_session(const wimp_win_t *w) { (void)w; return stub_errorbox_session; }
int          stub_everything_again;
void         wimp_screenlock_everything_again(void) { stub_everything_again++; }
/* Since 04/12/2026: what c.desks (built with WIMP_HOST_TEST) calls, which
 * c.window now calls for every open (Doc.Plans.VirtualDesktops).  The
 * desktest's own checks set these; the other tests leave them alone. */
int32_t      wimp_caretdata[6] = { -1, -1, 0, 0, 0, 0 };
/* The caret set is the caret had: leaktest reads it back. */
void wimp_caret_set(const int32_t *b) { memcpy(wimp_caretdata, b, sizeof wimp_caretdata); }
uint32_t     wimp_input_word;
bool         wimp_running = true;
_kernel_oserror wimp_err_bad_task_handle = { 0x298, "BadTaskHandle" };
_kernel_oserror wimp_err_bad_reason_code = { 0x297, "BadReasonCode" };
bool stub_menu_up;
bool wimp_menu_up(void) { return stub_menu_up; }
void wimp_menu_close(void) { stub_menu_up = false; }
void wimp_planes_forget(void) {}
bool wimp_screenlock_on(void) { return false; }
wimp_task_t *wimp_task_find(int32_t h) { (void)h; return NULL; }
int32_t stub_posted[8];
int     stub_posts;
bool wimp_task_post_open(wimp_task_t *t, const int32_t *b)
{ (void)t; memcpy(stub_posted, b, sizeof stub_posted); stub_posts++; return true; }
static wimp_display_t stub_display = { .number = 0, .primary = true, .box = { 0, 0, 3840, 2160 } };
const wimp_display_t *wimp_display_at(int32_t x, int32_t y) { (void)x; (void)y; return &stub_display; }
const wimp_display_t *wimp_display_of(const wimp_box_t *b) { (void)b; return &stub_display; }
void wimp_lock(void) {}
void wimp_unlock(void) {}

/* The Classic look, the panel off (c.panel, c.frame, c.theme): what the
 * tests measure is the Wimp's own window code, 5.30's furniture. */
bool     wimp_theme_modern(void) { return false; }
bool     wimp_panel_on(void) { return false; }
int32_t  wimp_iconbar_reserve(void) { return tools.iconbar_height; }
void     wimp_panel_layout(wimp_win_t *bar) { (void)bar; }
void     wimp_panel_stale(void) {}
void     wimp_panel_window(const wimp_box_t *screen, wimp_box_t *visible) { (void)screen; *visible = (wimp_box_t){0}; }
void     wimp_panel_box(wimp_box_t *b) { *b = (wimp_box_t){0}; }
int32_t  wimp_panel_height(void) { return 0; }
int32_t  wimp_text_y(int32_t y0, int32_t height) { return y0 + height / 2; }
void     wimp_text(int32_t x, int32_t y, const char *s, unsigned fore, unsigned back, bool hc)
{
  (void)x, (void)y, (void)s, (void)fore, (void)back, (void)hc;
}
bool     wimp_panel_overflowed(unsigned i) { (void)i; return false; }
bool     wimp_panel_overflow_box(wimp_box_t *b) { (void)b; return false; }
/* The icon bar's own settings (c.barconf) as they start: nothing hidden. */
bool     wimp_bar_autohide(void) { return false; }
bool     wimp_bar_hidden(const wimp_win_t *bar, unsigned i) { (void)bar; (void)i; return false; }
void     wimp_bar_icon_names(const wimp_win_t *bar, unsigned i, const char **task, const char **key)
{
  (void)bar;
  (void)i;
  *task = *key = "";
}
int32_t  wimp_frame_title_furniture(void) { return 0; }
int32_t  wimp_frame_buttons_width(const wimp_win_t *w) { (void)w; return 0; }
unsigned wimp_frame_edges_at(const wimp_win_t *w, int32_t x, int32_t y) { (void)w; (void)x; (void)y; return 0; }
/* Seats (c.session's contexts, Doc.Plans.RDPServer 5.2): the state a
 * context switch moves is, for these tests, the menu's being up, the
 * caret and how many drags were cancelled, so leaktest can see each
 * seat keep its own. */
size_t wimp_ctx_xfer_all(uint8_t *blob, int op)
{
  uint8_t *at = blob;

  WIMP_CTX_XFER(at, op, stub_menu_up);
  WIMP_CTX_XFER(at, op, wimp_caretdata);
  WIMP_CTX_XFER(at, op, stub_drag_cancels);
  /* And the real per-seat state of the two files built here: the icon
   * bar (c.window) and the desktop showing (c.desks). */
  at += wimp_iconbar_ctx(blob != NULL ? at : NULL, op);
  at += wimp_desks_ctx(blob != NULL ? at : NULL, op);
  return (size_t)(at - blob);
}
int stub_use_seat = -1;
int wimp_ctx_use_seat(int seat) { int was = stub_use_seat; stub_use_seat = seat; return was; }
