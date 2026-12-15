/* test/glue.c: compat/glue.c on the host, against the host's own librsvg
 * (2.52 or later, which has both the old calls glue.c uses and the new
 * ones it stands for) and HarfBuzz built with its GLib part: the same
 * pixels from rsvg_handle_render_document into viewports of other
 * shapes, the same intrinsic sizes, the same script codes.  test/runglue
 * builds and runs it. */
#include <librsvg/rsvg.h>
#include <hb-glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* compat/glue.c, built apart with its names given a t_ (runglue). */
int t_rsvg_handle_render_document(void *, void *, const RsvgRectangle *, void **);
int t_rsvg_handle_get_intrinsic_size_in_pixels(void *, double *, double *);
void *t_rsvg_handle_get_pixbuf_and_error(void *, void **);
unsigned t_hb_glib_script_to_script(int);

static const char svg[] =
  "<svg xmlns='http://www.w3.org/2000/svg' width='40' height='20'>"
  "<rect x='0' y='0' width='40' height='20' fill='#ff0000'/>"
  "<circle cx='30' cy='10' r='8' fill='#0000ff'/></svg>";

static int fails;

static int compare(RsvgHandle *h, double x, double y, double w, double hgt)
{
  cairo_surface_t *a = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 120, 90);
  cairo_surface_t *b = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 120, 90);
  cairo_t *ca = cairo_create(a), *cb = cairo_create(b);
  RsvgRectangle vp = { x, y, w, hgt };
  int ra = rsvg_handle_render_document(h, ca, &vp, NULL);
  int rb = t_rsvg_handle_render_document(h, cb, &vp, NULL);
  cairo_surface_flush(a);
  cairo_surface_flush(b);
  unsigned char *pa = cairo_image_surface_get_data(a), *pb = cairo_image_surface_get_data(b);
  int n = cairo_image_surface_get_stride(a) * 90, diff = 0;
  for (int i = 0; i < n; i++)
    if (abs(pa[i] - pb[i]) > 8)
      diff++;
  printf("viewport %g,%g %gx%g: real %d glue %d, %d bytes differ\n", x, y, w, hgt, ra, rb, diff);
  cairo_destroy(ca); cairo_destroy(cb);
  cairo_surface_destroy(a); cairo_surface_destroy(b);
  return ra == rb && diff < n / 200;
}

int main(void)
{
  GError *e = NULL;
  RsvgHandle *h = rsvg_handle_new_from_data((const guint8 *)svg, sizeof svg - 1, &e);
  if (!h) { printf("no handle\n"); return 1; }
  if (!compare(h, 0, 0, 120, 90)) fails++;
  if (!compare(h, 10, 5, 100, 20)) fails++;
  if (!compare(h, 0, 0, 30, 90)) fails++;
  double rw, rh, tw, th;
  int r1 = rsvg_handle_get_intrinsic_size_in_pixels(h, &rw, &rh);
  int r2 = t_rsvg_handle_get_intrinsic_size_in_pixels(h, &tw, &th);
  printf("intrinsic size: real %d %gx%g, glue %d %gx%g\n", r1, rw, rh, r2, tw, th);
  if (r1 != r2 || rw != tw || rh != th) fails++;
  GdkPixbuf *p = t_rsvg_handle_get_pixbuf_and_error(h, NULL);
  if (!p || gdk_pixbuf_get_width(p) != 40) fails++;
  int bad = 0;
  for (int s = 0; s < 170; s++)
    if (hb_glib_script_to_script((GUnicodeScript)s) != t_hb_glib_script_to_script(s))
      bad++;
  printf("scripts: %d of 170 differ\n", bad);
  if (bad) fails++;
  printf("glue: %d failed\n", fails);
  return fails != 0;
}
