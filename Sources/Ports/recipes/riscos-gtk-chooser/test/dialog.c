/* The host test's program: a GtkFileChooserDialog, as most GTK 3 programs
 * make one, run with gtk_dialog_run; prints the response and the file. */
#include <stdio.h>
#include <string.h>
#include <gtk/gtk.h>

int main(int argc, char **argv)
{
  int resave = argc > 1 && strcmp(argv[1], "resave") == 0;
  int save = resave || (argc > 1 && strcmp(argv[1], "save") == 0);
  GtkWidget *d;
  int r;
  char *f;

  gtk_init(&argc, &argv);
  d = gtk_file_chooser_dialog_new(save ? "Save Document" : "Open Document", NULL,
                                  save ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN,
                                  "_Cancel", GTK_RESPONSE_CANCEL,
                                  save ? "_Save" : "_Open", GTK_RESPONSE_ACCEPT, NULL);
  if (resave) {
    GFile *old = g_file_new_for_path("/tmp/old.txt");

    gtk_file_chooser_set_file(GTK_FILE_CHOOSER(d), old, NULL);
    g_object_unref(old);
  } else if (save)
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), "Untitled.txt");
  r = gtk_dialog_run(GTK_DIALOG(d));
  f = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
  printf("response=%d file=%s mapped=%d\n", r, f ? f : "(none)", gtk_widget_get_mapped(d));
  g_free(f);
  return 0;
}
