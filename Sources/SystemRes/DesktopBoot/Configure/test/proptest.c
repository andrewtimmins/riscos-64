/* proptest.c: the Properties window's plain C (c.proplayout) on the host: what each filing
 * system can keep, several objects merged with "various", the mode a click means, the
 * names and the times.  gmake proptest. */
#include <stdio.h>
#include <string.h>
#include "proppage.h"

/* c.uikit stubs: the layout is drawn on the board. */
int uk_y, uk_x0, uk_x1;
const char *uk_msg(const char *t) { return t; }
void uk_begin(int w, int t) { (void)w; (void)t; }
int uk_row(int h) { (void)h; return 0; }
void uk_label(int a, int b, int t, int h, const char *s) { (void)a; (void)b; (void)t; (void)h; (void)s; }
void uk_wrap(int a, int b, const char *s, bool n) { (void)a; (void)b; (void)s; (void)n; }
void uk_note(int a, int b, int t, int h, const char *s) { (void)a; (void)b; (void)t; (void)h; (void)s; }
void uk_rlabel(int a, int b, int t, const char *s) { (void)a; (void)b; (void)t; (void)s; }
void uk_value(int a, int b, int t, const char *s, int r, int i) { (void)a; (void)b; (void)t; (void)s; (void)r; (void)i; }
void uk_field(int a, int b, int t, const char *s, unsigned r, bool sh, int ro, int i) { (void)a; (void)b; (void)t; (void)s; (void)r; (void)sh; (void)ro; (void)i; }
void uk_button(int a, int b, int t, const char *s, bool sh, int r, int i) { (void)a; (void)b; (void)t; (void)s; (void)sh; (void)r; (void)i; }
void uk_option(int a, int b, int t, const char *s, bool on, bool sh, int r, int i) { (void)a; (void)b; (void)t; (void)s; (void)on; (void)sh; (void)r; (void)i; }
void uk_radio(int a, int b, int t, const char *s, bool on, bool sh, int r, int i) { (void)a; (void)b; (void)t; (void)s; (void)on; (void)sh; (void)r; (void)i; }
void uk_popup(int a, int t, bool sh, int r, int i) { (void)a; (void)t; (void)sh; (void)r; (void)i; }
void uk_group(int a, int b, int t, int c, const char *s) { (void)a; (void)b; (void)t; (void)c; (void)s; }
void uk_heading(const char *s) { (void)s; }
void uk_list(const uk_list_t *l) { (void)l; }
void uk_toolbar(int w, const char *const *t, const int *wd, int n, int c, const char *r) { (void)w; (void)t; (void)wd; (void)n; (void)c; (void)r; }
int uk_foot(const char *n, bool m) { (void)n; (void)m; return 0; }
int uk_dialogue_foot(const char *o, bool m, int a, int b) { (void)o; (void)m; (void)a; (void)b; return 0; }
void ui_icon(ui_kind_t k, int a, int b, int c, int d, const char *t, unsigned f, unsigned g, bool on, bool sh, unsigned r,
             const char *e, int ro, int i) { (void)k; (void)a; (void)b; (void)c; (void)d; (void)t; (void)f; (void)g; (void)on; (void)sh; (void)r; (void)e; (void)ro; (void)i; }

static int failures;
#define CHECK(c, what) do { if (c) printf("ok: %s\n", what); else { printf("FAILED: %s\n", what); failures++; } } while (0)

static pr_obj_t mk(const char *fs, uint32_t kind, uint32_t mode, uint32_t access, uint32_t have, uint32_t uid)
{
  pr_obj_t o;

  memset(&o, 0, sizeof o);
  snprintf(o.fs, sizeof o.fs, "%s", fs);
  o.kind = kind;
  o.mode = mode;
  o.access = access;
  o.have = have;
  o.uid = uid;
  o.gid = 100;
  o.load = 0xFFFFFD00u;
  return o;
}

int main(void)
{
  pr_obj_t    g = mk("ADFS", PR_FILE, 0644, 0x13, PR_HAVE_MODE | PR_HAVE_OWNER | PR_HAVE_LINKS | PR_HAVE_TIMES, 1000);
  pr_obj_t    fat = mk("FatFS", PR_FILE, 0644, 0x13, 0, 1000);
  pr_obj_t    ext = mk("ExtFS", PR_FILE, 0644, 0x13, PR_HAVE_MODE | PR_HAVE_OWNER, 1000);
  pr_obj_t    rom = mk("ResourceFS", PR_DIR, 0555, 0x11, 0, 0);
  pr_obj_t    nosuid = mk("ADFS", PR_FILE, 0644, 0x13, PR_HAVE_MODE | PR_HAVE_OWNER | PR_NOSUID, 1000);
  pr_caps_t   c;
  pr_set_t    s;
  pr_change_t ch;
  uint32_t    mode, mask;
  char        t[80];
  pr_obj_t    two[2];

  c = pr_caps(&g);
  CHECK(c.exact_mode && c.owners && c.special && c.locked_live && !c.group_follows_others && !c.read_only, "ADFS G: everything kept, exact and independent");
  c = pr_caps(&fat);
  CHECK(!c.exact_mode && !c.owners && !c.special && c.group_follows_others && c.run_follows_type && c.locked_live && c.note != NULL, "FAT: derived, no owners, no special bits, one setting for group and others, Run follows type");
  c = pr_caps(&ext);
  CHECK(c.exact_mode && c.owners && c.locked_derived && !c.locked_live, "ExtFS: exact, Locked follows the write bits");
  c = pr_caps(&rom);
  CHECK(c.read_only, "ResourceFS is read only");
  c = pr_caps(&nosuid);
  CHECK(c.special && c.special_nosuid, "a nosuid mount: shown, not honoured");

  /* merging */
  two[0] = g;
  two[1] = g;
  two[1].mode = 0600;
  two[1].uid = 1001;
  two[1].access = 0x0B;
  pr_merge(two, 2, &s);
  CHECK(s.bit[0] == 1 && s.bit[1] == 1 && s.bit[3] == PR_VARIOUS && s.bit[6] == PR_VARIOUS && s.bit[2] == 0, "several objects: equal bits kept, differing ones various");
  CHECK(s.uid == -2 && s.gid == 100, "owner various, group the same");
  CHECK(s.locked == PR_VARIOUS, "Locked various");
  two[1] = fat;
  pr_merge(two, 2, &s);
  CHECK(!s.caps.exact_mode && s.caps.group_follows_others && !s.caps.special, "a set with a FAT object has the weakest capabilities");

  /* clicks */
  pr_merge(&g, 1, &s);
  pr_change_none(&ch);
  CHECK(!pr_changed(&ch), "no change at first");
  pr_toggle(&ch, &s, 4);                 /* group write on */
  pr_mode_change(&ch, &s.caps, &mode, &mask);
  CHECK(mask == 0020 && mode == 0020 && pr_changed(&ch), "a click on Group Write sets that bit alone on a disc that keeps modes");
  pr_toggle(&ch, &s, 4);
  pr_mode_change(&ch, &s.caps, &mode, &mask);
  CHECK(mode == 0 && mask == 0020, "and again clears it");
  pr_merge(&fat, 1, &s);
  pr_change_none(&ch);
  pr_toggle(&ch, &s, 7);                 /* others write */
  pr_mode_change(&ch, &s.caps, &mode, &mask);
  CHECK(mask == 0022 && mode == 0022, "on FAT, Others Write moves Group Write with it (one public write bit)");
  pr_change_none(&ch);
  pr_toggle(&ch, &s, 2);                 /* owner run */
  pr_mode_change(&ch, &s.caps, &mode, &mask);
  CHECK(mask == 0, "on FAT, Run is never changed (it follows the file type)");
  pr_merge(two, 2, &s);
  two[1] = g;
  pr_merge(two, 2, &s);
  pr_change_none(&ch);
  s.bit[3] = PR_VARIOUS;
  pr_toggle(&ch, &s, 3);
  CHECK(ch.bit[3] == 1, "a click on a various bit sets it for all");

  CHECK(pr_reset_mode(&g) == 0644, "reset: a file 0644");
  g.load = 0xFFFE1F00u;
  CHECK(pr_reset_mode(&g) == 0755, "reset: a program 0755");
  rom.kind = PR_DIR;
  CHECK(pr_reset_mode(&rom) == 0755, "reset: a folder 0755");

  /* names, times, text */
  {
    char p[200];

    CHECK(pr_posix_name("ADFS::HardDisc4.$.Home.Photos", p, sizeof p) && strcmp(p, "/ADFS/HardDisc4/Home/Photos") == 0, "RISC OS name to POSIX");
    CHECK(pr_posix_name("FatFS::SD.$.a/b.c", p, sizeof p) && strcmp(p, "/FatFS/SD/a.b/c") == 0, "/ and . swap inside a leaf");
    CHECK(pr_posix_name("ADFS::HardDisc4.$", p, sizeof p) && strcmp(p, "/ADFS/HardDisc4") == 0, "a disc's root");
  }
  pr_mode_text(06755, t, sizeof t);
  CHECK(strcmp(t, "6755  rwsr-sr-x") == 0, "mode as text with set-ID letters");
  pr_mode_text(01777, t, sizeof t);
  CHECK(strcmp(t, "1777  rwxrwxrwt") == 0, "sticky");
  pr_time_text(1765324800, t, sizeof t);       /* 2025-12-10 00:00:00 UTC */
  CHECK(strcmp(t, "10/12/2025 00:00") == 0, "time as DD/MM/YYYY hh:mm");
  pr_time_text(0, t, sizeof t);
  CHECK(t[0] == 0, "no time is empty");
  pr_size_text(2048, t, sizeof t);
  CHECK(strncmp(t, "2.0 KB", 6) == 0, "size text");
  printf("%d failed\n", failures);
  return failures != 0;
}
