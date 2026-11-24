/* Copyright 2026 RISC OS Developments Ltd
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

/* appstore: !AppStore's window (Doc.Plans.AppStore).  A GTK 3 program on
 * the WaylandServer, through !UnixGUI's launcher, as every $.AppsUnix
 * application is; the work is appstore.py's (beside bin), run for each
 * command, its lines read as they come:
 *
 *   APP <tab> package <tab> version <tab> mark <tab> name <tab> installed version <tab> update <tab> summary
 *   UPDATE <tab> name <tab> package <tab> old <tab> new
 *   PROGRESS / ERROR / DONE <text>
 *
 * Everything else it prints goes to the log at the foot of the window.
 */
#include <gtk/gtk.h>
#include <string.h>
#include <sys/wait.h>

enum { C_PKG, C_VER, C_MARK, C_NAME, C_IVER, C_UPD, C_SUMMARY, C_N };

static GtkListStore *store;
static GtkTreeModel *filter;
static GtkWidget *window, *search, *show, *view, *status, *logview;
static GtkWidget *b_install, *b_update, *b_remove, *b_refresh, *b_updates;
static char *worker;            /* appstore.py */
static gboolean busy;
static GString *partial;
static char *pending_cmd;       /* the command running */
static GPid child;

static void run(const char *cmd, const char *arg);

static void logline(const char *text)
{
  GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(logview));
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(b, &end);
  gtk_text_buffer_insert(b, &end, text, -1);
  gtk_text_buffer_insert(b, &end, "\n", 1);
  gtk_text_buffer_get_end_iter(b, &end);
  gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(logview), &end, 0, FALSE, 0, 0);
}

static void set_busy(gboolean on)
{
  busy = on;
  gtk_widget_set_sensitive(b_install, !on);
  gtk_widget_set_sensitive(b_update, !on);
  gtk_widget_set_sensitive(b_remove, !on);
  gtk_widget_set_sensitive(b_refresh, !on);
  gtk_widget_set_sensitive(b_updates, !on);
}

static void mark_update(const char *name)
{
  GtkTreeIter it;
  gboolean ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(store), &it);
  while (ok) {
    char *n;
    gtk_tree_model_get(GTK_TREE_MODEL(store), &it, C_NAME, &n, -1);
    if (n && strcmp(n, name) == 0)
      gtk_list_store_set(store, &it, C_UPD, "update", -1);
    g_free(n);
    ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(store), &it);
  }
}

static void line(const char *l)
{
  if (strncmp(l, "APP\t", 4) == 0) {
    char **f = g_strsplit(l + 4, "\t", 8);
    if (g_strv_length(f) >= 7) {
      GtkTreeIter it;
      gtk_list_store_append(store, &it);
      gtk_list_store_set(store, &it, C_PKG, f[0], C_VER, f[1], C_MARK, f[2], C_NAME, f[3], C_IVER, f[4],
                         C_UPD, f[5][0] ? "update" : "", C_SUMMARY, f[6], -1);
    }
    g_strfreev(f);
  } else if (strncmp(l, "UPDATE\t", 7) == 0) {
    char **f = g_strsplit(l + 7, "\t", 5);
    if (f[0])
      mark_update(f[0]);
    logline(l);
    g_strfreev(f);
  } else if (strncmp(l, "PROGRESS ", 9) == 0) {
    gtk_label_set_text(GTK_LABEL(status), l + 9);
    logline(l + 9);
  } else if (strncmp(l, "ERROR ", 6) == 0) {
    char *m = g_strdup_printf("Failed: %s", l + 6);
    gtk_label_set_text(GTK_LABEL(status), m);
    logline(m);
    g_free(m);
  } else if (strncmp(l, "DONE", 4) == 0) {
    gtk_label_set_text(GTK_LABEL(status), l[4] ? l + 5 : "Done");
    if (l[4])
      logline(l + 5);
  } else if (*l) {
    logline(l);
  }
}

static void exited(GPid pid, gint st, gpointer data);

/* The worker's end is its output ending: then it is waited for.  (GLib's
 * child watch was not called for the second of two workers run one after
 * the other here, 24/11/2026, and the window stayed busy.) */
static gboolean finish(gpointer data)
{
  int st = 0;
  (void)data;
  if (child) {
    waitpid(child, &st, 0);
    exited(child, st, NULL);
  }
  return FALSE;
}

static gboolean readable(GIOChannel *ch, GIOCondition cond, gpointer data)
{
  char buf[4096];
  gsize n = 0;
  GIOStatus s;
  (void)data;
  if (cond & G_IO_IN) {
    s = g_io_channel_read_chars(ch, buf, sizeof buf, &n, NULL);
    if (n > 0) {
      g_string_append_len(partial, buf, (gssize)n);
      char *nl;
      while ((nl = strchr(partial->str, '\n')) != NULL) {
        *nl = '\0';
        line(partial->str);
        g_string_erase(partial, 0, nl - partial->str + 1);
      }
    }
    if (s == G_IO_STATUS_NORMAL || s == G_IO_STATUS_AGAIN)
      return TRUE;
  }
  if (partial->len) {
    line(partial->str);
    g_string_truncate(partial, 0);
  }
  g_idle_add(finish, NULL);
  return FALSE;
}

static void exited(GPid pid, gint st, gpointer data)
{
  (void)data;
  g_spawn_close_pid(pid);
  child = 0;
  set_busy(FALSE);
  /* After a change, the list again (installed versions, marks). */
  if (pending_cmd && (!strcmp(pending_cmd, "install") || !strcmp(pending_cmd, "remove") ||
                      !strcmp(pending_cmd, "update"))) {
    g_free(pending_cmd);
    pending_cmd = NULL;
    run("list", NULL);
    return;
  }
  g_free(pending_cmd);
  pending_cmd = NULL;
  (void)st;
}

static void run(const char *cmd, const char *arg)
{
  char *argv[] = { "python3", worker, (char *)cmd, (char *)arg, NULL };
  GPid pid;
  gint fd;
  GError *e = NULL;

  if (busy)
    return;
  if (!strcmp(cmd, "list") || !strcmp(cmd, "refresh"))
    gtk_list_store_clear(store);
  if (!g_spawn_async_with_pipes(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD |
                                G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, &pid, NULL, &fd, NULL, &e)) {
    char *m = g_strdup_printf("Cannot run %s: %s", worker, e->message);
    gtk_label_set_text(GTK_LABEL(status), m);
    logline(m);
    g_free(m);
    g_error_free(e);
    return;
  }
  pending_cmd = g_strdup(cmd);
  set_busy(TRUE);
  GIOChannel *ch = g_io_channel_unix_new(fd);
  g_io_channel_set_encoding(ch, NULL, NULL);
  g_io_channel_set_close_on_unref(ch, TRUE);
  g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR, readable, NULL);
  g_io_channel_unref(ch);
  child = pid;
}

static char *selected(int col)
{
  GtkTreeIter it;
  GtkTreeModel *m;
  char *v = NULL;
  if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(view)), &m, &it))
    gtk_tree_model_get(m, &it, col, &v, -1);
  return v;
}

static gboolean confirm(const char *text)
{
  GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                        GTK_BUTTONS_OK_CANCEL, "%s", text);
  gint r = gtk_dialog_run(GTK_DIALOG(d));
  gtk_widget_destroy(d);
  return r == GTK_RESPONSE_OK;
}

static void on_install(GtkButton *b, gpointer d)
{
  char *pkg = selected(C_PKG), *name = selected(C_NAME), *mark = selected(C_MARK);
  (void)b; (void)d;
  if (!pkg) {
    gtk_label_set_text(GTK_LABEL(status), "Choose an application in the list first");
  } else if (name && *name) {
    gtk_label_set_text(GTK_LABEL(status), "That application is installed already");
  } else {
    char *q = g_strdup_printf("Install %s?\n\nCompatibility: %s\n\nIt is fetched from Debian 13 (trixie) "
                              "and made into an application in AppsUnix.", pkg, mark ? mark : "untested");
    if (confirm(q))
      run("install", pkg);
    g_free(q);
  }
  g_free(pkg); g_free(name); g_free(mark);
}

static void on_remove(GtkButton *b, gpointer d)
{
  char *name = selected(C_NAME);
  (void)b; (void)d;
  if (!name || !*name) {
    gtk_label_set_text(GTK_LABEL(status), "Choose an installed application first");
  } else {
    char *q = g_strdup_printf("Remove !%s?", name);
    if (confirm(q))
      run("remove", name);
    g_free(q);
  }
  g_free(name);
}

static void on_update(GtkButton *b, gpointer d)
{
  char *name = selected(C_NAME);
  (void)b; (void)d;
  if (!name || !*name)
    gtk_label_set_text(GTK_LABEL(status), "Choose an installed application first");
  else
    run("update", name);
  g_free(name);
}

static void on_refresh(GtkButton *b, gpointer d) { (void)b; (void)d; run("refresh", NULL); }
static void on_updates(GtkButton *b, gpointer d) { (void)b; (void)d; run("updates", NULL); }

static gboolean visible(GtkTreeModel *m, GtkTreeIter *it, gpointer d)
{
  const char *q = gtk_entry_get_text(GTK_ENTRY(search));
  int which = gtk_combo_box_get_active(GTK_COMBO_BOX(show));
  char *pkg, *sum, *mark, *name, *upd;
  gboolean ok = TRUE;
  (void)d;
  gtk_tree_model_get(m, it, C_PKG, &pkg, C_SUMMARY, &sum, C_MARK, &mark, C_NAME, &name, C_UPD, &upd, -1);
  if (!pkg) {
    ok = FALSE;
  } else {
    if (which == 0 && (!mark || !strcmp(mark, "untested")))
      ok = FALSE;                                     /* tested */
    if (which == 2 && (!name || !*name))
      ok = FALSE;                                     /* installed */
    if (which == 3 && (!upd || !*upd))
      ok = FALSE;                                     /* updates */
    if (ok && q && *q) {
      char *lq = g_utf8_strdown(q, -1), *lp = g_utf8_strdown(pkg, -1), *ls = g_utf8_strdown(sum ? sum : "", -1);
      ok = strstr(lp, lq) || strstr(ls, lq);
      g_free(lq); g_free(lp); g_free(ls);
    }
  }
  g_free(pkg); g_free(sum); g_free(mark); g_free(name); g_free(upd);
  return ok;
}

static void refilter(void) { gtk_tree_model_filter_refilter(GTK_TREE_MODEL_FILTER(filter)); }
static void on_changed(GtkWidget *w, gpointer d) { (void)w; (void)d; refilter(); }

static void column(const char *title, int col, int width)
{
  GtkCellRenderer *r = gtk_cell_renderer_text_new();
  GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(title, r, "text", col, NULL);
  if (width > 0) {
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    gtk_tree_view_column_set_fixed_width(c, width);
    gtk_tree_view_column_set_sizing(c, GTK_TREE_VIEW_COLUMN_FIXED);
  }
  gtk_tree_view_column_set_resizable(c, TRUE);
  gtk_tree_view_column_set_sort_column_id(c, col);
  gtk_tree_view_append_column(GTK_TREE_VIEW(view), c);
}

int main(int argc, char **argv)
{
  char *dir;
  gtk_init(&argc, &argv);
  partial = g_string_new(NULL);
  dir = g_path_get_dirname(argv[0]);
  worker = g_build_filename(dir, "..", "appstore.py", NULL);
  if (argc > 1)
    worker = argv[1];

  window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(window), "AppStore");
  gtk_window_set_default_size(GTK_WINDOW(window), 980, 640);
  g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width(GTK_CONTAINER(box), 8);
  gtk_container_add(GTK_CONTAINER(window), box);

  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  search = gtk_search_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(search), "Search by name or description");
  gtk_widget_set_hexpand(search, TRUE);
  show = gtk_combo_box_text_new();
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(show), "Tested");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(show), "All Debian applications");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(show), "Installed");
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(show), "With updates");
  gtk_combo_box_set_active(GTK_COMBO_BOX(show), 0);
  b_refresh = gtk_button_new_with_label("Refresh list");
  b_updates = gtk_button_new_with_label("Check for updates");
  gtk_box_pack_start(GTK_BOX(top), search, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(top), show, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(top), b_refresh, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(top), b_updates, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(box), top, FALSE, FALSE, 0);

  store = gtk_list_store_new(C_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING,
                             G_TYPE_STRING, G_TYPE_STRING);
  filter = gtk_tree_model_filter_new(GTK_TREE_MODEL(store), NULL);
  gtk_tree_model_filter_set_visible_func(GTK_TREE_MODEL_FILTER(filter), visible, NULL, NULL);
  GtkTreeModel *sorted = gtk_tree_model_sort_new_with_model(filter);
  view = gtk_tree_view_new_with_model(sorted);
  column("Package", C_PKG, 170);
  column("Version", C_VER, 120);
  column("Works here?", C_MARK, 220);
  column("Installed as", C_NAME, 110);
  column("", C_UPD, 60);
  column("Description", C_SUMMARY, 0);
  GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
  gtk_container_add(GTK_CONTAINER(sw), view);
  gtk_widget_set_vexpand(sw, TRUE);
  gtk_box_pack_start(GTK_BOX(box), sw, TRUE, TRUE, 0);

  GtkWidget *bot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  b_install = gtk_button_new_with_label("Install");
  b_update = gtk_button_new_with_label("Update");
  b_remove = gtk_button_new_with_label("Remove");
  status = gtk_label_new("Reading the list...");
  gtk_label_set_ellipsize(GTK_LABEL(status), PANGO_ELLIPSIZE_END);
  gtk_label_set_xalign(GTK_LABEL(status), 0);
  gtk_box_pack_start(GTK_BOX(bot), b_install, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bot), b_update, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bot), b_remove, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(bot), status, TRUE, TRUE, 6);
  gtk_box_pack_start(GTK_BOX(box), bot, FALSE, FALSE, 0);

  logview = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(logview), FALSE);
  gtk_text_view_set_monospace(GTK_TEXT_VIEW(logview), TRUE);
  GtkWidget *lw = gtk_scrolled_window_new(NULL, NULL);
  gtk_container_add(GTK_CONTAINER(lw), logview);
  gtk_widget_set_size_request(lw, -1, 110);
  gtk_box_pack_start(GTK_BOX(box), lw, FALSE, FALSE, 0);

  g_signal_connect(search, "search-changed", G_CALLBACK(on_changed), NULL);
  g_signal_connect(show, "changed", G_CALLBACK(on_changed), NULL);
  g_signal_connect(b_install, "clicked", G_CALLBACK(on_install), NULL);
  g_signal_connect(b_update, "clicked", G_CALLBACK(on_update), NULL);
  g_signal_connect(b_remove, "clicked", G_CALLBACK(on_remove), NULL);
  g_signal_connect(b_refresh, "clicked", G_CALLBACK(on_refresh), NULL);
  g_signal_connect(b_updates, "clicked", G_CALLBACK(on_updates), NULL);

  gtk_widget_show_all(window);
  run("list", NULL);
  gtk_main();
  return 0;
}
