/* RiscOS-64 (recipes/abiword): not librsvg (its current releases are
 * Rust, which this machine does not build).  AbiWord's one use, its SVG
 * image class, gets a handle that refuses every document, so an SVG
 * picture in a document is not drawn; nothing else changes. */
#pragma once
#include <glib-object.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <cairo.h>
G_BEGIN_DECLS
typedef GObject RsvgHandle;
typedef struct { int width, height; gdouble em, ex; } RsvgDimensionData;
static inline RsvgHandle *rsvg_handle_new (void) { return (RsvgHandle *) g_object_new (G_TYPE_OBJECT, NULL); }
static inline gboolean rsvg_handle_write (RsvgHandle *h, const guchar *b, gsize n, GError **e)
{ (void) h; (void) b; (void) n; (void) e; return FALSE; }
static inline gboolean rsvg_handle_close (RsvgHandle *h, GError **e) { (void) h; (void) e; return FALSE; }
static inline void rsvg_handle_get_dimensions (RsvgHandle *h, RsvgDimensionData *d)
{ (void) h; d->width = d->height = 1; d->em = d->ex = 1; }
static inline gboolean rsvg_handle_render_cairo (RsvgHandle *h, cairo_t *cr) { (void) h; (void) cr; return FALSE; }
static inline GdkPixbuf *rsvg_handle_get_pixbuf (RsvgHandle *h) { (void) h; return NULL; }
G_END_DECLS
