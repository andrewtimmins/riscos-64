/* GTK - The GIMP Toolkit
 * gtkprintbackendriscos.c: RiscOS-64's print backend (Doc.Plans.Printing 7)
 * Copyright 2026 RISC OS Developments Ltd
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 */

/* The machine's printers in GTK's print dialogue.  The printers are
 * PrintSpool's, listed with cupsGetDests from RiscOS-64's own libcups
 * (recipes/libcups, which asks PrintSpool, no CUPS server); GTK draws the
 * job as PDF with cairo, and it goes to PrintSpool's queue with
 * cupsPrintFile, as LibreOffice's and Chromium's jobs do.  PrintSpool and
 * NetPrinters then do what they do for every job: an IPP printer that
 * takes PDF gets it, a raster-only one PWG raster drawn from it.
 *
 * GTK's own "cups" backend is not used: it drives CUPS's HTTP requests
 * itself, which our libcups does not answer (there is no server).  A
 * module, as GTK's backends are, so it serves every program that uses the
 * shared libgtk-3.so.0 (the ports built link=shared, and Debian's GTK
 * programs); a statically linked GTK program cannot load it. */

#define _GNU_SOURCE 1 /* dladdr */
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <cairo.h>
#include <cairo-pdf.h>

#include <gtk/gtk.h>
#include <gtk/gtkunixprint.h>
#include "gtkprintbackend.h"
#include "gtkprinteroptionset.h"
#include "gtkprinter-private.h"

/* libcups (recipes/libcups): its types as CUPS's cups.h has them. */
typedef struct { char *name, *value; } cups_option_t;
typedef struct {
  char          *name, *instance;
  int            is_default;
  int            num_options;
  cups_option_t *options;
} cups_dest_t;
/* Bound from libcups.so.2 itself (dlopen and dlsym on its handle), not by
 * name through the program: mkdebapp's Debian programs preload
 * libdebstubs.so, whose cupsGetDests (the old compatibility stub) says
 * there are no printers and would win over libcups's (06/12). */
static struct {
  gboolean     tried, ok;
  int         (*GetDests) (cups_dest_t **);
  void        (*FreeDests) (int, cups_dest_t *);
  const char *(*GetOption) (const char *, int, cups_option_t *);
  int         (*AddOption) (const char *, const char *, int, cups_option_t **);
  void        (*FreeOptions) (int, cups_option_t *);
  int         (*PrintFile) (const char *, const char *, const char *, int, cups_option_t *);
  const char *(*LastErrorString) (void);
} cups;

static gboolean
cups_bind (void)
{
  void *h;

  if (cups.tried)
    return cups.ok;
  cups.tried = TRUE;
  h = dlopen ("libcups.so.2", RTLD_NOW | RTLD_LOCAL);
  if (h == NULL)
    {
      /* Not on the library path: beside the backends' directory. */
      Dl_info  info;
      char    *dir, *path;

      if (dladdr ((void *) cups_bind, &info) && info.dli_fname != NULL)
        {
          dir = g_path_get_dirname (info.dli_fname);
          path = g_build_filename (dir, "..", "libcups.so.2", NULL);
          h = dlopen (path, RTLD_NOW | RTLD_LOCAL);
          g_free (path);
          g_free (dir);
        }
    }
  if (h == NULL)
    {
      g_warning ("RiscOS print backend: %s", dlerror ());
      return FALSE;
    }
  cups.GetDests = dlsym (h, "cupsGetDests");
  cups.FreeDests = dlsym (h, "cupsFreeDests");
  cups.GetOption = dlsym (h, "cupsGetOption");
  cups.AddOption = dlsym (h, "cupsAddOption");
  cups.FreeOptions = dlsym (h, "cupsFreeOptions");
  cups.PrintFile = dlsym (h, "cupsPrintFile");
  cups.LastErrorString = dlsym (h, "cupsLastErrorString");
  cups.ok = cups.GetDests != NULL && cups.FreeDests != NULL && cups.GetOption != NULL &&
            cups.AddOption != NULL && cups.FreeOptions != NULL && cups.PrintFile != NULL &&
            cups.LastErrorString != NULL;
  return cups.ok;
}

#define GTK_TYPE_PRINT_BACKEND_RISCOS (print_backend_riscos_type)
#define GTK_PRINT_BACKEND_RISCOS(o)   (G_TYPE_CHECK_INSTANCE_CAST ((o), GTK_TYPE_PRINT_BACKEND_RISCOS, GtkPrintBackendRiscos))

typedef struct { GtkPrintBackend parent_instance; } GtkPrintBackendRiscos;
typedef struct { GtkPrintBackendClass parent_class; } GtkPrintBackendRiscosClass;

static GType print_backend_riscos_type = 0;

/* --- the printers ------------------------------------------------------------ */

static void
riscos_request_printer_list (GtkPrintBackend *backend)
{
  cups_dest_t *dests = NULL;
  int          n = cups_bind () ? cups.GetDests (&dests) : 0;

  for (int i = 0; i < n; i++)
    {
      cups_dest_t *d = &dests[i];
      const char  *model = cups.GetOption ("printer-make-and-model", d->num_options, d->options);
      const char  *where = cups.GetOption ("printer-location", d->num_options, d->options);
      const char  *state = cups.GetOption ("printer-state", d->num_options, d->options);
      const char  *accepting = cups.GetOption ("printer-is-accepting-jobs", d->num_options, d->options);
      GtkPrinter  *printer;

      if (d->instance != NULL || gtk_print_backend_find_printer (backend, d->name) != NULL)
        continue;
      printer = g_object_new (GTK_TYPE_PRINTER, "name", d->name, "backend", backend,
                              "is-virtual", FALSE, "accepts-pdf", TRUE, "accepts-ps", FALSE, NULL);
      gtk_printer_set_has_details (printer, TRUE);
      gtk_printer_set_icon_name (printer, "printer");
      gtk_printer_set_is_active (printer, TRUE);
      gtk_printer_set_is_default (printer, d->is_default != 0);
      gtk_printer_set_description (printer, model != NULL ? model : "");
      gtk_printer_set_location (printer, where != NULL ? where : "");
      gtk_printer_set_is_paused (printer, state != NULL && strcmp (state, "5") == 0);
      gtk_printer_set_is_accepting_jobs (printer, accepting == NULL || strcmp (accepting, "false") != 0);
      gtk_printer_set_state_message (printer, state != NULL && strcmp (state, "4") == 0 ? "Printing"
                                     : state != NULL && strcmp (state, "5") == 0 ? "Stopped" : "Ready");
      /* get_printer_list collected its answer before asking: announce. */
      gtk_print_backend_add_printer (backend, printer);
      gtk_printer_set_is_new (printer, TRUE);
      g_signal_emit_by_name (backend, "printer-added", printer);
      gtk_printer_set_is_new (printer, FALSE);
      g_object_unref (printer);
    }
  if (cups.ok)
    cups.FreeDests (n, dests);
  if (n > 0)
    g_signal_emit_by_name (backend, "printer-list-changed");
  gtk_print_backend_set_list_done (backend);
}

static GtkPrintCapabilities
riscos_printer_get_capabilities (GtkPrinter *printer)
{
  /* Copies go to the printer (PrintSpool's copies=); the pages, their
   * order, scaling and pages to a sheet GTK does itself. */
  return GTK_PRINT_CAPABILITY_COPIES | GTK_PRINT_CAPABILITY_COLLATE | GTK_PRINT_CAPABILITY_PAGE_SET |
         GTK_PRINT_CAPABILITY_REVERSE | GTK_PRINT_CAPABILITY_SCALE | GTK_PRINT_CAPABILITY_GENERATE_PDF |
         GTK_PRINT_CAPABILITY_NUMBER_UP | GTK_PRINT_CAPABILITY_NUMBER_UP_LAYOUT;
}

/* --- options: two-sided and colour, IPP's own values ------------------------- */

static GtkPrinterOptionSet *
riscos_printer_get_options (GtkPrinter          *printer,
                            GtkPrintSettings    *settings,
                            GtkPageSetup        *page_setup,
                            GtkPrintCapabilities capabilities)
{
  static const char *sides[] = { "one-sided", "two-sided-long-edge", "two-sided-short-edge" };
  static const char *sides_text[] = { "One-sided", "Long edge (standard)", "Short edge (flip)" };
  static const char *colour[] = { "color", "monochrome" };
  static const char *colour_text[] = { "Colour", "Black and white" };
  GtkPrinterOptionSet *set = gtk_printer_option_set_new ();
  GtkPrinterOption    *o;
  const char          *v;

  o = gtk_printer_option_new ("gtk-duplex", "Two-sided", GTK_PRINTER_OPTION_TYPE_PICKONE);
  gtk_printer_option_choices_from_array (o, 3, (char **) sides, (char **) sides_text);
  v = settings != NULL ? gtk_print_settings_get (settings, "riscos-sides") : NULL;  /* NULL at first */
  gtk_printer_option_set (o, v != NULL ? v : "one-sided");
  o->group = g_strdup ("GtkPrintDialogExtension");
  gtk_printer_option_set_add (set, o);
  g_object_unref (o);

  o = gtk_printer_option_new ("gtk-color", "Colour", GTK_PRINTER_OPTION_TYPE_PICKONE);
  gtk_printer_option_choices_from_array (o, 2, (char **) colour, (char **) colour_text);
  v = settings != NULL ? gtk_print_settings_get (settings, "riscos-color") : NULL;
  gtk_printer_option_set (o, v != NULL ? v : "color");
  o->group = g_strdup ("GtkPrintDialogExtension");
  gtk_printer_option_set_add (set, o);
  g_object_unref (o);
  return set;
}

static void
riscos_printer_get_settings_from_options (GtkPrinter          *printer,
                                          GtkPrinterOptionSet *options,
                                          GtkPrintSettings    *settings)
{
  GtkPrinterOption *o;

  if ((o = gtk_printer_option_set_lookup (options, "gtk-duplex")) != NULL)
    gtk_print_settings_set (settings, "riscos-sides", o->value);
  if ((o = gtk_printer_option_set_lookup (options, "gtk-color")) != NULL)
    gtk_print_settings_set (settings, "riscos-color", o->value);
}

static void
riscos_printer_prepare_for_print (GtkPrinter       *printer,
                                  GtkPrintJob      *job,
                                  GtkPrintSettings *settings,
                                  GtkPageSetup     *page_setup)
{
  GtkPageSet  page_set;
  GtkPageRange *ranges;
  int           n_ranges = 0;
  double        scale;

  switch (gtk_print_settings_get_print_pages (settings))
    {
    case GTK_PRINT_PAGES_CURRENT:
      gtk_print_job_set_pages (job, GTK_PRINT_PAGES_CURRENT);
      break;
    case GTK_PRINT_PAGES_RANGES:
      ranges = gtk_print_settings_get_page_ranges (settings, &n_ranges);
      gtk_print_job_set_page_ranges (job, ranges, n_ranges);
      gtk_print_job_set_pages (job, GTK_PRINT_PAGES_RANGES);
      break;
    default:
      gtk_print_job_set_pages (job, GTK_PRINT_PAGES_ALL);
      break;
    }
  gtk_print_job_set_collate (job, gtk_print_settings_get_collate (settings));
  gtk_print_job_set_reverse (job, gtk_print_settings_get_reverse (settings));
  gtk_print_job_set_num_copies (job, 1);         /* copies go to PrintSpool */
  scale = gtk_print_settings_get_scale (settings);
  if (scale != 100.0)
    gtk_print_job_set_scale (job, scale / 100.0);
  page_set = gtk_print_settings_get_page_set (settings);
  gtk_print_job_set_page_set (job, page_set);
  gtk_print_job_set_rotate (job, TRUE);
  gtk_print_job_set_n_up (job, gtk_print_settings_get_number_up (settings));
  gtk_print_job_set_n_up_layout (job, gtk_print_settings_get_number_up_layout (settings));
}

/* --- the job ----------------------------------------------------------------- */

static cairo_status_t
write_cache (void *closure, const unsigned char *data, unsigned int length)
{
  GIOChannel *io = closure;

  while (length > 0)
    {
      gsize   written = 0;
      GError *error = NULL;

      g_io_channel_write_chars (io, (const char *) data, length, &written, &error);
      if (error != NULL)
        {
          g_error_free (error);
          return CAIRO_STATUS_WRITE_ERROR;
        }
      data += written;
      length -= (unsigned int) written;
    }
  return CAIRO_STATUS_SUCCESS;
}

static cairo_surface_t *
riscos_printer_create_cairo_surface (GtkPrinter       *printer,
                                     GtkPrintSettings *settings,
                                     gdouble           width,
                                     gdouble           height,
                                     GIOChannel       *cache_io)
{
  cairo_surface_t *s = cairo_pdf_surface_create_for_stream (write_cache, cache_io, width, height);

  cairo_surface_set_fallback_resolution (s, 2.0 * gtk_print_settings_get_printer_lpi (settings),
                                         2.0 * gtk_print_settings_get_printer_lpi (settings));
  return s;
}

static void
riscos_print_stream (GtkPrintBackend        *backend,
                     GtkPrintJob            *job,
                     GIOChannel             *data_io,
                     GtkPrintJobCompleteFunc callback,
                     gpointer                user_data,
                     GDestroyNotify          dnotify)
{
  GtkPrintSettings *settings = gtk_print_job_get_settings (job);
  GtkPrinter       *printer = gtk_print_job_get_printer (job);
  GError           *error = NULL;
  char             *path = NULL;
  int               fd = g_file_open_tmp ("gtkprint-XXXXXX.pdf", &path, &error);
  cups_option_t    *opts = NULL;
  int               nopts = 0;
  char              copies[16];
  const char       *v;

  if (fd >= 0)
    {
      char  buf[8192];
      gsize got = 0;

      /* the PDF GTK made, to a file PrintSpool copies into its queue */
      while (error == NULL)
        {
          GIOStatus st = g_io_channel_read_chars (data_io, buf, sizeof buf, &got, &error);

          if (got > 0 && write (fd, buf, got) != (ssize_t) got)
            error = g_error_new_literal (GTK_PRINT_ERROR, GTK_PRINT_ERROR_GENERAL,
                                         "The print job could not be written");
          if (st == G_IO_STATUS_EOF || st == G_IO_STATUS_ERROR)
            break;
        }
      close (fd);
    }
  if (error == NULL && !cups_bind ())
    error = g_error_new_literal (GTK_PRINT_ERROR, GTK_PRINT_ERROR_GENERAL, "libcups.so.2 is not there");
  if (error == NULL)
    {
      snprintf (copies, sizeof copies, "%d", gtk_print_settings_get_n_copies (settings));
      nopts = cups.AddOption ("copies", copies, nopts, &opts);
      if ((v = gtk_print_settings_get (settings, "riscos-sides")) != NULL)
        nopts = cups.AddOption ("sides", v, nopts, &opts);
      if ((v = gtk_print_settings_get (settings, "riscos-color")) != NULL)
        nopts = cups.AddOption ("print-color-mode", v, nopts, &opts);
      if (cups.PrintFile (gtk_printer_get_name (printer), path, gtk_print_job_get_title (job), nopts, opts) == 0)
        error = g_error_new (GTK_PRINT_ERROR, GTK_PRINT_ERROR_GENERAL, "%s", cups.LastErrorString ());
      cups.FreeOptions (nopts, opts);
    }
  if (path != NULL)
    {
      unlink (path);
      g_free (path);
    }
  if (callback != NULL)
    callback (job, user_data, error);
  if (dnotify != NULL)
    dnotify (user_data);
  gtk_print_job_set_status (job, error != NULL ? GTK_PRINT_STATUS_FINISHED_ABORTED : GTK_PRINT_STATUS_FINISHED);
  if (error != NULL)
    g_error_free (error);
}

/* --- the module ---------------------------------------------------------------- */

static void
riscos_class_init (GtkPrintBackendRiscosClass *class)
{
  GtkPrintBackendClass *b = GTK_PRINT_BACKEND_CLASS (class);

  b->request_printer_list = riscos_request_printer_list;
  b->print_stream = riscos_print_stream;
  b->printer_create_cairo_surface = riscos_printer_create_cairo_surface;
  b->printer_get_options = riscos_printer_get_options;
  b->printer_get_settings_from_options = riscos_printer_get_settings_from_options;
  b->printer_prepare_for_print = riscos_printer_prepare_for_print;
  b->printer_get_capabilities = riscos_printer_get_capabilities;
}

static void
riscos_init (GtkPrintBackendRiscos *self)
{
}

G_MODULE_EXPORT void
pb_module_init (GTypeModule *module)
{
  const GTypeInfo info = {
    sizeof (GtkPrintBackendRiscosClass), NULL, NULL, (GClassInitFunc) riscos_class_init, NULL, NULL,
    sizeof (GtkPrintBackendRiscos), 0, (GInstanceInitFunc) riscos_init, NULL
  };

  print_backend_riscos_type = g_type_module_register_type (module, GTK_TYPE_PRINT_BACKEND,
                                                           "GtkPrintBackendRiscos", &info, 0);
}

G_MODULE_EXPORT void
pb_module_exit (void)
{
}

G_MODULE_EXPORT GtkPrintBackend *
pb_module_create (void)
{
  return g_object_new (GTK_TYPE_PRINT_BACKEND_RISCOS, NULL);
}
