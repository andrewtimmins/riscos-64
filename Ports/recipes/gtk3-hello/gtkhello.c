/* gtkhello: a small GTK 3 program for the WaylandServer (no GtkBuilder:
 * gtk_builder_connect_signals needs GModule's dlsym on the program, which
 * a static program does not have). */
#include <gtk/gtk.h>

static void clicked(GtkButton *b, gpointer user)
{
	GtkLabel *l = user;
	const char *t = gtk_entry_get_text(GTK_ENTRY(g_object_get_data(G_OBJECT(b), "entry")));
	char *s = g_strdup_printf("Hello, %s, from GTK %d.%d.%d on RiscOS-64", *t ? t : "world",
	                          gtk_get_major_version(), gtk_get_minor_version(), gtk_get_micro_version());
	gtk_label_set_text(l, s);
	g_free(s);
}

static void activate(GtkApplication *app, gpointer user)
{
	GtkWidget *w = gtk_application_window_new(app), *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
	GtkWidget *label = gtk_label_new("GTK 3 on the RISC OS desktop, through Wayland");
	GtkWidget *entry = gtk_entry_new(), *button = gtk_button_new_with_label("Say hello");
	GtkWidget *check = gtk_check_button_new_with_label("A check box"), *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
	GtkWidget *combo = gtk_combo_box_text_new(), *progress = gtk_progress_bar_new(), *spin = gtk_spin_button_new_with_range(0, 10, 1);
	GtkWidget *sw = gtk_switch_new(), *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
	gtk_window_set_title(GTK_WINDOW(w), "GTK 3 on RiscOS-64");
	gtk_window_set_default_size(GTK_WINDOW(w), 480, 360);
	gtk_container_set_border_width(GTK_CONTAINER(box), 12);
	gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Type your name");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Acorn");
	gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "RISC OS");
	gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 1);
	gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(progress), 0.64);
	gtk_range_set_value(GTK_RANGE(scale), 64);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(check), TRUE);
	gtk_switch_set_active(GTK_SWITCH(sw), TRUE);
	g_object_set_data(G_OBJECT(button), "entry", entry);
	g_signal_connect(button, "clicked", G_CALLBACK(clicked), label);
	g_signal_connect(entry, "activate", G_CALLBACK(clicked), label);
	g_object_set_data(G_OBJECT(entry), "entry", entry);
	gtk_box_pack_start(GTK_BOX(row), check, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(row), sw, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(row), spin, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(row), combo, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), entry, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), button, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), scale, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(box), progress, FALSE, FALSE, 0);
	gtk_container_add(GTK_CONTAINER(w), box);
	gtk_widget_show_all(w);
}

int main(int argc, char **argv)
{
	GtkApplication *app = gtk_application_new("org.riscos64.GtkHello", G_APPLICATION_NON_UNIQUE);
	int r;
	g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
	r = g_application_run(G_APPLICATION(app), argc, argv);
	g_object_unref(app);
	return r;
}
