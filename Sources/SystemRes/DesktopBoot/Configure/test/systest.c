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
/* systest.c: the System page's merge (c.sysmerge) checked on this computer.  The merge is run over two
 * trees made here (work/merge/new and work/merge/old: "Name,xxx" a file
 * of type xxx, "Name,corpse" an untyped &DEADDEAD file, a date stamp
 * from the file's modification time) and its dry run compared with what
 * 5.30's System Merge would do. */

#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <utime.h>

#include "sysmerge.h"
#include "sysupdate.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char *root[2] = { "work/merge/new", "work/merge/old" };

/* A RISC OS path below the top ("500.Modules.CLib") as this computer's:
 * the directory's real entry, whatever its suffix. */
static bool host_path(int side, const char *path, char *out, size_t size, char *suffix, size_t ssize)
{
  char        dir[600], part[SM_LEAF];
  const char *p = path;

  snprintf(dir, sizeof dir, "%s", root[side]);
  if (suffix != NULL)
    suffix[0] = 0;
  while (*p != 0) {
    size_t         n = strcspn(p, ".");
    DIR           *d;
    struct dirent *de;
    bool           found = false;

    snprintf(part, sizeof part, "%.*s", (int)n, p);
    if ((d = opendir(dir)) == NULL)
      return false;
    while ((de = readdir(d)) != NULL) {
      size_t l = strcspn(de->d_name, ",");

      if (l == strlen(part) && strncasecmp(de->d_name, part, l) == 0) {
        size_t k = strlen(dir);

        snprintf(dir + k, sizeof dir - k, "/%s", de->d_name);
        if (suffix != NULL)
          snprintf(suffix, ssize, "%s", de->d_name[l] == ',' ? de->d_name + l + 1 : "");
        found = true;
        break;
      }
    }
    closedir(d);
    if (!found)
      return false;
    p += n;
    if (*p == '.')
      p++;
  }
  snprintf(out, size, "%s", dir);
  return true;
}

static void entry_of(const char *host, const char *leaf, const char *suffix, sm_entry_t *e)
{
  struct stat st;
  uint64_t    cs;

  memset(e, 0, sizeof *e);
  snprintf(e->leaf, sizeof e->leaf, "%.*s", (int)strcspn(leaf, ","), leaf);
  if (stat(host, &st) != 0)
    return;
  e->filetype = -1;
  if (S_ISDIR(st.st_mode)) {
    e->type = e->leaf[0] == '!' ? 3 : 2;
    return;
  }
  e->type = 1;
  e->length = (uint64_t)st.st_size;
  cs = ((uint64_t)st.st_mtime + 2208988800u) * 100u;
  if (strcmp(suffix, "corpse") == 0) {
    e->load = e->exec = 0xDEADDEADu;
  } else if (suffix[0] != 0) {
    e->filetype = (int)strtol(suffix, NULL, 16);
    e->load = 0xFFF00000u | (uint32_t)e->filetype << 8 | (uint32_t)(cs >> 32);
    e->exec = (uint32_t)cs;
  }
}

static int h_list(void *ctx, int side, const char *dir, sm_entry_t *out, int max)
{
  char           host[600];
  DIR           *d;
  struct dirent *de;
  int            n = 0;

  (void)ctx;
  if (!host_path(side, dir, host, sizeof host, NULL, 0) || (d = opendir(host)) == NULL)
    return 0;
  while ((de = readdir(d)) != NULL) {
    char full[900], suffix[16];
    const char *c;

    if (de->d_name[0] == '.')
      continue;
    c = strchr(de->d_name, ',');
    snprintf(suffix, sizeof suffix, "%s", c != NULL ? c + 1 : "");
    snprintf(full, sizeof full, "%s/%s", host, de->d_name);
    if (n < max)
      entry_of(full, de->d_name, suffix, &out[n]);
    n++;
  }
  closedir(d);
  /* In name order, as the test's expectations are written. */
  for (int i = 1; i < n && i < max; i++)
    for (int j = i; j > 0 && strcasecmp(out[j - 1].leaf, out[j].leaf) > 0; j--) {
      sm_entry_t t = out[j];

      out[j] = out[j - 1];
      out[j - 1] = t;
    }
  return n;
}

static bool h_info(void *ctx, int side, const char *path, sm_entry_t *out)
{
  char        host[600], suffix[16];
  const char *leaf = strrchr(path, '.');

  (void)ctx;
  memset(out, 0, sizeof *out);
  if (!host_path(side, path, host, sizeof host, suffix, sizeof suffix))
    return false;
  entry_of(host, leaf != NULL ? leaf + 1 : path, suffix, out);
  return true;
}

static uint8_t *h_load(void *ctx, int side, const char *path, size_t most, size_t *n)
{
  char     host[600];
  FILE    *f;
  uint8_t *b;

  (void)ctx;
  if (!host_path(side, path, host, sizeof host, NULL, 0) || (f = fopen(host, "rb")) == NULL)
    return NULL;
  b = malloc(most);
  *n = b != NULL ? fread(b, 1, most, f) : 0;
  fclose(f);
  return b;
}

/* --- the trees ----------------------------------------------------------------- */

static void put(const char *name, const void *data, size_t n, time_t when)
{
  FILE          *f = fopen(name, "wb");
  struct utimbuf t = { when, when };

  if (f == NULL) {
    printf("FAIL cannot write %s\n", name);
    failed++;
    return;
  }
  fwrite(data, 1, n, f);
  fclose(f);
  utime(name, &t);
}

/* A module's header and help string: "Title<tab>v (date)". */
static void module(const char *name, const char *title, const char *version, time_t when)
{
  uint8_t b[256];
  int     len;

  memset(b, 0, sizeof b);
  b[0x14] = 0x40;
  len = snprintf((char *)b + 0x40, sizeof b - 0x40, "%s\t\t%s (18 Dec 2026)", title, version);
  put(name, b, 0x40 + (size_t)len + 1, when);
}

static void trees(void)
{
  time_t now = time(NULL), old = now - 86400;

  if (system("rm -rf work/merge && mkdir -p work/merge/new/500/Modules work/merge/new/310/Modules "
               "work/merge/new/Backup work/merge/new/Empty work/merge/new/360/Modules "
               "work/merge/old/500/Modules work/merge/old/310/Modules work/merge/old/360/Modules") != 0)
    failed++;
  /* Modules: newer, same, older, new. */
  module("work/merge/new/500/Modules/CLib,ffa", "SharedCLibrary", "6.20", now);
  module("work/merge/old/500/Modules/CLib,ffa", "SharedCLibrary", "6.09", old);
  module("work/merge/new/500/Modules/Installer,ffa", "Installer", "0.61", now);
  module("work/merge/old/500/Modules/Installer,ffa", "Installer", "0.61", old);
  module("work/merge/new/310/Modules/ZLib,ffa", "ZLib", "0.09", now);
  module("work/merge/old/310/Modules/ZLib,ffa", "ZLib", "0.12", old);
  module("work/merge/new/360/Modules/NewMod,ffa", "NewMod", "1.5", now);
  /* A data file, newer and older. */
  put("work/merge/new/360/Modules/Data,ffd", "new", 3, now);
  put("work/merge/old/360/Modules/Data,ffd", "old", 3, old);
  put("work/merge/new/360/Modules/Older,ffd", "x", 1, old);
  put("work/merge/old/360/Modules/Older,ffd", "y", 1, now);
  /* A corpse with something to remove, and one without. */
  put("work/merge/new/310/Modules/Gone,corpse", "", 0, now);
  module("work/merge/old/310/Modules/Gone,ffa", "Gone", "1.00", old);
  put("work/merge/new/310/Modules/NeverWas,corpse", "", 0, now);
  /* Obey: sections merged; one without sections is updated by date. */
  {
    static const char nb[] = "|Start Acorn Tools\nSet A 2\n|End\n|Start Me Extra\nSet B 1\n|End\n";
    static const char ob[] = "| !Boot\n|Start Acorn Tools\nSet A 1\n|End\n|Start Other Thing\nSet C 1\n|End\n";

    put("work/merge/new/!Boot,feb", nb, sizeof nb - 1, now);
    put("work/merge/old/!Boot,feb", ob, sizeof ob - 1, old);
    put("work/merge/new/!Run,feb", "Run new\n", 8, now);
    put("work/merge/old/!Run,feb", "Run old\n", 8, old);
  }
  /* The Installer's own, never merged. */
  put("work/merge/new/Backup/Junk,fff", "j", 1, now);
}

static const sm_item_t *find(const sm_item_t *it, int n, const char *path)
{
  for (int i = 0; i < n; i++)
    if (strcasecmp(it[i].path, path) == 0)
      return &it[i];
  return NULL;
}

static void merge_checks(void)
{
  sm_fs_t          fs = { h_list, h_info, h_load, NULL };
  static sm_item_t it[64];
  const sm_item_t *x;
  int              n;

  trees();
  n = sm_plan(&fs, it, 64);
  for (int i = 0; i < n && i < 64; i++)
    printf("systest: plan: %-8s %-28s %d %d\n", sm_op_token(it[i].op), it[i].path, it[i].old_version,
           it[i].new_version);
  CHECK(n == 7);
  CHECK((x = find(it, n, "500.Modules.CLib")) != NULL && x->op == SM_UPDATE && x->old_version == 609 &&
        x->new_version == 620);
  CHECK(find(it, n, "500.Modules.Installer") == NULL);            /* the same version */
  CHECK(find(it, n, "310.Modules.ZLib") == NULL);                 /* older */
  CHECK((x = find(it, n, "360.Modules.NewMod")) != NULL && x->op == SM_ADD && x->new_version == 150);
  CHECK((x = find(it, n, "360.Modules.Data")) != NULL && x->op == SM_UPDATE);
  CHECK(find(it, n, "360.Modules.Older") == NULL);
  CHECK((x = find(it, n, "310.Modules.Gone")) != NULL && x->op == SM_REMOVE);
  CHECK(find(it, n, "310.Modules.NeverWas") == NULL);
  CHECK((x = find(it, n, "!Boot")) != NULL && x->op == SM_MERGE);
  CHECK((x = find(it, n, "!Run")) != NULL && x->op == SM_UPDATE);
  CHECK((x = find(it, n, "Empty")) != NULL && x->op == SM_CDIR);
  CHECK(find(it, n, "Backup.Junk") == NULL);
  /* The order is the scan's: top level first by name, a directory's
   * contents where it comes. */
  CHECK(strcmp(it[0].path, "!Boot") == 0 && strcmp(it[1].path, "!Run") == 0);

  /* The Obey merge itself. */
  {
    static const char ob[] = "| !Boot\n|Start Acorn Tools\nSet A 1\n|End\n|Start Other Thing\nSet C 1\n|End\n";
    static const char nb[] = "|Start Acorn Tools\nSet A 2\n|End\n|Start Me Extra\nSet B 1\n|End\n";
    static const char want[] = "| !Boot\n|Start Acorn Tools\nSet A 2\n|End\n|Start Other Thing\nSet C 1\n|End\n"
                               "|Start Me Extra\nSet B 1\n|End\n";
    char  *out = NULL;
    size_t on = 0;

    CHECK(sm_merge_obey(ob, sizeof ob - 1, nb, sizeof nb - 1, &out, &on));
    CHECK(out != NULL && on == sizeof want - 1 && memcmp(out, want, on) == 0);
    free(out);
    CHECK(!sm_merge_obey(ob, sizeof ob - 1, "Run x\n", 6, &out, &on));
  }
  /* Versions: "1.5" is 1.50, a missing help string none. */
  {
    uint8_t b[64] = { 0 };

    CHECK(sm_module_version(b, sizeof b) == -1);
    b[0x14] = 0x20;
    memcpy(b + 0x20, "X\t2.3 (x)", 10);
    CHECK(sm_module_version(b, sizeof b) == 230);
  }
}


/* --- update packages (c.sysupdate) ------------------------------------------------ */

static char *slurp(const char *name, size_t *n)
{
  FILE *f = fopen(name, "rb");
  char *b;
  long  l;

  if (f == NULL)
    return NULL;
  fseek(f, 0, SEEK_END);
  l = ftell(f);
  fseek(f, 0, SEEK_SET);
  b = malloc((size_t)l + 1);
  *n = fread(b, 1, (size_t)l, f);
  b[*n] = 0;
  fclose(f);
  return b;
}

static int created;

static FILE *u_create(void *ctx, const char *name, char *why, size_t why_size)
{
  char path[400];

  (void)ctx;
  (void)why;
  (void)why_size;
  snprintf(path, sizeof path, "work/upd/out/%s", name);
  for (char *c = strchr(path + 13, '/'); c != NULL; c = strchr(c + 1, '/')) {
    *c = 0;
    mkdir(path, 0755);
    *c = '/';
  }
  created++;
  return fopen(path, "wb");
}

static void u_done(void *ctx, const char *name, FILE *f, bool ok)
{
  (void)ctx;
  (void)name;
  (void)ok;
  fclose(f);
}

static bool unpack(const char *pkg, const su_keys_t *k, su_manifest_t *m, char *why, size_t size)
{
  su_out_t out = { u_create, u_done, NULL, NULL };
  FILE    *f = fopen(pkg, "rb");
  bool     ok;

  if (f == NULL) {
    snprintf(why, size, "no %s", pkg);
    return false;
  }
  ok = su_unpack(f, k, &out, m, why, size);
  fclose(f);
  return ok;
}

static int sh(const char *cmd)
{
  int r = system(cmd);

  if (r != 0)
    printf("systest: \"%s\" gave %d\n", cmd, r);
  return r;
}

static void update_checks(void)
{
  su_keys_t     k;
  su_manifest_t m;
  char          why[300], *pem, *text;
  size_t        n;
  uint8_t       sha[32];

  /* A test key, a kernel carrying a build id, a small set, a package. */
  CHECK(sh("rm -rf work/upd && mkdir -p work/upd/set/tree/!Boot/Resources/!System/500/Modules work/upd/out && "
           "openssl genpkey -algorithm ed25519 -out work/upd/test.key 2>/dev/null && "
           "openssl pkey -in work/upd/test.key -pubout -out work/upd/test.pub && "
           "openssl genpkey -algorithm ed25519 -out work/upd/other.key 2>/dev/null && "
           "printf 'HAL....SysBuild:0123456789ab-20261218120000\\000kernel' > work/upd/kernel.img && "
           "printf 'module' > 'work/upd/set/tree/!Boot/Resources/!System/500/Modules/CLib,ffa' && "
           "printf '!Boot/Resources/!System\\n' > work/upd/set/units") == 0);
  CHECK(sh("python3 -I ../../../../../Tools/card/mkupdate make BCM2837 work/upd/good.tar --key work/upd/test.key "
           "--set work/upd/set --kernel work/upd/kernel.img > /dev/null") == 0);
  CHECK(sh("python3 -I ../../../../../Tools/card/mkupdate verify work/upd/good.tar --keys work/upd > /dev/null") == 0);
  memset(&k, 0, sizeof k);
  pem = slurp("work/upd/test.pub", &n);
  CHECK(pem != NULL && su_keys_add_pem(&k, pem) == 1);
  free(pem);

  /* The good package: unpacked, every file checked. */
  created = 0;
  CHECK(unpack("work/upd/good.tar", &k, &m, why, sizeof why));
  CHECK(strcmp(m.board, "BCM2837") == 0 && strcmp(m.build, "0123456789ab-20261218120000") == 0 &&
        strcmp(m.loader, "KERNEL8/IMG") == 0 && m.nfiles == 1 && m.nunits == 1 && created == 2);
  CHECK(strcmp(m.units[0], "!Boot/Resources/!System") == 0);
  su_manifest_free(&m);

  /* No trusted key, another key's signature, a damaged file, a file the
   * manifest does not name: each refused before it is used. */
  {
    su_keys_t none;

    memset(&none, 0, sizeof none);
    CHECK(!unpack("work/upd/good.tar", &none, &m, why, sizeof why) && strstr(why, "no key") != NULL);
  }
  CHECK(sh("python3 -I ../../../../../Tools/card/mkupdate make BCM2837 work/upd/other.tar --key work/upd/other.key "
           "--set work/upd/set --kernel work/upd/kernel.img > /dev/null") == 0);
  created = 0;
  CHECK(!unpack("work/upd/other.tar", &k, &m, why, sizeof why) && strstr(why, "signature") != NULL && created == 0);
  printf("systest: wrong key: %s\n", why);
  /* A byte of the module changed in the archive (its header's checksum
   * is the file's, so only the SHA-256 can tell). */
  CHECK(sh("python3 -I -c \"import sys;b=bytearray(open('work/upd/good.tar','rb').read());"
           "i=b.rfind(b'module');b[i]=ord('M');open('work/upd/badsha.tar','wb').write(b)\"") == 0);
  CHECK(!unpack("work/upd/badsha.tar", &k, &m, why, sizeof why) && strstr(why, "SHA-256") != NULL);
  printf("systest: damaged file: %s\n", why);
  CHECK(sh("cp work/upd/good.tar work/upd/extra.tar && python3 -I -c \"import tarfile,io;"
           "t=tarfile.open('work/upd/extra.tar','a',format=tarfile.USTAR_FORMAT);i=tarfile.TarInfo('set/Evil');"
           "i.size=4;t.addfile(i,io.BytesIO(b'evil'));t.close()\"") == 0);
  CHECK(!unpack("work/upd/extra.tar", &k, &m, why, sizeof why) && strstr(why, "does not name") != NULL);
  printf("systest: extra file: %s\n", why);
  /* A changed signature byte. */
  CHECK(sh("python3 -I -c \"b=bytearray(open('work/upd/good.tar','rb').read());i=b.index(b'manifest.sig')+512;"
           "b[i]^=1;open('work/upd/badsig.tar','wb').write(b)\"") == 0);
  CHECK(!unpack("work/upd/badsig.tar", &k, &m, why, sizeof why) && strstr(why, "signature") != NULL);

  /* The release index and GitHub's reply. */
  CHECK(sh("python3 -I ../../../../../Tools/card/publish-update work/upd/rel --key work/upd/test.key --boards BCM2837 "
           "--package BCM2837=work/upd/good.tar > /dev/null") == 0);
  text = slurp("work/upd/rel/riscos64-release.json", &n);
  {
    su_release_t r;
    size_t       sn = 0;
    char        *sig = slurp("work/upd/rel/riscos64-release.sig", &sn);

    CHECK(text != NULL && sig != NULL && sn == 64 && su_verify(&k, (uint8_t *)sig, text, n));
    CHECK(su_release_parse(text, n, "BCM2837", &r, why, sizeof why));
    CHECK(strcmp(r.build, "0123456789ab-20261218120000") == 0 &&
          strcmp(r.asset, "riscos64-update-BCM2837-0123456789ab-20261218120000.tar") == 0);
    CHECK(!su_release_parse(text, n, "RK3399", &r, why, sizeof why) && strstr(why, "nothing for") != NULL);
    free(sig);
  }
  free(text);
  {
    static const char gh[] = "{\"tag_name\":\"v8.00-1\",\"assets\":[{\"name\":\"riscos64-release.json\","
                             "\"browser_download_url\":\"https://example/r.json\"},{\"name\":\"riscos64-release.sig\","
                             "\"browser_download_url\":\"https://example/r.sig\"},{\"name\":\"x.tar\","
                             "\"browser_download_url\":\"https://example/x.tar\"}]}";
    char j[200], s[200], tag[40], u[200];

    CHECK(su_github_assets(gh, sizeof gh - 1, false, j, s, sizeof j, tag, sizeof tag));
    CHECK(strcmp(j, "https://example/r.json") == 0 && strcmp(s, "https://example/r.sig") == 0 &&
          strcmp(tag, "v8.00-1") == 0);
    CHECK(su_github_asset(gh, sizeof gh - 1, "x.tar", false, u, sizeof u) && strcmp(u, "https://example/x.tar") == 0);
    CHECK(!su_github_asset(gh, sizeof gh - 1, "x.tar", true, u, sizeof u));     /* no API url given */
    CHECK(!su_github_assets("{\"assets\":[]}", 13, false, j, s, sizeof j, tag, sizeof tag));
  }
  {
    /* /releases: newest first, the card image's pre-release (no index)
     * and a draft passed over, the release after them meant; its assets'
     * API urls for a private repository. */
#define A(rel, id, name) "{\"id\":" #id ",\"name\":\"" name "\",\"url\":\"https://api/assets/" #id "\"," \
                         "\"browser_download_url\":\"https://dl/" rel "/" name "\"}"
    static const char list[] =
        "[{\"tag_name\":\"preview-18122026\",\"draft\":false,\"prerelease\":true,\"assets\":["
        A("card", 1, "riscos64-card.img.xz") "]},"
        "{\"tag_name\":\"draft\",\"draft\":true,\"assets\":[" A("draft", 2, "riscos64-release.json") ","
        A("draft", 3, "riscos64-release.sig") "]},"
        "{\"tag_name\":\"only-json\",\"draft\":false,\"assets\":[" A("half", 4, "riscos64-release.json") "]},"
        "{\"tag_name\":\"v8.00-2\",\"draft\":false,\"prerelease\":true,\"assets\":[" A("good", 5, "riscos64-release.json")
        "," A("good", 6, "riscos64-release.sig") "," A("good", 7, "x.tar") "]},"
        "{\"tag_name\":\"v8.00-1\",\"draft\":false,\"assets\":[" A("old", 8, "riscos64-release.json") ","
        A("old", 9, "riscos64-release.sig") "," A("old", 10, "x.tar") "]}]";
    static const char none[] = "[{\"tag_name\":\"preview-18122026\",\"draft\":false,\"prerelease\":true,\"assets\":["
                               A("card", 1, "riscos64-card.img.xz") "]}]";
#undef A
    char j[200], s[200], tag[40], u[200];

    CHECK(su_github_assets(list, sizeof list - 1, false, j, s, sizeof j, tag, sizeof tag));
    CHECK(strcmp(j, "https://dl/good/riscos64-release.json") == 0 && strcmp(s, "https://dl/good/riscos64-release.sig") == 0 &&
          strcmp(tag, "v8.00-2") == 0);
    CHECK(su_github_assets(list, sizeof list - 1, true, j, s, sizeof j, tag, sizeof tag));
    CHECK(strcmp(j, "https://api/assets/5") == 0 && strcmp(s, "https://api/assets/6") == 0);
    CHECK(su_github_asset(list, sizeof list - 1, "x.tar", false, u, sizeof u) && strcmp(u, "https://dl/good/x.tar") == 0);
    CHECK(su_github_asset(list, sizeof list - 1, "x.tar", true, u, sizeof u) && strcmp(u, "https://api/assets/7") == 0);
    CHECK(!su_github_asset(list, sizeof list - 1, "riscos64-card.img.xz", false, u, sizeof u));
    CHECK(!su_github_assets(none, sizeof none - 1, false, j, s, sizeof j, tag, sizeof tag) && j[0] == 0);
    CHECK(!su_github_assets("[]", 2, false, j, s, sizeof j, tag, sizeof tag));
    CHECK(!su_github_assets("{\"message\":\"Not Found\"}", 23, false, j, s, sizeof j, tag, sizeof tag));
  }
  {
    /* The token file's line; why a request was refused. */
    char t[SU_TOKEN];

    snprintf(t, sizeof t, "  ghp_Abc123_xyz-9.Q \r\nsecond line\n");
    CHECK(su_token_clean(t) && strcmp(t, "ghp_Abc123_xyz-9.Q") == 0);
    snprintf(t, sizeof t, "github_pat_11AAAA");
    CHECK(su_token_clean(t) && strcmp(t, "github_pat_11AAAA") == 0);
    snprintf(t, sizeof t, "abc def");
    CHECK(!su_token_clean(t) && t[0] == 0);
    snprintf(t, sizeof t, "abc:Host: evil");
    CHECK(!su_token_clean(t) && t[0] == 0);
    snprintf(t, sizeof t, " \n");
    CHECK(!su_token_clean(t));
    CHECK(strcmp(su_api_failure(404, false), "NoRepo") == 0 && strcmp(su_api_failure(404, true), "NoRepoToken") == 0);
    CHECK(strcmp(su_api_failure(401, true), "BadToken") == 0 && su_api_failure(500, false) == NULL);
  }
  /* Builds, boards, hashes. */
  CHECK(su_build_newer("abc-20261218120000", "abd-dirty-20261201000000"));
  CHECK(!su_build_newer("abc-20261218120000", "abc-20261218120000"));
  CHECK(!su_build_newer("abc-20261101120000", "abd-20261201000000"));
  CHECK(su_build_newer("abc-20261218120000", "unknown"));
  CHECK(strcmp(su_board_of_soc("BCM2837B0"), "BCM2837") == 0 && strcmp(su_board_of_soc("RK3399"), "RK3399") == 0 &&
        su_board_of_soc("Other")[0] == 0);
  su_sha256("abc", 3, sha);
  {
    char hex[65];

    su_hex(sha, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
  }
}

int main(void)
{
  merge_checks();
  update_checks();
  printf("systest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
