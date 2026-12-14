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

/* chooser.c: GTK 3's own file chooser dialogs through the file chooser
 * portal (recipes/riscos-gtk-chooser; tappmenu, Backups appmenu/
 * RiscOSLike.md item 1), so that every GTK 3 program shows the desktop's
 * RISC OS Save and Open boxes, which the WaylandServer serves (c.portal).
 *
 * GTK 3 asks the portal only from a GtkFileChooserNative; most programs
 * make a GtkFileChooserDialog.  This module, loaded by GTK_MODULES where
 * the launcher has found the portal (GTK_USE_PORTAL=1), takes the dialog's
 * show: a GtkFileChooserNative is made with the dialog's action, title,
 * parent, folder, name, filters and multiple selection, and shown instead;
 * its answer is the dialog's response (its accept button's, or Cancel), and
 * the files it chose are what the dialog's get_files gives the program from
 * then on.  The dialog itself is never shown. */

#include <string.h>
#include <gtk/gtk.h>

/* GTK 3's GtkFileChooserIface (gtk/gtkfilechooserprivate.h, not
 * installed) as far as get_files: GTK 3's ABI is frozen. */
typedef struct {
  GTypeInterface base_iface;
  gpointer       set_current_folder, get_current_folder, set_current_name, get_current_name;
  gboolean     (*select_file)(GtkFileChooser *, GFile *, GError **);
  gpointer       unselect_file, select_all;
  void         (*unselect_all)(GtkFileChooser *);
  GSList      *(*get_files)(GtkFileChooser *);
} chooser_iface_t;

static gboolean (*orig_select_file)(GtkFileChooser *, GFile *, GError **);
static void     (*orig_unselect_all)(GtkFileChooser *);
static GQuark     file_quark;

/* gtk_file_chooser_set_file (a document saved again) is unselect_all and
 * select_file; the dialog shows the name only once its folder is read,
 * so the file is noted here for the portal's current_file. */
static gboolean chooser_select_file(GtkFileChooser *fc, GFile *file, GError **error)
{
  g_object_set_qdata_full(G_OBJECT(fc), file_quark, g_object_ref(file), g_object_unref);
  return orig_select_file(fc, file, error);
}

static void chooser_unselect_all(GtkFileChooser *fc)
{
  g_object_set_qdata(G_OBJECT(fc), file_quark, NULL);
  orig_unselect_all(fc);
}

static void (*orig_show)(GtkWidget *);
static GSList *(*orig_get_files)(GtkFileChooser *);
static GQuark  files_quark;
static int     in_native;     /* showing a GtkFileChooserNative, whose
                               * fallback is a GtkFileChooserDialog */

static gpointer ref_file(gconstpointer file, gpointer data)
{
  return g_object_ref((gpointer)file);
}

static GSList *copy_files(GSList *files)
{
  return g_slist_copy_deep(files, ref_file, NULL);
}

static GSList *chooser_get_files(GtkFileChooser *fc)
{
  GSList *ours = g_object_get_qdata(G_OBJECT(fc), files_quark);

  if (ours != NULL)
    return copy_files(ours);
  return orig_get_files(fc);
}

static int accept_id(GtkDialog *d)
{
  static const int ids[] = { GTK_RESPONSE_ACCEPT, GTK_RESPONSE_OK, GTK_RESPONSE_YES,
                             GTK_RESPONSE_APPLY };

  for (unsigned i = 0; i < G_N_ELEMENTS(ids); i++)
    if (gtk_dialog_get_widget_for_response(d, ids[i]) != NULL)
      return ids[i];
  return GTK_RESPONSE_ACCEPT;
}

static void free_files(gpointer p)
{
  g_slist_free_full(p, g_object_unref);
}

static void native_response(GtkNativeDialog *native, int response, gpointer data)
{
  GtkWidget *dialog = data;

  if (response == GTK_RESPONSE_ACCEPT) {
    GSList *files = gtk_file_chooser_get_files(GTK_FILE_CHOOSER(native));
    gulong  stop;

    g_object_set_qdata_full(G_OBJECT(dialog), files_quark, files, free_files);
    /* The dialog's own response handler, the first connected, with the
     * dialog as its data (its template's response_cb), stops an accept
     * response unless the dialog's file list agrees, which here it never
     * does: it is held off for this one. */
    stop = g_signal_handler_find(dialog, G_SIGNAL_MATCH_ID | G_SIGNAL_MATCH_DATA,
                                 g_signal_lookup("response", GTK_TYPE_DIALOG), 0, NULL, NULL,
                                 dialog);
    if (stop != 0)
      g_signal_handler_block(dialog, stop);
    gtk_dialog_response(GTK_DIALOG(dialog), accept_id(GTK_DIALOG(dialog)));
    if (stop != 0)
      g_signal_handler_unblock(dialog, stop);
  } else {
    gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
  }
  g_object_unref(native);
  g_object_unref(dialog);
}

static void chooser_show(GtkWidget *w)
{
  GtkFileChooser      *fc = GTK_FILE_CHOOSER(w);
  GtkFileChooserAction action = gtk_file_chooser_get_action(fc);
  GtkFileChooserNative *native;
  GFile               *folder;
  GSList              *filters;

  /* Not for a folder chooser that creates folders: the portal has no
   * such thing; not a GtkFileChooserNative's own fallback dialog; and not
   * twice. */
  if (action == GTK_FILE_CHOOSER_ACTION_CREATE_FOLDER || in_native > 0 ||
      g_object_get_data(G_OBJECT(w), "riscos-chooser") != NULL) {
    orig_show(w);
    return;
  }
  g_object_set_data(G_OBJECT(w), "riscos-chooser", GINT_TO_POINTER(1));
  g_object_set_qdata(G_OBJECT(w), files_quark, NULL);
  native = gtk_file_chooser_native_new(gtk_window_get_title(GTK_WINDOW(w)),
                                       gtk_window_get_transient_for(GTK_WINDOW(w)), action, NULL,
                                       NULL);
  gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(native),
                                       gtk_file_chooser_get_select_multiple(fc));
  if ((folder = gtk_file_chooser_get_current_folder_file(fc)) != NULL) {
    (void)gtk_file_chooser_set_current_folder_file(GTK_FILE_CHOOSER(native), folder, NULL);
    g_object_unref(folder);
  }
  if (action == GTK_FILE_CHOOSER_ACTION_SAVE) {
    GFile *file = g_object_get_qdata(G_OBJECT(w), file_quark);
    char  *name = gtk_file_chooser_get_current_name(fc);

    if (file != NULL)
      (void)gtk_file_chooser_set_file(GTK_FILE_CHOOSER(native), file, NULL);
    else if (name != NULL && name[0] != 0)
      gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(native), name);
    g_free(name);
  }
  filters = gtk_file_chooser_list_filters(fc);
  for (GSList *l = filters; l != NULL; l = l->next)
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(native), l->data);
  g_slist_free(filters);
  g_object_ref(w);
  g_signal_connect(native, "response", G_CALLBACK(native_response), w);
  in_native++;
  gtk_native_dialog_show(GTK_NATIVE_DIALOG(native));
  in_native--;
  /* The dialog stays hidden; when the box answers, it responds. */
  g_object_set_data(G_OBJECT(w), "riscos-chooser", NULL);
}

G_MODULE_EXPORT void gtk_module_init(gint *argc, gchar ***argv)
{
  GtkWidgetClass       *wc;
  chooser_iface_t      *iface;
  const char           *use = g_getenv("GTK_USE_PORTAL");

  (void)argc;
  (void)argv;
  if (use == NULL || strcmp(use, "1") != 0 || orig_show != NULL)
    return;
  files_quark = g_quark_from_static_string("riscos-chooser-files");
  wc = g_type_class_ref(GTK_TYPE_FILE_CHOOSER_DIALOG);
  iface = g_type_interface_peek(wc, GTK_TYPE_FILE_CHOOSER);
  if (iface == NULL)
    return;
  orig_show = wc->show;
  wc->show = chooser_show;
  orig_get_files = iface->get_files;
  iface->get_files = chooser_get_files;
  file_quark = g_quark_from_static_string("riscos-chooser-file");
  orig_select_file = iface->select_file;
  iface->select_file = chooser_select_file;
  orig_unselect_all = iface->unselect_all;
  iface->unselect_all = chooser_unselect_all;
}
