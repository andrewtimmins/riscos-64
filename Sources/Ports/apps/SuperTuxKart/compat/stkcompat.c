/* stkcompat: what Debian 13's SuperTuxKart, run on Debian's own libstdc++
   and libgcc_s (in !SuperTuxKart.lib), needs from the C library that CLib
   does not (yet) give.  Preloaded (LD_PRELOAD) by !SuperTuxKart.Launch.
   The C library's ones are weak, so a CLib that has them wins.

   Why Debian's C++ runtime and not ours: our libgcc_s.so.1 is GCC's
   bare-metal unwinder, which finds a frame's unwind tables only through
   __register_frame_info (crtbegin), and our shared objects carry no
   PT_GNU_EH_FRAME, so a C++ exception thrown in a Debian program aborted
   in _Unwind_RaiseException; and our libstdc++ has the generic locale
   model.  Debian's unwinder finds tables through _dl_find_object (below),
   and its libstdc++'s gnu locale model reads glibc's locale_t (below).

   The same pieces as !LibreOffice's locompat (Sources.Ports.apps.
   LibreOffice, tlibre), taken from it: the glibc locale_t layout,
   _dl_find_object and __strftime_l.  The lasting fix is CLib's (glibc's
   locale_t layout, _dl_find_object and __strftime_l in the front door,
   PT_GNU_EH_FRAME in every shared object), then this goes. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <locale.h>
#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <stdint.h>
const unsigned short **__ctype_b_loc(void);
const int32_t **__ctype_tolower_loc(void);
const int32_t **__ctype_toupper_loc(void);

#define WEAK __attribute__((weak, visibility("default")))
#define EXPORT __attribute__((visibility("default")))

/* ---- glibc's locale_t layout -------------------------------------------
   glibc's struct __locale_struct is { __locales[13]; __ctype_b;
   __ctype_tolower; __ctype_toupper; __names[13] }.  libstdc++'s gnu
   locale model (Debian's) reads the three table pointers straight out of
   it.  musl's is { cat[6] }, at the same place as glibc's first six
   __locales (LC_CTYPE..LC_MESSAGES are 0..5 in both), so a glibc-shaped
   block whose first six words are musl's serves both. */
struct glibc_locale {
  const void *cat[13];
  const unsigned short *ctype_b;
  const int *ctype_tolower, *ctype_toupper;
  const char *names[13];
};
_Static_assert(__builtin_offsetof(struct glibc_locale, ctype_b) == 104, "glibc layout");
_Static_assert(__builtin_offsetof(struct glibc_locale, names) == 128, "glibc layout");
static const char mark[] = "stkcompat";
#define MINE(l) ((l) && (l) != LC_GLOBAL_LOCALE && ((struct glibc_locale *)(l))->names[12] == mark)

static locale_t (*real_newlocale)(int, const char *, locale_t);
static locale_t (*real_duplocale)(locale_t);
static void (*real_freelocale)(locale_t);
static void reals(void) {
  if (!real_newlocale) {
    real_freelocale = (void (*)(locale_t))dlsym(RTLD_NEXT, "freelocale");
    real_duplocale = (locale_t (*)(locale_t))dlsym(RTLD_NEXT, "duplocale");
    real_newlocale = (locale_t (*)(int, const char *, locale_t))dlsym(RTLD_NEXT, "newlocale");
  }
}
static locale_t wrap(locale_t m) {   /* m: one of musl's; a glibc-shaped copy */
  struct glibc_locale *g;
  if (!m) return 0;
  g = calloc(1, sizeof *g);
  if (!g) { real_freelocale(m); errno = ENOMEM; return 0; }
  memcpy(g->cat, m, 6 * sizeof(void *));
  g->ctype_b = *__ctype_b_loc();
  g->ctype_tolower = *__ctype_tolower_loc();
  g->ctype_toupper = *__ctype_toupper_loc();
  for (int i = 0; i < 12; i++) g->names[i] = "C";
  g->names[12] = mark;
  real_freelocale(m);   /* frees only one musl allocated */
  return (locale_t)g;
}
EXPORT locale_t newlocale(int mask, const char *name, locale_t base) {
  locale_t r;
  reals();
  if (MINE(base)) {
    /* musl changes an allocated locale in place: its first six words */
    return real_newlocale(mask, name, base);
  }
  r = real_newlocale(mask, name, base);
  if (r && r == base) return r;
  return wrap(r);
}
EXPORT locale_t __newlocale(int mask, const char *name, locale_t base) { return newlocale(mask, name, base); }
EXPORT locale_t duplocale(locale_t l) {
  reals();
  if (MINE(l)) {
    struct glibc_locale *g = malloc(sizeof *g);
    if (g) memcpy(g, l, sizeof *g);
    return (locale_t)g;
  }
  return wrap(real_duplocale(l));
}
EXPORT locale_t __duplocale(locale_t l) { return duplocale(l); }
EXPORT void freelocale(locale_t l) {
  reals();
  if (MINE(l)) free(l); else real_freelocale(l);
}
EXPORT void __freelocale(locale_t l) { freelocale(l); }

/* ---- _dl_find_object (glibc 2.35), for libgcc_s's unwinder ------------ */
struct dl_find_object {
  unsigned long long dlfo_flags;
  void *dlfo_map_start, *dlfo_map_end;
  struct link_map *dlfo_link_map;
  void *dlfo_eh_frame;
  unsigned long long __dlfo_reserved[7];
};
struct dfo { unsigned long pc; struct dl_find_object *r; int found; };
static int dfo_cb(struct dl_phdr_info *info, size_t size, void *data) {
  struct dfo *d = data;
  unsigned long lo = ~0UL, hi = 0; int in = 0; void *eh = 0;
  (void)size;
  for (int i = 0; i < info->dlpi_phnum; i++) {
    const ElfW(Phdr) *p = &info->dlpi_phdr[i];
    if (p->p_type == PT_LOAD) {
      unsigned long s = info->dlpi_addr + p->p_vaddr, e = s + p->p_memsz;
      if (s < lo) lo = s;
      if (e > hi) hi = e;
      if (d->pc >= s && d->pc < e) in = 1;
    } else if (p->p_type == PT_GNU_EH_FRAME) {
      eh = (void *)(info->dlpi_addr + p->p_vaddr);
    }
  }
  if (!in) return 0;
  d->r->dlfo_flags = 0;
  d->r->dlfo_map_start = (void *)lo;
  d->r->dlfo_map_end = (void *)hi;
  d->r->dlfo_link_map = 0;
  d->r->dlfo_eh_frame = eh;
  d->found = 1;
  return 1;
}
WEAK int _dl_find_object(void *pc, struct dl_find_object *r) {
  struct dfo d = { (unsigned long)pc, r, 0 };
  dl_iterate_phdr(dfo_cb, &d);
  if (getenv("STKCOMPAT_DLFO"))
    fprintf(stderr, "stkcompat: _dl_find_object(%p) = %d [%p %p] eh %p\n", pc, d.found ? 0 : -1,
            d.found ? r->dlfo_map_start : 0, d.found ? r->dlfo_map_end : 0, d.found ? r->dlfo_eh_frame : 0);
  return d.found ? 0 : -1;
}

/* ---- small glibc names -------------------------------------------------- */
WEAK size_t __strftime_l(char *s, size_t n, const char *f, const struct tm *tm, locale_t l) {
  return strftime_l(s, n, f, tm, l);
}

/* Debian's libgomp1 (libsquish's OpenMP) imports this; CLib has it from
   830806da (clib -7), whose libc.so then wins.  Until a card has that
   CLib: accepted, and the thread runs wherever the scheduler puts it. */
WEAK int pthread_attr_setaffinity_np(pthread_attr_t *a, size_t n, const void *set) {
  (void)a; (void)n; (void)set; return 0;
}
