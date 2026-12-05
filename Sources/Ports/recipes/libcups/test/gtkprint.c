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

/* gtkprint: a GTK 3 program printing through libcups (Doc.Plans.Printing
 * P6's proof).  It draws two pages with GtkPrintOperation (the API every
 * GTK program prints with; the pages are drawn with cairo in its
 * draw-page signal), has GTK make the PDF (the export action, which needs
 * no print backend: RiscOS-64's GTK has none yet), and prints it with
 * cupsPrintFile to the printer named (PrintSpool's "PDF" by default), as
 * GTK's CUPS backend would hand a job to libcups.
 *
 *   gtkprint [printer]
 *
 * Declared here rather than from GTK's headers, so that it builds against
 * the board's libraries alone. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void *gpointer;
typedef struct _GError { unsigned domain; int code; char *message; } GError;

extern int      gtk_init_check(int *argc, char ***argv);
extern void    *gtk_print_operation_new(void);
extern void     gtk_print_operation_set_n_pages(void *op, int n);
extern void     gtk_print_operation_set_export_filename(void *op, const char *filename);
extern void     gtk_print_operation_set_job_name(void *op, const char *name);
extern int      gtk_print_operation_run(void *op, int action, void *parent, GError **error);
extern void    *gtk_print_context_get_cairo_context(void *context);
extern double   gtk_print_context_get_width(void *context);
extern unsigned long g_signal_connect_data(gpointer instance, const char *signal, void (*handler)(void),
                                           gpointer data, void *destroy, int flags);
extern void     g_object_unref(gpointer object);

extern void cairo_set_source_rgb(void *cr, double r, double g, double b);
extern void cairo_rectangle(void *cr, double x, double y, double w, double h);
extern void cairo_fill(void *cr);
extern void cairo_stroke(void *cr);
extern void cairo_set_line_width(void *cr, double w);
extern void cairo_arc(void *cr, double xc, double yc, double r, double a1, double a2);
extern void cairo_move_to(void *cr, double x, double y);
extern void cairo_set_font_size(void *cr, double size);
extern void cairo_show_text(void *cr, const char *text);

typedef struct { char *name, *value; } cups_option_t;
extern int         cupsPrintFile(const char *, const char *, const char *, int, cups_option_t *);
extern const char *cupsLastErrorString(void);

#define GTK_PRINT_OPERATION_ACTION_EXPORT 3
#define GTK_PRINT_OPERATION_RESULT_APPLY  1

static void draw_page(void *op, void *context, int page, gpointer data)
{
  void  *cr = gtk_print_context_get_cairo_context(context);
  double w = gtk_print_context_get_width(context);
  char   line[80];

  (void)op;
  (void)data;
  cairo_set_source_rgb(cr, 0, 0, 0);
  cairo_set_font_size(cr, 24);
  cairo_move_to(cr, 40, 60);
  snprintf(line, sizeof line, "GTK 3 through libcups, page %d", page + 1);
  cairo_show_text(cr, line);
  cairo_set_line_width(cr, 3);
  cairo_rectangle(cr, 40, 90, w - 80, 300);
  cairo_stroke(cr);
  cairo_set_source_rgb(cr, page == 0 ? 0.9 : 0.1, 0.2, page == 0 ? 0.1 : 0.9);
  cairo_arc(cr, w / 2, 240, 100, 0, 6.2831853);
  cairo_fill(cr);
}

int main(int argc, char **argv)
{
  const char *printer = argc > 1 ? argv[1] : "PDF";
  char        path[256];
  void       *op;
  GError     *err = NULL;
  int         id, result;

  if (!gtk_init_check(&argc, &argv))
    fprintf(stderr, "gtkprint: no display; printing all the same\n");
  snprintf(path, sizeof path, "%s/gtkprint-%d.pdf", getenv("TMPDIR") != NULL ? getenv("TMPDIR") : "/tmp",
           (int)getpid());
  op = gtk_print_operation_new();
  gtk_print_operation_set_n_pages(op, 2);
  gtk_print_operation_set_job_name(op, "gtkprint");
  gtk_print_operation_set_export_filename(op, path);
  g_signal_connect_data(op, "draw-page", (void (*)(void))draw_page, NULL, NULL, 0);
  result = gtk_print_operation_run(op, GTK_PRINT_OPERATION_ACTION_EXPORT, NULL, &err);
  g_object_unref(op);
  if (result != GTK_PRINT_OPERATION_RESULT_APPLY) {
    printf("gtkprint: GTK could not make the PDF: %s\n", err != NULL ? err->message : "?");
    return 1;
  }
  id = cupsPrintFile(printer, path, "gtkprint", 0, NULL);
  if (id <= 0) {
    printf("gtkprint: cupsPrintFile: %s\n", cupsLastErrorString());
    return 1;
  }
  printf("gtkprint: job %d on %s\n", id, printer);
  unlink(path);
  return 0;
}
