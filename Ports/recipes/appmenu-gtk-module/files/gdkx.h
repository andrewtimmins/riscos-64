/* gdkx.h for appmenu-gtk-module on RiscOS-64 (recipes/appmenu-gtk-module):
 * GTK here has the Wayland backend alone (recipes/gtk3), so it installs no
 * <gdk/gdkx.h>, which the module includes whatever the backends.  Its X11
 * code is behind GDK_WINDOWING_X11, never defined here; the one test made
 * outside it is that a display is X11's, which none is. */
#ifndef RISCOS64_GDKX_H
#define RISCOS64_GDKX_H
#include <gdk/gdk.h>
#define GDK_IS_X11_DISPLAY(display) 0
#endif
