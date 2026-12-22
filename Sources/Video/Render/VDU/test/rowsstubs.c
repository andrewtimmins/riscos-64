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
/* rowsstubs.c: the rest of the module, as far as rowstest's c.vdu,
 * c.putscaled, c.blockcopy and c.hline call it (as faultstubs.c): each function answers 0 (no error, nothing, none),
 * which is all a start of the module and a plot with no bands, no
 * changed box and no engines need.  Built without the module's headers,
 * so the signatures are not checked; AArch64's calling convention makes a
 * 0 in X0 every one of their answers. */

#include <stdbool.h>

/* What c.vars and c.splash keep. */
char vdu_mode[1024];
bool vdu_splash_hiding;

#define STUB(name) long name(void); long name(void) { return 0; }

STUB(bands_start)
STUB(bands_stop)
STUB(sprite_32k_index)
STUB(vdu5_char)
STUB(vdu5_init)
STUB(vdu_banks_init)
STUB(vdu_bell_entry)
STUB(vdu_box_on)
STUB(vdu_clear_graphics)
STUB(vdu_cur)
STUB(vdu_cur_draw_for)
STUB(vdu_cursors_remove)
STUB(vdu_cursors_restore)
STUB(vdu_default_colours)
STUB(vdu_default_ecf_pattern)
STUB(vdu_default_line_style)
STUB(vdu_define_ecf)
STUB(vdu_desk_text)
STUB(vdu_desktop)
STUB(vdu_desktop_follow)
STUB(vdu_desktop_reset)
STUB(vdu_desk_ws)
STUB(vdu_display_command)
STUB(vdu_display_mouse_box)
STUB(vdu_ecf_set)
STUB(vdu_engines_start)
STUB(vdu_gcol)
STUB(vdu_graphics_window)
STUB(vdu_line_style)
STUB(vdu_mode_pending)
STUB(vdu_modes_after_fault)
STUB(vdu_pointer_readback)
STUB(vdu_mode_run_pending)
STUB(vdu_modes_reset)
STUB(vdu_modes_started)
STUB(vdu_note_changed)
STUB(vdu_origin)
STUB(vdu_output_sprite)
STUB(vdu_palette_default)
STUB(vdu_palette_default_entry)
STUB(vdu_palette_greyscale)
STUB(vdu_palette_nearest)
STUB(vdu_palette_push)
STUB(vdu_palette_start)
STUB(vdu_palette_stop)
STUB(vdu_palette_unsent)
STUB(vdu_plot)
STUB(vdu_pointer_apply)
STUB(vdu_pointer_halt)
STUB(vdu_pointer_requested)
STUB(vdu_pointer_select)
STUB(vdu_pointer_start)
STUB(vdu_pointer_state)
STUB(vdu_pointer_stop)
STUB(vdu_pointer_tell)
STUB(vdu_present_final)
STUB(vdu_present_info)
STUB(vdu_read_character)
STUB(vdu_set_pal)
STUB(vdu_set_pal_flush)
STUB(vdu_set_pal_later)
STUB(vdu_set_pal_pending)
STUB(vdu_shown_final)
STUB(vdu_shown_info)
STUB(vdu_splash_end)
STUB(vdu_splash_error)
STUB(vdu_splash_hide)
STUB(vdu_splash_look)
STUB(vdu_splash_progress)
STUB(vdu_swap_text_colours)
STUB(vdu_swis_start)
STUB(vdu_swis_stop)
STUB(vdu_tcol)
STUB(vdu_tint)

/* c.ecf's two fixed pairs (only *VDUEngine's caller, c.hline's exported
 * lines, names them). */
unsigned vdu_ecf_no_effect[16], vdu_ecf_invert[16];

/* The unit always there and always given (the host is AArch64 Linux,
 * whose registers are the test's own), and the bands one after another in
 * the caller, as KernelLib's bands_run does with no workers. */
long _kernel_simd_begin(void);
long _kernel_simd_begin(void) { return 0; }
void _kernel_simd_end(void);
void _kernel_simd_end(void) { }
long _kernel_simd_variant(void);
long _kernel_simd_variant(void) { return 1; }

typedef void bands_fn_t(void *ctx, unsigned band, unsigned bands);
unsigned bands_for(void *b, unsigned long pixels, unsigned long per_band);
unsigned bands_for(void *b, unsigned long pixels, unsigned long per_band)
{
  unsigned long n = per_band != 0 ? pixels / per_band : 1;

  (void)b;
  return n < 1 ? 1u : n > 4 ? 4u : (unsigned)n;
}

void bands_run(void *b, bands_fn_t *fn, void *ctx, unsigned bands);
void bands_run(void *b, bands_fn_t *fn, void *ctx, unsigned bands)
{
  (void)b;
  for (unsigned k = 0; k < bands; k++)
    fn(ctx, k, bands);
}
