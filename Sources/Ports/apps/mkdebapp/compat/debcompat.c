/* debcompat: what Debian 13 (trixie) arm64 programs, run unchanged on
   Debian's own libstdc++ and libgcc_s (in the application's lib), need
   from the C library that CLib does not (yet) give.  Made by mkdebapp and
   preloaded (LD_PRELOAD) by the application's Launch when the program is
   C++.  Taken from !LibreOffice's locompat (Sources.Ports.apps.
   LibreOffice, tlibre) and !SuperTuxKart's stkcompat (tstk), less what
   is particular to those programs.  The C library's ones are weak, so a
   CLib that has them wins; the locale functions check whether CLib's
   locale_t already has glibc's layout (CLib 925150aa) and then change
   nothing.

   Why Debian's C++ runtime and not ours: our libgcc_s.so.1 finds unwind
   tables only through __register_frame_info and our libstdc++ has the
   generic locale model; Debian's finds tables through _dl_find_object
   (below) and its gnu locale model reads glibc's locale_t (below).

   Diagnosis: DEBCOMPAT_STACKDUMP=<seconds> (or SIGRTMIN+5, kill -40)
   prints where the main thread is; DEBCOMPAT_SEGV=1 prints where a
   crash was (and DEBCOMPAT_MAPS=1 the task's map); DEBCOMPAT_DLFO=1 logs each _dl_find_object. */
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
static const char mark[] = "debcompat";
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
/* A CLib whose locale_t already has glibc's layout (CLib 925150aa) needs
   no copy.  Asked once, of its builtin C locale (static, so reading past a
   musl-sized one stays in the library's own data). */
static int clib_layout = -1;
static int clib_has_layout(void) {
  if (clib_layout < 0) {
    locale_t c = real_newlocale(LC_ALL_MASK, "C", 0);
    clib_layout = c && ((struct glibc_locale *)c)->ctype_b == *__ctype_b_loc();
  }
  return clib_layout;
}
static locale_t wrap(locale_t m) {   /* m: one of musl's; a glibc-shaped copy */
  struct glibc_locale *g;
  if (!m || clib_has_layout()) return m;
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
  if (clib_has_layout()) return real_duplocale(l);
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
  if (getenv("DEBCOMPAT_DLFO"))
    fprintf(stderr, "debcompat: _dl_find_object(%p) = %d [%p %p] eh %p\n", pc, d.found ? 0 : -1,
            d.found ? r->dlfo_map_start : 0, d.found ? r->dlfo_map_end : 0, d.found ? r->dlfo_eh_frame : 0);
  return d.found ? 0 : -1;
}

/* ---- small glibc names -------------------------------------------------- */
WEAK size_t __strftime_l(char *s, size_t n, const char *f, const struct tm *tm, locale_t l) {
  return strftime_l(s, n, f, tm, l);
}
WEAK float fdiv(double x, double y) { return (float)(x / y); }
WEAK int pthread_attr_setaffinity_np(pthread_attr_t *a, size_t n, const void *set) {
  (void)a; (void)n; (void)set; return 0;
}

/* argz (glibc): a vector of NUL-terminated strings, end to end. */
WEAK int argz_create_sep(const char *s, int sep, char **argz, size_t *len) {
  size_t n = strlen(s);
  char *a, *w;
  *argz = 0; *len = 0;
  if (!n) return 0;
  if (!(a = malloc(n + 1))) return ENOMEM;
  w = a;
  for (const char *p = s; ; p++) {
    if (*p == sep || !*p) {
      if (w > a && w[-1] != 0) *w++ = 0;
      if (!*p) break;
    } else *w++ = *p;
  }
  if (w == a) { free(a); return 0; }
  *argz = a; *len = (size_t)(w - a);
  return 0;
}
WEAK int argz_append(char **argz, size_t *len, const char *buf, size_t blen) {
  char *a = realloc(*argz, *len + blen);
  if (!a && *len + blen) return ENOMEM;
  memcpy(a + *len, buf, blen);
  *argz = a; *len += blen;
  return 0;
}
WEAK int argz_insert(char **argz, size_t *len, char *before, const char *entry) {
  size_t el = strlen(entry) + 1, off;
  char *a;
  if (!before) return argz_append(argz, len, entry, el);
  if (before < *argz || before >= *argz + *len) return EINVAL;
  while (before > *argz && before[-1]) before--;
  off = (size_t)(before - *argz);
  if (!(a = realloc(*argz, *len + el))) return ENOMEM;
  memmove(a + off + el, a + off, *len - off);
  memcpy(a + off, entry, el);
  *argz = a; *len += el;
  return 0;
}
WEAK void argz_stringify(char *argz, size_t len, int sep) {
  if (!len) return;
  for (size_t i = 0; i + 1 < len; i++) if (!argz[i]) argz[i] = (char)sep;
}

/* libgfortran's (the solver's): trap control, which AArch64 cores
   generally lack anyway (glibc returns -1 there too), and the long double
   Bessel functions, at double precision. */
WEAK int feenableexcept(int e) { (void)e; return -1; }
WEAK int fedisableexcept(int e) { (void)e; return 0; }
WEAK int fegetexcept(void) { return 0; }
double jn(int, double); double yn(int, double);
WEAK long double jnl(int n, long double x) { return jn(n, (double)x); }
WEAK long double ynl(int n, long double x) { return yn(n, (double)x); }

/* Until CLib has them (the Firefox port adds them to CLib's glibc front
   door): thread_local destructors, and the reentrant protocol lookups. */
#include <netdb.h>
struct tdtor { void (*f)(void *); void *obj; struct tdtor *next; };
static pthread_key_t tdtor_key;
static pthread_once_t tdtor_once = PTHREAD_ONCE_INIT;
static void tdtor_run(void *p) {
  struct tdtor *d = p;
  while (d) { struct tdtor *n = d->next; d->f(d->obj); free(d); d = n; }
}
static void tdtor_init(void) { pthread_key_create(&tdtor_key, tdtor_run); }
WEAK int __cxa_thread_atexit_impl(void (*f)(void *), void *obj, void *dso) {
  struct tdtor *d;
  (void)dso;
  pthread_once(&tdtor_once, tdtor_init);
  if (!(d = malloc(sizeof *d))) return -1;
  d->f = f; d->obj = obj; d->next = pthread_getspecific(tdtor_key);
  pthread_setspecific(tdtor_key, d);
  return 0;
}
static pthread_mutex_t proto_lock = PTHREAD_MUTEX_INITIALIZER;
static int proto_copy(struct protoent *p, struct protoent *out, char *buf, size_t len, struct protoent **res) {
  size_t n = 0, need, i;
  char *w;
  *res = 0;
  if (!p) return ENOENT;
  while (p->p_aliases && p->p_aliases[n]) n++;
  need = (n + 1) * sizeof(char *) + strlen(p->p_name) + 1;
  for (i = 0; i < n; i++) need += strlen(p->p_aliases[i]) + 1;
  if (need + sizeof(char *) > len) return ERANGE;
  {
    char **al = (char **)(((uintptr_t)buf + 7) & ~(uintptr_t)7);
    w = (char *)(al + n + 1);
    out->p_aliases = al;
    for (i = 0; i < n; i++) { al[i] = strcpy(w, p->p_aliases[i]); w += strlen(w) + 1; }
    al[n] = 0;
    out->p_name = strcpy(w, p->p_name);
    out->p_proto = p->p_proto;
  }
  *res = out;
  return 0;
}
WEAK int getprotobyname_r(const char *name, struct protoent *out, char *buf, size_t len, struct protoent **res) {
  int r;
  pthread_mutex_lock(&proto_lock);
  r = proto_copy(getprotobyname(name), out, buf, len, res);
  pthread_mutex_unlock(&proto_lock);
  return r;
}
WEAK int getprotobynumber_r(int num, struct protoent *out, char *buf, size_t len, struct protoent **res) {
  int r;
  pthread_mutex_lock(&proto_lock);
  r = proto_copy(getprotobynumber(num), out, buf, len, res);
  pthread_mutex_unlock(&proto_lock);
  return r;
}

/* Diagnosis, for a hang: SIGRTMIN+5 sent to the process (kill -40 with
   musl's SIGRTMIN of 35), or DEBCOMPAT_STACKDUMP=<seconds> after start,
   makes the main thread print where it is (pc, lr and its frame records,
   with dladdr's names) to stderr, and carry on. */
#include <signal.h>
#include <ucontext.h>
static pthread_t main_thread;
static void where(const char *what, unsigned long a) {
  Dl_info di;
  if (dladdr((void *)a, &di) && di.dli_fname)
    fprintf(stderr, "debcompat:   %s %#lx %s+%#lx (%s)\n", what, a,
            strrchr(di.dli_fname, '/') ? strrchr(di.dli_fname, '/') + 1 : di.dli_fname,
            a - (unsigned long)di.dli_fbase, di.dli_sname ? di.dli_sname : "?");
  else
    fprintf(stderr, "debcompat:   %s %#lx\n", what, a);
}
static void print_stack(int sig, siginfo_t *si, void *ctx) {
  ucontext_t *u = ctx;
  unsigned long fp = u->uc_mcontext.regs[29], sp = u->uc_mcontext.sp;
  (void)sig; (void)si;
  fprintf(stderr, "debcompat: main thread stack:\n");
  where("pc", u->uc_mcontext.pc);
  where("lr", u->uc_mcontext.regs[30]);
  for (int i = 0; i < 48 && fp >= sp && fp < sp + (8u << 20) && !(fp & 7); i++) {
    unsigned long next = ((unsigned long *)fp)[0], lr = ((unsigned long *)fp)[1];
    where("fr", lr);
    if (next <= fp) break;
    fp = next;
  }
}
/* DEBCOMPAT_SEGV=1: a crash (SIGSEGV, SIGBUS, SIGILL, SIGTRAP) prints
   the faulting address and the thread's stack as above, then the signal
   is taken again with its default action (tgbm, for Chromium's early
   SIGSEGV). */
static void print_crash(int sig, siginfo_t *si, void *ctx) {
  ucontext_t *u = ctx;
  fprintf(stderr, "debcompat: signal %d at address %p\n", sig, si->si_addr);
  for (int i = 0; i < 31; i++)
    fprintf(stderr, "debcompat:   x%d %#llx%s", i, (unsigned long long)u->uc_mcontext.regs[i], i % 4 == 3 ? "\n" : "");
  fprintf(stderr, "\ndebcompat:   sp %#llx\n", (unsigned long long)u->uc_mcontext.sp);
  print_stack(sig, si, ctx);
  if (getenv("DEBCOMPAT_MEM")) {   /* the 256 bytes from x19, often the object */
    const unsigned char *b = (const unsigned char *)(u->uc_mcontext.regs[19] & ~15ul);
    for (int i = 0; i < 256; i += 16) {
      fprintf(stderr, "debcompat: %p:", (void *)(b + i));
      for (int j = 0; j < 16; j++) fprintf(stderr, " %02x", b[i + j]);
      fprintf(stderr, "\n");
    }
  }
  if (getenv("DEBCOMPAT_MAPS")) {
    FILE *m = fopen("/proc/self/maps", "r");
    char l[512];
    while (m && fgets(l, sizeof l, m)) fprintf(stderr, "debcompat: map %s", l);
    if (m) fclose(m);
  }
  signal(sig, SIG_DFL);
}
/* ...and the program may not take those signals back (Chromium installs
   its own handlers early): its sigaction for them changes nothing. */
static int segv_mode;
int sigaction(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old) {
  static int (*real)(int, const struct sigaction *, struct sigaction *);
  if (!real) real = (int (*)(int, const struct sigaction *, struct sigaction *))dlsym(RTLD_NEXT, "sigaction");
  if (segv_mode > 1 && sa && (sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGTRAP))
    return real(sig, 0, old);
  return real(sig, sa, old);
}
static void *stackdump(void *arg) {
  sleep((unsigned)(long)arg);
  pthread_kill(main_thread, SIGRTMIN + 6);
  return 0;
}
static void dump_main(int sig) { (void)sig; pthread_kill(main_thread, SIGRTMIN + 6); }
__attribute__((constructor)) static void debcompat_init(void) {
  const char *sd = getenv("DEBCOMPAT_STACKDUMP");
  main_thread = pthread_self();
  signal(SIGRTMIN + 5, dump_main);
  {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = print_stack;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigaction(SIGRTMIN + 6, &sa, 0);
  }
  if (getenv("DEBCOMPAT_SEGV")) {
    static const int sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGTRAP };
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = print_crash;
    sa.sa_flags = SA_SIGINFO;
    for (unsigned i = 0; i < sizeof sigs / sizeof sigs[0]; i++) sigaction(sigs[i], &sa, 0);
    segv_mode = 2;
  }
  if (sd && atoi(sd) > 0) {
    pthread_t t;
    pthread_create(&t, 0, stackdump, (void *)(long)atoi(sd));
  }
}

/* glibc 2.41's cospi and cospif (cos(pi x)), which Debian's libmvec.so.1
   (carried by mkdebapp, borrow) imports. */
double cos(double); float cosf(float);
WEAK double cospi(double x) { return cos(3.14159265358979323846 * x); }
WEAK float cospif(float x) { return cosf(3.14159265f * x); }

/* ATK 2.52's names that Debian 13's libatk-bridge-2.0.so.0 (2.56, carried
   by Chromium and others) imports and our ATK (2.38, !UnixGUI) lacks: no
   help text, no text selections.  Weak, so a newer ATK wins. */
WEAK const char *atk_object_get_help_text(void *accessible) { (void)accessible; return NULL; }
WEAK void *atk_document_get_text_selections(void *document) { (void)document; return NULL; }
WEAK int atk_document_set_text_selections(void *document, void *selections) { (void)document; (void)selections; return 0; }
