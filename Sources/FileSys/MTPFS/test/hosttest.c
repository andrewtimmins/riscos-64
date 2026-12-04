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

/* hosttest.c: MTPFS's host test (Doc.Plans.Phones 6): c.ptp, c.names and
 * c.mtpfs against a fake phone (fakephone.c), the VFS driver driven as
 * the kernel and FileSwitch drive it. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "fakephone.h"
#include "mtpfs.h"

static int failures, checks;

#define CHECK(c)                                                                 \
  do {                                                                           \
    checks++;                                                                    \
    if (!(c)) {                                                                  \
      failures++;                                                                \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                        \
    }                                                                            \
  } while (0)

/* --- the OS, as c.module gives it on RISC OS --------------------------------------- */

unsigned long mtp_now_cs(void)
{
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (unsigned long)t.tv_sec * 100ul + (unsigned long)t.tv_nsec / 10000000ul;
}

void mtp_sleep_ms(unsigned ms)
{
  struct timespec t = { ms / 1000, (long)(ms % 1000) * 1000000l };
  nanosleep(&t, NULL);
}

static bool quiet;

void mtp_log(const char *fmt, ...)
{
  va_list ap;
  if (quiet)
    return;
  va_start(ap, fmt);
  printf("  log: ");
  vprintf(fmt, ap);
  printf("\n");
  va_end(ap);
}

_kernel_oserror *mtp_error(int number, const char *token_default, const char *p0)
{
  static _kernel_oserror e[4];
  static unsigned        next;
  _kernel_oserror       *out = &e[next++ % 4];
  const char            *text = strchr(token_default, ':');
  size_t                 n = 0;

  text = text != NULL ? text + 1 : token_default;
  out->errnum = number;
  for (const char *c = text; *c != '\0' && n + 1 < sizeof out->errmess; c++) {
    if (c[0] == '%' && c[1] == '0' && p0 != NULL) {
      n += (size_t)snprintf(out->errmess + n, sizeof out->errmess - n, "%s", p0);
      c++;
      continue;
    }
    out->errmess[n++] = *c;
  }
  out->errmess[n < sizeof out->errmess ? n : sizeof out->errmess - 1] = '\0';
  return out;
}

static mtp_disc_t *mounted[8];
static char        mounted_name[8][32];
static bool        mounted_ro[8];
static int         refuse_dismount;

_kernel_oserror *mtp_os_mount(mtp_disc_t *disc, const char *name, bool read_only, void **mount)
{
  for (unsigned i = 0; i < 8; i++)
    if (mounted[i] == NULL) {
      mounted[i] = disc;
      snprintf(mounted_name[i], sizeof mounted_name[i], "%s", name);
      mounted_ro[i] = read_only;
      *mount = &mounted[i];
      return NULL;
    }
  return mtp_error(1, "x:full", NULL);
}

_kernel_oserror *mtp_os_dismount(void *mount, const char *name)
{
  mtp_disc_t **slot = mount;
  (void)name;
  if (refuse_dismount > 0) {
    refuse_dismount--;
    return mtp_error(0x10000 + 161 * 256 + 0xC4, "x:in use", NULL);
  }
  *slot = NULL;
  return NULL;
}

static mtp_disc_t *disc_named(const char *name)
{
  for (unsigned i = 0; i < 8; i++)
    if (mounted[i] != NULL && strcmp(mounted_name[i], name) == 0)
      return mounted[i];
  return NULL;
}

/* --- a phone ------------------------------------------------------------------------- */

static fake_t    phone;
static mtp_dev_t dev;

static void setup(void (*tweak)(fake_t *f))
{
  ptp_transport_t t;

  fake_init(&phone);
  if (tweak != NULL)
    tweak(&phone);
  memset(&dev, 0, sizeof dev);
  dev.used = true;
  t = fake_transport(&phone);
  if (!ptp_init(&dev.ptp, &t))
    abort();
  dev.ptp.timeout_ms = dev.ptp.response_ms = 10;
}

static void teardown(void)
{
  quiet = true;
  (void)mtp_dev_stop(&dev);
  quiet = false;
  ptp_close(&dev.ptp);
  fake_free(&phone);
}

static void populate(fake_t *f)
{
  fake_obj_t *dcim = fake_add(f, 0x00010001u, 0, "DCIM", true, NULL, 0);
  fake_obj_t *cam = fake_add(f, 0x00010001u, dcim->handle, "Camera", true, NULL, 0);
  fake_add(f, 0x00010001u, 0, "Download", true, NULL, 0);
  fake_add(f, 0x00010001u, cam->handle, "IMG_0001.jpg", false, NULL, 300000);
  fake_add(f, 0x00010001u, cam->handle, "IMG_0002.jpg", false, NULL, 1024 - 12);
  fake_add(f, 0x00010001u, 0, "notes.txt", false, "hello phone\n", 12);
  fake_add(f, 0x00010001u, 0, "Program,ff8", false, "\x01\x02\x03\x04", 4);
  fake_add(f, 0x00010001u, 0, "bad:name", false, "x", 1);
}

#define D (&mtp_driver)

static uint64_t look(mtp_disc_t *d, uint64_t dir, const char *name)
{
  uint64_t ino = 0;
  _kernel_oserror *e = D->lookup(d, dir, name, &ino);
  if (e != NULL)
    printf("  lookup %s: %s\n", name, e->errmess);
  return ino;
}

static unsigned count_dir(mtp_disc_t *d, uint64_t dir, char names[][64], unsigned most)
{
  uint64_t    index = 0;
  bool        end = false;
  vfs_entry_t e;
  unsigned    n = 0;

  while (D->read_dir(d, dir, &index, &e, &end) == NULL && !end) {
    if (n < most)
      snprintf(names[n], 64, "%.63s", e.name);
    n++;
  }
  return n;
}

static bool listed(char names[][64], unsigned n, const char *name)
{
  for (unsigned i = 0; i < n; i++)
    if (strcmp(names[i], name) == 0)
      return true;
  return false;
}

/* FileSwitch's save: create, open, extent 0, write, attributes, close. */
static _kernel_oserror *save(mtp_disc_t *d, uint64_t dir, const char *name, uint32_t type,
                             const void *data, uint64_t n, uint64_t *ino)
{
  vfs_attr_t       a = { .kind = VFS_FILE, .access = 0x33,
                         .load = 0xFFF00000u | type << 8, .exec = 0x12345678u };
  void            *f = NULL;
  _kernel_oserror *e;

  if ((e = D->lookup(d, dir, name, ino)) != NULL)
    return e;
  if (*ino == 0 && (e = D->create(d, dir, name, &a, ino)) != NULL)
    return e;
  if ((e = D->open(d, *ino, VFS_OPEN_READ | VFS_OPEN_WRITE, NULL, &f)) != NULL)
    return e;
  if ((e = D->truncate(d, *ino, 0)) == NULL && n > 0)
    e = D->write(d, *ino, f, 0, data, n);
  if (e == NULL)
    e = D->set_attr(d, *ino, &a);
  D->close(d, *ino, f);
  return e;
}

static _kernel_oserror *load(mtp_disc_t *d, uint64_t ino, uint8_t *buf, uint64_t n, uint64_t *got)
{
  void            *f = NULL;
  _kernel_oserror *e;

  if ((e = D->open(d, ino, VFS_OPEN_READ, NULL, &f)) != NULL)
    return e;
  e = D->read(d, ino, f, 0, buf, n, got);
  D->close(d, ino, f);
  return e;
}

/* --- the tests -------------------------------------------------------------------------- */

static void test_ptp_basics(void)
{
  char             s[64];
  uint8_t          b[600];
  ptp_writer_t     w = { b, 0, sizeof b, false };
  ptp_reader_t     r;

  printf("ptp: strings, times\n");
  ptp_wstr(&w, "Caf\xC3\xA9 \xF0\x9F\x93\xB7");     /* "Café" and a camera, outside the BMP */
  r = (ptp_reader_t){ b, w.n, 0, false };
  ptp_rstr(&r, s, sizeof s);
  CHECK(!r.bad && strcmp(s, "Caf\xC3\xA9 \xF0\x9F\x93\xB7") == 0);
  CHECK(b[0] == 8);                       /* C a f é space, two surrogates, the terminator */
  CHECK(ptp_time_parse("20261203T120000") == 1796299200);
  CHECK(ptp_time_parse("20261203T130000+0100") == 1796299200);
  CHECK(ptp_time_parse("20261203T120000.5Z") == 1796299200);
  CHECK(ptp_time_parse("nonsense") == -1);
  ptp_time_make(1796299200, s, sizeof s);
  CHECK(strcmp(s, "20261203T120000") == 0);
}

static void test_names(void)
{
  char     leaf[64], wire[64];
  uint32_t type;

  printf("names\n");
  CHECK(mtp_name_from_wire("IMG_0001.jpg", false, leaf, sizeof leaf, &type) &&
        strcmp(leaf, "IMG_0001/jpg") == 0 && type == 0xC85);
  CHECK(mtp_name_from_wire("Program,ff8", false, leaf, sizeof leaf, &type) &&
        strcmp(leaf, "Program") == 0 && type == 0xFF8);
  CHECK(mtp_name_from_wire("My File.txt", false, leaf, sizeof leaf, &type) &&
        strcmp(leaf, "My\xA0" "File/txt") == 0 && type == 0xFFF);
  CHECK(!mtp_name_from_wire("bad:name", false, leaf, sizeof leaf, &type));
  mtp_name_to_wire("Photo/jpg", true, 0xC85, wire, sizeof wire);
  CHECK(strcmp(wire, "Photo.jpg") == 0);
  mtp_name_to_wire("Sprites", true, 0xFF9, wire, sizeof wire);
  CHECK(strcmp(wire, "Sprites,ff9") == 0);
  mtp_disc_name("Pixel 7 Pro", leaf, 24);
  CHECK(strcmp(leaf, "Pixel_7_Pro") == 0);
  mtp_disc_name("Galaxy S23 (SM-S911B)", leaf, 24);
  CHECK(strcmp(leaf, "Galaxy_S23_(SM-S911B)") == 0);
  mtp_disc_name("...", leaf, 24);
  CHECK(strcmp(leaf, "Phone") == 0);
}

static void test_session_and_listing(void)
{
  unsigned         n = 0;
  mtp_disc_t      *d;
  char             names[16][64];
  uint64_t         dcim, cam, notes, img, prog, got = 0, fr = 0, sz = 0;
  vfs_attr_t       a;
  static uint8_t   buf[400000];
  _kernel_oserror *e;

  printf("session, storage, listing, reading\n");
  setup(populate);
  e = mtp_dev_start(&dev);
  CHECK(e == NULL);
  CHECK(phone.session);
  CHECK(strcmp(dev.base, "Pixel_7") == 0);
  CHECK(ptp_device_has(&dev.info, PTP_OC_GetPartialObject));
  /* SessionAlreadyOpen is taken as open. */
  dev.started = false;
  CHECK(mtp_dev_start(&dev) == NULL);
  CHECK(mtp_dev_scan(&dev, &n) == NULL && n == 1);
  d = disc_named("Pixel_7");
  CHECK(d != NULL);
  if (d == NULL) {
    teardown();
    return;
  }
  CHECK(D->space(d, &fr, &sz) == NULL && sz == 128ull << 30 && fr < 100ull << 30);
  n = count_dir(d, 1, names, 16);
  CHECK(n == 4);                          /* "bad:name" left out */
  CHECK(listed(names, n, "DCIM") && listed(names, n, "notes/txt") && listed(names, n, "Program"));
  CHECK(!listed(names, n, "bad:name"));
  dcim = look(d, 1, "dcim");              /* case ignored */
  CHECK(dcim != 0);
  cam = look(d, dcim, "Camera");
  CHECK(cam != 0);
  CHECK(count_dir(d, cam, names, 16) == 2);
  notes = look(d, 1, "notes/txt");
  CHECK(D->get_attr(d, notes, &a) == NULL && a.kind == VFS_FILE && a.size == 12 &&
        (a.load & 0xFFF00u) == 0xFFF00u);
  prog = look(d, 1, "Program");
  CHECK(D->get_attr(d, prog, &a) == NULL && ((a.load >> 8) & 0xFFF) == 0xFF8);
  CHECK(load(d, notes, buf, sizeof buf, &got) == NULL && got == 12 &&
        memcmp(buf, "hello phone\n", 12) == 0);
  /* A big read, by GetPartialObject in pieces; then small reads from the window. */
  img = look(d, cam, "IMG_0001/jpg");
  CHECK(D->get_attr(d, img, &a) == NULL && a.size == 300000 && ((a.load >> 8) & 0xFFF) == 0xC85);
  phone.count_partial = 0;
  CHECK(load(d, img, buf, sizeof buf, &got) == NULL && got == 300000);
  {
    bool same = true;
    for (unsigned k = 0; k < 300000 && same; k++)
      same = buf[k] == (uint8_t)(k * 7 + 3);
    CHECK(same);
  }
  {
    void   *f = NULL;
    uint8_t small[100];
    unsigned before;
    CHECK(D->open(d, img, VFS_OPEN_READ, NULL, &f) == NULL);
    CHECK(D->read(d, img, f, 1000, small, 100, &got) == NULL && got == 100 &&
          small[0] == (uint8_t)(1000 * 7 + 3));
    before = phone.count_partial;
    CHECK(D->read(d, img, f, 2000, small, 100, &got) == NULL && got == 100 &&
          small[0] == (uint8_t)(2000 * 7 + 3));
    CHECK(phone.count_partial == before);  /* from the window */
    D->close(d, img, f);
  }
  /* A data phase that fills its packets exactly: the zero-length packet. */
  {
    uint64_t img2 = look(d, cam, "IMG_0002/jpg");
    CHECK(load(d, img2, buf, sizeof buf, &got) == NULL && got == 1024 - 12);
  }
  /* Listing again within the fresh time asks for no ObjectInfo again. */
  {
    unsigned before = phone.count_getinfo;
    CHECK(count_dir(d, 1, names, 16) == 4);
    CHECK(phone.count_getinfo == before);
  }
  teardown();
}

static void test_writes(void)
{
  unsigned         n = 0;
  mtp_disc_t      *d;
  uint64_t         ino = 0, dl, got = 0, nd = 0;
  static uint8_t   big[700000], buf[700000];
  _kernel_oserror *e;
  fake_obj_t      *o;
  vfs_attr_t       a;

  printf("saving, replacing, folders, deleting, renaming\n");
  setup(populate);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL && n == 1);
  d = disc_named("Pixel_7");
  if (d == NULL) {
    teardown();
    return;
  }
  dl = look(d, 1, "Download");
  for (unsigned k = 0; k < sizeof big; k++)
    big[k] = (uint8_t)(k ^ (k >> 8));
  e = save(d, dl, "Report/txt", 0xFFF, big, 512 * 100 - 12, &ino);  /* fills its packets */
  CHECK(e == NULL);
  o = fake_find(&phone, look(d, 1, "Download") != 0 ? fake_find(&phone, 0, "Download")->handle : 0,
                "Report.txt");
  CHECK(o != NULL && o->size == 512 * 100 - 12 && memcmp(o->data, big, (size_t)o->size) == 0);
  CHECK(phone.zlps_seen >= 1);
  /* Replaced: the new object sent, the old deleted, the ino the same. */
  {
    uint64_t again = 0;
    uint32_t old = o != NULL ? o->handle : 0;
    e = save(d, dl, "Report/txt", 0xFFF, big, sizeof big, &again);
    CHECK(e == NULL && again == ino);
    o = fake_find(&phone, fake_find(&phone, 0, "Download")->handle, "Report.txt");
    CHECK(o != NULL && o->handle != old && o->size == sizeof big);
    CHECK(load(d, ino, buf, sizeof buf, &got) == NULL && got == sizeof big &&
          memcmp(buf, big, sizeof big) == 0);
  }
  /* A type the extension does not say travels as a suffix. */
  CHECK(save(d, dl, "Sprites", 0xFF9, "spr", 3, &ino) == NULL);
  CHECK(fake_find(&phone, fake_find(&phone, 0, "Download")->handle, "Sprites,ff9") != NULL);
  /* An empty file is sent empty. */
  CHECK(save(d, dl, "Empty", 0xFFD, NULL, 0, &ino) == NULL);
  o = fake_find(&phone, fake_find(&phone, 0, "Download")->handle, "Empty,ffd");
  CHECK(o != NULL && o->size == 0);
  /* Streamed: open, write in pieces, close sends it. */
  {
    vfs_attr_t na = { .kind = VFS_FILE, .access = 0x33, .load = 0xFFFFFF00u, .exec = 0 };
    void      *f = NULL;
    uint64_t   s = 0;
    CHECK(D->create(d, 1, "log/txt", &na, &s) == NULL);
    CHECK(D->open(d, s, VFS_OPEN_WRITE, NULL, &f) == NULL);
    CHECK(D->write(d, s, f, 0, "one ", 4) == NULL);
    CHECK(D->write(d, s, f, 4, "two", 3) == NULL);
    CHECK(fake_find(&phone, 0, "log.txt") == NULL);   /* nothing yet */
    D->close(d, s, f);
    o = fake_find(&phone, 0, "log.txt");
    CHECK(o != NULL && o->size == 7 && memcmp(o->data, "one two", 7) == 0);
    /* Rewriting the middle of a file on the phone: the rest read first. */
    CHECK(D->open(d, s, VFS_OPEN_READ | VFS_OPEN_WRITE, NULL, &f) == NULL);
    CHECK(D->write(d, s, f, 4, "TWO", 3) == NULL);
    D->close(d, s, f);
    o = fake_find(&phone, 0, "log.txt");
    CHECK(o != NULL && o->size == 7 && memcmp(o->data, "one TWO", 7) == 0);
  }
  /* A folder. */
  CHECK(D->create(d, 1, "Holiday", &(vfs_attr_t){ .kind = VFS_DIRECTORY }, &nd) == NULL);
  o = fake_find(&phone, 0, "Holiday");
  CHECK(o != NULL && o->dir);
  CHECK(D->get_attr(d, nd, &a) == NULL && a.kind == VFS_DIRECTORY);
  CHECK(save(d, nd, "pic/jpg", 0xC85, "jpeg", 4, &ino) == NULL);
  CHECK(o != NULL && fake_find(&phone, o->handle, "pic.jpg") != NULL);
  /* Renamed in place, then moved to another folder. */
  CHECK(D->rename(d, ino, nd, "pic/jpg", nd, "beach/jpg") == NULL);
  CHECK(o != NULL && fake_find(&phone, o->handle, "beach.jpg") != NULL);
  CHECK(D->rename(d, ino, nd, "beach/jpg", dl, "beach/jpg") == NULL);
  CHECK(fake_find(&phone, fake_find(&phone, 0, "Download")->handle, "beach.jpg") != NULL);
  CHECK(look(d, dl, "beach/jpg") == ino && look(d, nd, "beach/jpg") == 0);
  /* A type changed: the suffix renamed. */
  {
    vfs_attr_t t = { .kind = VFS_FILE, .load = 0xFFFFFD00u, .exec = 0 };
    CHECK(D->set_attr(d, ino, &t) == NULL);
    CHECK(fake_find(&phone, fake_find(&phone, 0, "Download")->handle, "beach.jpg,ffd") != NULL);
  }
  /* Deleted. */
  CHECK(D->remove(d, dl, "beach/jpg", ino) == NULL);
  CHECK(fake_find(&phone, fake_find(&phone, 0, "Download")->handle, "beach.jpg,ffd") == NULL);
  CHECK(look(d, dl, "beach/jpg") == 0);
  /* Something the phone itself did shows on the next listing. */
  fake_add(&phone, 0x00010001u, 0, "Screenshot.png", false, "png", 3);
  mtp_sleep_ms(2100);
  CHECK(look(d, 1, "Screenshot/png") != 0);
  teardown();
}

static void no_rename(fake_t *f) { populate(f); f->no_rename = true; }
static void no_partial(fake_t *f) { populate(f); f->no_partial = true; }
static void busy(fake_t *f) { populate(f); f->busy = 5; }
static void locked(fake_t *f) { populate(f); f->locked = true; }
static void refuses(fake_t *f) { populate(f); f->refuse_same_name = true; }
static void two(fake_t *f) { populate(f); f->sd_card = true; f->no_zlp = true; }

static void test_phones_as_they_are(void)
{
  unsigned       n = 0;
  mtp_disc_t    *d;
  uint64_t       ino = 0, got = 0;
  static uint8_t buf[400000];
  _kernel_oserror *e;

  printf("phones that cannot rename\n");
  setup(no_rename);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL);
  d = disc_named("Pixel_7");
  if (d != NULL) {
    ino = look(d, 1, "notes/txt");
    e = D->rename(d, ino, 1, "notes/txt", 1, "memo/txt");
    CHECK(e != NULL && e->errnum == MTP_E_NORENAME);
    CHECK(fake_find(&phone, 0, "notes.txt") != NULL);
  }
  teardown();

  printf("phones that read only whole files\n");
  setup(no_partial);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL);
  d = disc_named("Pixel_7");
  if (d != NULL) {
    uint64_t cam = look(d, look(d, 1, "DCIM"), "Camera");
    ino = look(d, cam, "IMG_0001/jpg");
    CHECK(load(d, ino, buf, sizeof buf, &got) == NULL && got == 300000 &&
          buf[299999] == (uint8_t)(299999u * 7 + 3));
    CHECK(phone.count_getobject == 1 && phone.count_partial == 0);
  }
  teardown();

  printf("a phone that forgets its session\n");
  setup(populate);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL);
  d = disc_named("Pixel_7");
  if (d != NULL) {
    phone.session = false;
    ino = look(d, 1, "notes/txt");
    CHECK(ino != 0 && phone.session);
  }
  teardown();

  printf("a busy phone\n");
  setup(busy);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL && n == 1);
  CHECK(dev.busy_retries == 5);
  teardown();

  printf("a locked phone, then unlocked\n");
  setup(locked);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL && n == 0);
  CHECK(disc_named("Pixel_7") == NULL);
  phone.locked = false;
  CHECK(mtp_dev_scan(&dev, &n) == NULL && n == 1 && disc_named("Pixel_7") != NULL);
  teardown();

  printf("a phone that will not hold two objects of one name\n");
  setup(refuses);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL);
  d = disc_named("Pixel_7");
  if (d != NULL) {
    CHECK(save(d, 1, "notes/txt", 0xFFF, "replaced", 8, &ino) == NULL);
    {
      fake_obj_t *o = fake_find(&phone, 0, "notes.txt");
      CHECK(o != NULL && o->size == 8 && memcmp(o->data, "replaced", 8) == 0);
    }
  }
  teardown();

  printf("a memory card too, and no zero-length packets\n");
  setup(two);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL && n == 2);
  CHECK(disc_named("Pixel_7") != NULL && disc_named("Pixel_7_SD") != NULL);
  d = disc_named("Pixel_7");
  if (d != NULL) {
    uint64_t cam = look(d, look(d, 1, "DCIM"), "Camera");
    ino = look(d, cam, "IMG_0002/jpg");
    CHECK(load(d, ino, buf, sizeof buf, &got) == NULL && got == 1024 - 12);
    CHECK(load(d, look(d, 1, "notes/txt"), buf, sizeof buf, &got) == NULL && got == 12);
  }
  teardown();

  printf("unplugged in the middle\n");
  setup(populate);
  CHECK(mtp_dev_start(&dev) == NULL && mtp_dev_scan(&dev, &n) == NULL);
  d = disc_named("Pixel_7");
  if (d != NULL) {
    uint64_t cam = look(d, look(d, 1, "DCIM"), "Camera");
    ino = look(d, cam, "IMG_0001/jpg");
    phone.gone_after = 2;
    e = load(d, ino, buf, sizeof buf, &got);
    CHECK(e != NULL && e->errnum == MTP_E_GONE);
    dev.gone = true;
    e = D->lookup(d, 1, "notes/txt", &ino);
    CHECK(e != NULL && e->errnum == MTP_E_GONE);
    refuse_dismount = 1;                  /* in use: tried again later */
    quiet = true;
    CHECK(!mtp_dev_stop(&dev));
    CHECK(mtp_dev_stop(&dev));
    quiet = false;
    CHECK(disc_named("Pixel_7") == NULL);
  }
  ptp_close(&dev.ptp);
  fake_free(&phone);
}

int main(void)
{
  test_ptp_basics();
  test_names();
  test_session_and_listing();
  test_writes();
  test_phones_as_they_are();
  printf("%d checks, %d failed\n", checks, failures);
  return failures != 0;
}
