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

/* oldertest: the Printers page's "Add an older printer" lists (c.prntsetup
 * itself, its SWIs answered from this computer's copy of !PrintDefs) against
 * every printer definition there.  Each &FC6 file must be offered as a model
 * of its maker, read when chosen, with all its graphics modes; and every
 * PDumper the definitions name (5.30's seven) must be reached.
 *
 *   oldertest <!PrintDefs directory> */

#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define main prntsetup_main
#include "../c/prntsetup"
#undef main

static const char *root;                /* the host's !PrintDefs */
static int         failed, checks;

#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); failed++; } } while (0)

/* A RISC OS name under "PD:" (this computer's !PrintDefs) as a host path:
 * '.' and '/' swapped, as RISC OS and Unix swap them */
static void host_path(const char *ro, char *out, size_t size)
{
  size_t n;

  if (strncmp(ro, "PD.", 3) == 0)
    ro += 3;
  n = (size_t)snprintf(out, size, "%s/", root);
  for (; *ro != 0 && n + 1 < size; ro++)
    out[n++] = *ro == '.' ? '/' : *ro == '/' ? '.' : *ro;
  out[n] = 0;
}

/* The object at a RISC OS name: 0 none, 1 file (with ",fc6" found), 2 dir */
static int object(const char *ro, char *path, size_t size, long *len)
{
  struct stat st;
  char        p[1024];

  host_path(ro, p, sizeof p);
  if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) {
    snprintf(path, size, "%s", p);
    return 2;
  }
  snprintf(path, size, "%s,fc6", p);
  if (stat(path, &st) == 0) {
    *len = (long)st.st_size;
    return 1;
  }
  return 0;
}

_kernel_oserror *_swix(int swi, unsigned mask, ...)
{
  static _kernel_oserror err = { 1, "not here" };
  long    in[10] = { 0 }, out[10] = { 0 };
  long   *to[10] = { 0 };
  va_list ap;
  bool    error = false;

  va_start(ap, mask);
  for (int r = 0; r < 10; r++)
    if (mask & (1u << r))
      in[r] = va_arg(ap, long);
  for (int r = 0; r < 10; r++)
    if (mask & (1u << (31 - r)))
      to[r] = va_arg(ap, long *);
  va_end(ap);

  switch (swi) {
  case OS_ReadVarVal:
    if (strcmp((const char *)in[0], "PrintDefs$Dir") == 0) {
      snprintf((char *)in[1], (size_t)in[2], "PD");
      out[2] = 2;
    } else
      error = true;
    break;
  case OS_File: {
    char path[1024];
    long len = 0;
    int  t = object((const char *)in[1], path, sizeof path, &len);
    if (in[0] == 17) {
      out[0] = t;
      out[4] = len;
    } else if (in[0] == 16 && t == 1) {
      FILE *f = fopen(path, "rb");
      if (f == NULL || fread((void *)in[2], 1, (size_t)len, f) != (size_t)len)
        error = true;
      if (f != NULL)
        fclose(f);
    } else
      error = true;
    break;
  }
  case OS_GBPB: {
    /* 10: entries from in[4], as many as fit, each 20 bytes of load, exec,
     * length, attributes, type, then the name, word aligned */
    char           path[1024];
    long           len, at = 0, i = 0, n = 0;
    DIR           *d;
    struct dirent *e;
    char          *buf = (char *)in[2];
    if (in[0] != 10 || object((const char *)in[1], path, sizeof path, &len) != 2 || (d = opendir(path)) == NULL) {
      error = true;
      break;
    }
    while ((e = readdir(d)) != NULL && n < in[3]) {
      char        p[1100], name[256];
      struct stat st;
      size_t      k = strlen(e->d_name);
      uint32_t   *w;
      if (e->d_name[0] == '.' || i++ < in[4])
        continue;
      snprintf(p, sizeof p, "%s/%s", path, e->d_name);
      if (stat(p, &st) != 0)
        continue;
      snprintf(name, sizeof name, "%s", e->d_name);
      for (char *c = name; *c != 0; c++)
        if (*c == '.')
          *c = '/';
      if (at + (long)((20 + k + 1 + 3) & ~3u) > in[5]) {
        i--;                            /* no room: the next call starts here */
        break;
      }
      w = (uint32_t *)(void *)(buf + at);
      memset(w, 0, 20);
      if (S_ISDIR(st.st_mode))
        w[4] = 2;
      else {
        w[4] = 1;
        if (k > 4 && name[k - 4] == ',') {
          w[0] = 0xFFF00000u | (uint32_t)strtoul(name + k - 3, NULL, 16) << 8;
          name[k - 4] = 0;
        }
      }
      snprintf(buf + at + 20, 256, "%s", name);
      at += (long)((20 + strlen(name) + 1 + 3) & ~3u);
      n++;
    }
    out[3] = n;
    out[4] = e == NULL ? -1 : i;
    if (n == 0 && e != NULL)
      error = true;               /* an entry bigger than the buffer */
    closedir(d);
    break;
  }
  case OS_FSControl:
    error = true;
    break;
  default:
    break;
  }
  for (int r = 0; r < 10; r++)
    if (to[r] != NULL)
      *to[r] = out[r];
  return error ? &err : NULL;
}

_kernel_oserror *_kernel_last_oserror(void) { return NULL; }

/* The window side: not this test's (pageshots and clicktest draw and click
 * the page); the dialogue's lists are only the model's here */
bool ui_cards(void) { return false; }
void ui_target(int which) { (void)which; }
const char *uk_msg(const char *token) { return token; }
void ui_icon(ui_kind_t kind, int x0, int y0, int x1, int y1, const char *text, unsigned fg, unsigned bg, bool on,
             bool shaded, unsigned room, const char *extra, int role, int index)
{
  (void)kind, (void)x0, (void)y0, (void)x1, (void)y1, (void)text, (void)fg, (void)bg, (void)on, (void)shaded,
    (void)room, (void)extra, (void)role, (void)index;
}
void up_start(const up_page_t *p, long main_window) { (void)p, (void)main_window; }
void up_show(bool force) { (void)force; }
int  up_find(long window, long icon, int *index) { (void)window, (void)icon, (void)index; return -1; }
bool up_take(int role, int index, char *to, size_t size)
{
  (void)role, (void)index;
  if (size > 0)
    to[0] = 0;
  return false;
}
void up_dialogue(bool open, const char *title) { (void)open, (void)title; }
bool up_dialogue_open(void) { return true; }
long up_dialogue_window(void) { return -1; }
void up_caret(int role, int index) { (void)role, (void)index; }

const char *plugin_message(const char *token) { return token; }
void plugin_on_entering(void (*f)(long)) { (void)f; }
void plugin_on_help(const char *(*f)(long, long)) { (void)f; }
_Noreturn void plugin_run(const plugin_t *p, const char *dir_variable, int argc, char *argv[])
{
  (void)p, (void)dir_variable, (void)argc, (void)argv;
  abort();
}

/* --- what the files say ---------------------------------------------------------- */

#define MOST 400
static struct {
  char     path[160];               /* Maker.Leaf or Maker.Dir.Leaf, RISC OS */
  unsigned modes;
  char     dumpers[160];
  int      seen;
} defs[MOST];
static int ndefs;

static void walk(const char *host, const char *ro, int depth)
{
  DIR           *d = opendir(host);
  struct dirent *e;

  if (d == NULL)
    return;
  while ((e = readdir(d)) != NULL) {
    char        p[1024], r[300];
    struct stat st;
    size_t      k = strlen(e->d_name);
    if (e->d_name[0] == '.' || e->d_name[0] == '!')
      continue;
    snprintf(p, sizeof p, "%s/%s", host, e->d_name);
    snprintf(r, sizeof r, "%s%s%.*s", ro, ro[0] != 0 ? "." : "", (int)(k > 4 && strcmp(e->d_name + k - 4, ",fc6") == 0 ? k - 4 : k),
             e->d_name);
    for (char *c = r + strlen(ro); *c != 0; c++)
      if (*c == '.' && c != r + strlen(ro))
        *c = '/';
    if (stat(p, &st) != 0)
      continue;
    if (S_ISDIR(st.st_mode))
      walk(p, r, depth + 1);
    else if (k > 4 && strcmp(e->d_name + k - 4, ",fc6") == 0 && ndefs < MOST) {
      FILE    *f = fopen(p, "rb");
      uint8_t *b = malloc((size_t)st.st_size);
      char     err[100];
      static prdefs_t pd;
      if (f != NULL && b != NULL && fread(b, 1, (size_t)st.st_size, f) == (size_t)st.st_size &&
          prdefs_parse(b, (size_t)st.st_size, &pd, err, sizeof err)) {
        snprintf(defs[ndefs].path, sizeof defs[ndefs].path, "%s", r);
        defs[ndefs].modes = pd.modes;
        for (unsigned i = 0; i < pd.modes; i++)
          if (strstr(defs[ndefs].dumpers, pd.mode[i].dumper_name) == NULL)
            snprintf(defs[ndefs].dumpers + strlen(defs[ndefs].dumpers),
                     sizeof defs[ndefs].dumpers - strlen(defs[ndefs].dumpers), "%s ", pd.mode[i].dumper_name);
        ndefs++;
      } else
        CHECK(0, "%s: not parsed", p);
      if (f != NULL)
        fclose(f);
      free(b);
    }
  }
  closedir(d);
}

int main(int argc, char *argv[])
{
  static const char *const seven[] = { "PDumperCX", "PDumperCX2", "PDumperDM", "PDumperE2", "PDumperIW",
                                       "PDumperLJ", "PDumperPCL" };
  char printers[1024];
  prp_older_t *o = &m.old;
  int          listed = 0;

  if (argc != 2) {
    fprintf(stderr, "oldertest <!PrintDefs directory>\n");
    return 2;
  }
  root = argv[1];
  snprintf(printers, sizeof printers, "%s/Printers", root);
  walk(printers, "", 0);
  CHECK(ndefs >= 158, "only %d definitions found in %s", ndefs, printers);

  open_older(NULL);
  CHECK(o->nmakers > 0, "no makers listed");
  for (int k = 0; k < o->nmakers; k++) {
    choose_maker(k);
    CHECK(o->maker == k, "maker %s not chosen", o->makers[k]);
    for (int j = 0; j < o->nmodels; j++) {
      char path[160];
      int  d;
      choose_model(j);
      snprintf(path, sizeof path, "%s.%s", o->makers[k], o->model_leaf[j]);
      CHECK(o->model == j, "%s listed but not read", path);
      for (d = 0; d < ndefs && strcmp(defs[d].path, path) != 0; d++)
        ;
      CHECK(d < ndefs, "%s listed, not a definition", path);
      if (d < ndefs) {
        defs[d].seen++;
        CHECK((unsigned)o->nmodes == defs[d].modes, "%s: %d modes listed of %u", path, o->nmodes, defs[d].modes);
      }
      listed++;
    }
  }
  for (int d = 0; d < ndefs; d++)
    CHECK(defs[d].seen == 1, "%s (%s) listed %d times", defs[d].path, defs[d].dumpers, defs[d].seen);
  for (unsigned s = 0; s < sizeof seven / sizeof seven[0]; s++) {
    int models = 0, shown = 0;
    for (int d = 0; d < ndefs; d++) {
      char w[24];
      snprintf(w, sizeof w, "%s ", seven[s]);
      if (strstr(defs[d].dumpers, w) != NULL) {
        models++;
        shown += defs[d].seen == 1;
      }
    }
    printf("oldertest: %-10s %3d models, %3d listed\n", seven[s], models, shown);
    CHECK(models > 0 && shown == models, "%s: %d of %d models listed", seven[s], shown, models);
  }
  printf("oldertest: %d makers, %d models listed of %d definitions; %d checks, %d failed\n", o->nmakers, listed,
         ndefs, checks, failed);
  return failed != 0;
}
