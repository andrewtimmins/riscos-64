/* ffstubs.c: GDK X11 entry points Debian's Firefox ESR imports that our
 * libgdk-3.so.0 lacks until recipes/gtk3 -10 (files/gdk-x11-stubs.c) is built;
 * never reached on Wayland, only needed by the loader.  Preloaded by Launch. */
#define ZERO(t, n, ...) t n(__VA_ARGS__); t n(__VA_ARGS__) { return 0; }
ZERO(unsigned long, gdk_x11_atom_to_xatom, void *a)
ZERO(void *, gdk_x11_xatom_to_atom, unsigned long a)
ZERO(void *, gdk_x11_screen_lookup_visual, void *s, unsigned long id)

/* glibc's __strftime_l, which Debian's libstdc++.so.6 (carried in lib: see
 * mkfirefox) imports and CLib's libc.so cannot export (musl keeps an
 * internal name of its own): strftime_l under its glibc name. */
#include <stddef.h>
#include <time.h>
#include <locale.h>
size_t __strftime_l(char *s, size_t n, const char *f, const struct tm *t, locale_t l);
size_t __strftime_l(char *s, size_t n, const char *f, const struct tm *t, locale_t l)
{
  return strftime_l(s, n, f, t, l);
}
