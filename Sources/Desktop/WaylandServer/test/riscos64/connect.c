/* connect.c: wl_display_connect for weston's clients (linked with
 * --wrap=wl_display_connect): upstream asserts the connection was made,
 * which with no server running is a SIGABRT and nothing said; this says
 * why and exits instead.  RiscOS-64's, not weston's. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct wl_display;
struct wl_display *__real_wl_display_connect(const char *name);
struct wl_display *__wrap_wl_display_connect(const char *name);

struct wl_display *__wrap_wl_display_connect(const char *name)
{
  struct wl_display *d = __real_wl_display_connect(name);
  const char        *which = name != NULL ? name : getenv("WAYLAND_DISPLAY");

  if (d == NULL) {
    fprintf(stderr, "can't connect to the Wayland server at %s (%s): is it running?"
            " (*WaylandServer Status)\n", which != NULL ? which : "wayland-0", strerror(errno));
    exit(1);
  }
  return d;
}
