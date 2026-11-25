/* glue.c: newer library calls that Debian's programs and libraries make,
 * done with what our older libraries already have, so they work instead
 * of being stubbed (tsweep, 25/11/2026: Doc.Plans.DebianApps-Compat 6.3).
 * Built into libdebstubs.so (mkappstore, and mkdebapp when a program
 * needs one of them); each is written from its library's documentation.
 * Our libraries are reached through dlsym, so libdebstubs.so needs none
 * of them: a program that never calls these never loads them.
 *
 *   librsvg 2.52's rsvg_handle_render_document,
 *     rsvg_handle_get_intrinsic_size_in_pixels and
 *     rsvg_handle_get_intrinsic_dimensions, and 2.59's
 *     rsvg_handle_get_pixbuf_and_error (71 applications): ours is
 *     2.40's, with rsvg_handle_get_dimensions and rsvg_handle_render_cairo
 *   HarfBuzz's hb_glib_script_to_script (113 applications): ours is
 *     built without its GLib part
 *
 * GLUE: rsvg_handle_render_document rsvg_handle_get_intrinsic_size_in_pixels
 * GLUE: rsvg_handle_get_intrinsic_dimensions rsvg_handle_get_pixbuf_and_error
 * GLUE: hb_glib_script_to_script
 *
 * GLUE_OFF_<name> leaves one out: the builder defines it when one of our
 * libraries has come to define the name itself.
 */

#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>

typedef int gboolean;
typedef struct {
  int width, height;
  double em, ex;
} RsvgDimensionData;
typedef struct {
  double x, y, width, height;
} RsvgRectangle;
typedef struct {
  double length;
  int unit;                     /* RsvgUnit: RSVG_UNIT_PX is 1 */
} RsvgLength;

static void *sym(const char *name)
{
  return dlsym(RTLD_DEFAULT, name);
}

/* The document's size in pixels, from 2.40's call; 0 if it has none. */
static int dims(void *handle, int *w, int *h)
{
  void (*get)(void *, RsvgDimensionData *) = (void (*)(void *, RsvgDimensionData *))sym("rsvg_handle_get_dimensions");
  RsvgDimensionData d = { 0, 0, 0, 0 };

  if (get == NULL || handle == NULL)
    return 0;
  get(handle, &d);
  *w = d.width;
  *h = d.height;
  return d.width > 0 && d.height > 0;
}

#ifndef GLUE_OFF_rsvg_handle_render_document
/* The whole document drawn into the viewport, scaled to fit it with its
 * proportions kept and centred (librsvg's documented behaviour). */
gboolean rsvg_handle_render_document(void *handle, void *cr, const RsvgRectangle *vp, void **error)
{
  void (*save)(void *) = (void (*)(void *))sym("cairo_save");
  void (*restore)(void *) = (void (*)(void *))sym("cairo_restore");
  void (*translate)(void *, double, double) = (void (*)(void *, double, double))sym("cairo_translate");
  void (*scale)(void *, double, double) = (void (*)(void *, double, double))sym("cairo_scale");
  gboolean (*render)(void *, void *) = (gboolean (*)(void *, void *))sym("rsvg_handle_render_cairo");
  int w, h;
  double s;
  gboolean ok;

  (void)error;
  if (!save || !restore || !translate || !scale || !render || vp == NULL || !dims(handle, &w, &h))
    return 0;
  s = vp->width / w < vp->height / h ? vp->width / w : vp->height / h;
  save(cr);
  translate(cr, vp->x + (vp->width - w * s) / 2, vp->y + (vp->height - h * s) / 2);
  scale(cr, s, s);
  ok = render(handle, cr);
  restore(cr);
  return ok;
}
#endif

#ifndef GLUE_OFF_rsvg_handle_get_intrinsic_size_in_pixels
gboolean rsvg_handle_get_intrinsic_size_in_pixels(void *handle, double *out_w, double *out_h)
{
  int w = 0, h = 0;
  gboolean ok = dims(handle, &w, &h);

  if (out_w) *out_w = ok ? w : 0;
  if (out_h) *out_h = ok ? h : 0;
  return ok;
}
#endif

#ifndef GLUE_OFF_rsvg_handle_get_intrinsic_dimensions
void rsvg_handle_get_intrinsic_dimensions(void *handle, gboolean *has_w, RsvgLength *out_w, gboolean *has_h,
                                          RsvgLength *out_h, gboolean *has_vb, RsvgRectangle *out_vb)
{
  int w = 0, h = 0;
  gboolean ok = dims(handle, &w, &h);

  if (has_w) *has_w = ok;
  if (out_w) { out_w->length = w; out_w->unit = 1; }
  if (has_h) *has_h = ok;
  if (out_h) { out_h->length = h; out_h->unit = 1; }
  if (has_vb) *has_vb = 0;
  if (out_vb) { out_vb->x = out_vb->y = 0; out_vb->width = w; out_vb->height = h; }
}
#endif

#ifndef GLUE_OFF_rsvg_handle_get_pixbuf_and_error
void *rsvg_handle_get_pixbuf_and_error(void *handle, void **error)
{
  void *(*get)(void *) = (void *(*)(void *))sym("rsvg_handle_get_pixbuf");

  (void)error;
  return get ? get(handle) : NULL;
}
#endif

#ifndef GLUE_OFF_hb_glib_script_to_script
/* GLib's script code to HarfBuzz's: both name scripts by ISO 15924. */
uint32_t hb_glib_script_to_script(int script)
{
  uint32_t (*to_iso)(int) = (uint32_t (*)(int))sym("g_unicode_script_to_iso15924");
  uint32_t (*from_tag)(uint32_t) = (uint32_t (*)(uint32_t))sym("hb_script_from_iso15924_tag");

  if (to_iso == NULL || from_tag == NULL)
    return 0;                   /* HB_SCRIPT_INVALID */
  return from_tag(to_iso(script));
}
#endif
