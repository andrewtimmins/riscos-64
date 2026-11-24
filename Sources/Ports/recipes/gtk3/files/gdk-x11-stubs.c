/* gdk-x11-stubs.c: GDK's X11 backend entry points, for Linux programs built
 * against Debian's GTK 3 (which has both backends) running on ours (Wayland
 * only).  Programs ask GDK_IS_X11_DISPLAY() and friends before using the
 * backend; the type functions return 0 (no type), which
 * g_type_check_instance_is_a() answers FALSE to without a warning, so the
 * X11 paths are never taken.  The rest are here only so that such programs
 * load: the loader binds every symbol at start-up.  They do nothing.
 * Only libgdk-3.so.0 has them (recipes/gtk3), never the static library.
 * tports6, 22/11/2026. */
typedef unsigned long GType;

#define TYPE(n) GType n(void); GType n(void) { return 0; }
TYPE(gdk_x11_app_launch_context_get_type)
TYPE(gdk_x11_cursor_get_type)
TYPE(gdk_x11_device_core_get_type)
TYPE(gdk_x11_device_manager_core_get_type)
TYPE(gdk_x11_device_manager_xi2_get_type)
TYPE(gdk_x11_device_xi2_get_type)
TYPE(gdk_x11_display_get_type)
TYPE(gdk_x11_display_manager_get_type)
TYPE(gdk_x11_drag_context_get_type)
TYPE(gdk_x11_gl_context_get_type)
TYPE(gdk_x11_keymap_get_type)
TYPE(gdk_x11_monitor_get_type)
TYPE(gdk_x11_screen_get_type)
TYPE(gdk_x11_visual_get_type)
TYPE(gdk_x11_window_get_type)

#define ZERO(t, n, ...) t n(__VA_ARGS__); t n(__VA_ARGS__) { return 0; }
#define NONE(n, ...) void n(__VA_ARGS__); void n(__VA_ARGS__) { }
ZERO(void *, gdk_x11_display_get_xdisplay, void *d)
ZERO(void *, gdk_x11_get_default_xdisplay, void)
ZERO(unsigned long, gdk_x11_get_default_root_xwindow, void)
ZERO(int, gdk_x11_get_default_screen, void)
ZERO(unsigned long, gdk_x11_window_get_xid, void *w)
ZERO(void *, gdk_x11_window_foreign_new_for_display, void *d, unsigned long w)
ZERO(void *, gdk_x11_window_lookup_for_display, void *d, unsigned long w)
ZERO(unsigned int, gdk_x11_get_server_time, void *w)
ZERO(unsigned int, gdk_x11_display_get_user_time, void *d)
ZERO(const char *, gdk_x11_display_get_startup_notification_id, void *d)
ZERO(void *, gdk_x11_lookup_xdisplay, void *x)
ZERO(int, gdk_x11_screen_get_screen_number, void *s)
ZERO(const char *, gdk_x11_screen_get_window_manager_name, void *s)
ZERO(int, gdk_x11_screen_supports_net_wm_hint, void *s, void *a)
ZERO(unsigned long, gdk_x11_screen_get_current_desktop, void *s)
ZERO(unsigned long, gdk_x11_screen_get_number_of_desktops, void *s)
ZERO(void *, gdk_x11_screen_get_xscreen, void *s)
ZERO(unsigned long, gdk_x11_get_xatom_by_name_for_display, void *d, const char *n)
ZERO(unsigned long, gdk_x11_atom_to_xatom_for_display, void *d, void *a)
ZERO(const char *, gdk_x11_get_xatom_name_for_display, void *d, unsigned long a)
ZERO(int, gdk_x11_display_error_trap_pop, void *d)
NONE(gdk_x11_display_error_trap_push, void *d)
NONE(gdk_x11_display_error_trap_pop_ignored, void *d)
NONE(gdk_x11_display_set_startup_notification_id, void *d, const char *id)
NONE(gdk_x11_display_grab, void *d)
NONE(gdk_x11_display_ungrab, void *d)
NONE(gdk_x11_window_set_user_time, void *w, unsigned int t)
NONE(gdk_x11_window_move_to_current_desktop, void *w)
NONE(gdk_x11_window_set_utf8_property, void *w, const char *n, const char *v)
NONE(gdk_x11_window_set_theme_variant, void *w, const char *v)
NONE(gdk_x11_window_set_hide_titlebar_when_maximized, void *w, int h)
NONE(gdk_x11_set_sm_client_id, const char *id)
/* Debian's Firefox ESR (tfirefox, 24/11/2026). */
ZERO(unsigned long, gdk_x11_atom_to_xatom, void *a)
ZERO(void *, gdk_x11_xatom_to_atom, unsigned long a)
ZERO(void *, gdk_x11_screen_lookup_visual, void *s, unsigned long id)
