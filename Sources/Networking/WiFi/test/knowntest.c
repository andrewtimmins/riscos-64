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
/* knowntest: c.known through its cases (21/11/2026): c.choices's old
 * lines and the module's new ones, names with spaces and at the 32
 * character limit, bad lines skipped, a file written and read back the
 * same, remember in place, forget, move, flags, AutoJoin's file, and the
 * permission decisions (Doc.Plans.Network 5, decision N2). */

#include <stdio.h>
#include <string.h>

#include "known.h"

#define PMK0 "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"
#define PMKF "ffeeddccbbaa99887766554433221100ffeeddccbbaa99887766554433221100"

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("FAIL: %s\n", what);
  }
}

static unsigned parse(known_list_t *l, const char *text, bool old_only)
{
  return known_parse(l, text, strlen(text), old_only);
}

static void old_format(void)
{
  known_list_t l;
  const char  *text = PMK0 " Timmins\n"
                      PMKF " BT Wi-fi with spaces\r\n"
                      PMK0 " 1000 1 Cafe\n";

  known_init(&l);
  check(parse(&l, text, true) == 3, "old: three lines read");
  check(strcmp(l.net[0].name, "Timmins") == 0, "old: first name");
  check(l.net[0].pmk[0] == 0x00 && l.net[0].pmk[31] == 0x1F, "old: PMK from hex");
  check(l.net[0].uid == 0 && l.net[0].flags == KNOWN_AUTO, "old: uid 0, flags 1");
  check(strcmp(l.net[1].name, "BT Wi-fi with spaces") == 0, "old: spaces kept, CR gone");
  check(l.net[1].pmk[0] == 0xFF, "old: upper half of PMK");
  check(strcmp(l.net[2].name, "1000 1 Cafe") == 0,
        "old only: a name that looks like a uid and flags is a name");
  check(l.autojoin, "AutoJoin on by default");
}

static void new_format(void)
{
  known_list_t l;
  const char  *text = PMK0 " 1001 1 Home 5G\n"
                      PMKF " 0 0 Neighbour\n"
                      PMK0 " Old Style\n";

  known_init(&l);
  check(parse(&l, text, false) == 3, "new: three lines read (one old among them)");
  check(strcmp(l.net[0].name, "Home 5G") == 0 && l.net[0].uid == 1001 &&
          l.net[0].flags == KNOWN_AUTO, "new: name with a space, uid, flags");
  check(l.net[1].uid == 0 && l.net[1].flags == 0, "new: flags 0 kept");
  check(strcmp(l.net[2].name, "Old Style") == 0 && l.net[2].flags == KNOWN_AUTO,
        "new: an old line in the new file read as uid 0 flags 1");
}

static void bad_lines(void)
{
  known_list_t l;
  char         long_name[160];
  const char  *text = "\n"
                      "not a line at all\n"
                      PMK0 "\n"                                   /* no name */
                      PMK0 " \n"                                  /* empty name */
                      "0g0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f Bad hex\n"
                      PMK0 "X Missing space\n"
                      PMK0 " 1001 1 \n"                           /* new, but no name: old name "1001 1 " */
                      PMK0 " Good\n"
                      PMKF " Good\n"                              /* the same name again */
                      PMK0 " Control\x01char\n";

  known_init(&l);
  check(parse(&l, text, false) == 2, "bad: only the good lines read");
  check(strcmp(l.net[0].name, "1001 1 ") == 0,
        "bad: uid and flags with no name after are an old line's name");
  check(strcmp(l.net[1].name, "Good") == 0 && l.net[1].pmk[0] == 0x00,
        "bad: the first of two same-named lines kept");

  known_init(&l);
  snprintf(long_name, sizeof long_name, "%s 5 1 %s\n", PMK0,
           "abcdefghijklmnopqrstuvwxyz0123456");                  /* 33 characters */
  check(parse(&l, long_name, false) == 0, "bad: a 33 character name skipped");
  snprintf(long_name, sizeof long_name, "%s 5 1 %s", PMK0,
           "abcdefghijklmnopqrstuvwxyz012345");                   /* 32, no newline */
  check(parse(&l, long_name, false) == 1 && strlen(l.net[0].name) == 32,
        "edge: a 32 character name, last line with no newline");

  known_init(&l);
  check(parse(&l, PMK0 " 99999999999 1 Big uid\n", false) == 1 &&
          strcmp(l.net[0].name, "99999999999 1 Big uid") == 0,
        "bad: a uid past 32 bits is not a uid (read as an old name)");
}

static void round_trip(void)
{
  known_list_t l, back;
  char         text[4096];
  uint8_t      pmk[32];
  size_t       n;

  known_init(&l);
  for (unsigned i = 0; i < 32; i++)
    pmk[i] = (uint8_t)(i * 7);
  check(known_remember(&l, "Home 5G", pmk, 1001, KNOWN_AUTO) == 0, "remember: first");
  check(known_remember(&l, "  leading spaces", pmk, 0, 0) == 1, "remember: leading spaces");
  check(known_remember(&l, "trailing ", pmk, 7, 3) == 2, "remember: flags masked");
  check(l.net[2].flags == KNOWN_AUTO, "remember: only bit 0 kept");
  n = known_text(&l, text, sizeof text);
  check(n > 0, "text: written");
  check(strncmp(text, "00070e15", 8) == 0, "text: PMK in lower-case hex");
  check(strstr(text, " 1001 1 Home 5G\n") != NULL, "text: uid decimal, flags hex, name");
  known_init(&back);
  check(known_parse(&back, text, n, false) == 3, "text: read back");
  check(memcmp(&back.net, &l.net, sizeof l.net) == 0, "text: read back the same");
  check(known_text(&l, text, 100) == 0, "text: 0 if it does not fit");

  known_init(&l);
  n = known_text(&l, text, sizeof text);
  check(n == 0 && text[0] == 0, "text: an empty list is an empty file");
}

static void changes(void)
{
  known_list_t l;
  uint8_t      a[32], b[32];

  memset(a, 0xAA, sizeof a);
  memset(b, 0xBB, sizeof b);
  known_init(&l);
  known_remember(&l, "A", a, 1, 1);
  known_remember(&l, "B", a, 2, 1);
  known_remember(&l, "C", a, 3, 1);
  check(known_remember(&l, "B", b, 9, 0) == 1, "remember again: same place");
  check(l.count == 3 && l.net[1].uid == 9 && l.net[1].pmk[0] == 0xBB && l.net[1].flags == 0,
        "remember again: PMK, uid and flags replaced");
  check(known_remember(&l, "", a, 0, 0) == -2, "remember: empty name refused");
  check(known_remember(&l, "abcdefghijklmnopqrstuvwxyz0123456", a, 0, 0) == -2,
        "remember: 33 characters refused");
  check(known_remember(&l, "tab\there", a, 0, 0) == -2, "remember: control character refused");

  check(known_move(&l, "C", 0) && strcmp(l.net[0].name, "C") == 0 &&
          strcmp(l.net[1].name, "A") == 0 && strcmp(l.net[2].name, "B") == 0,
        "move: last to first");
  check(known_move(&l, "C", 99) && strcmp(l.net[2].name, "C") == 0 &&
          strcmp(l.net[0].name, "A") == 0, "move: past the end is the end");
  check(known_move(&l, "A", 1) && strcmp(l.net[1].name, "A") == 0 &&
          strcmp(l.net[0].name, "B") == 0, "move: down one");
  check(!known_move(&l, "Z", 0), "move: unknown");

  check(known_set_flags(&l, "A", 0) && l.net[known_find(&l, "A")].flags == 0, "flags: cleared");
  check(known_set_flags(&l, "A", 0xFF) && l.net[known_find(&l, "A")].flags == KNOWN_AUTO,
        "flags: masked");
  check(!known_set_flags(&l, "Z", 1), "flags: unknown");

  check(known_forget(&l, "A") && l.count == 2 && known_find(&l, "A") < 0, "forget: gone");
  check(strcmp(l.net[0].name, "B") == 0 && strcmp(l.net[1].name, "C") == 0,
        "forget: the rest in order");
  check(l.net[2].name[0] == 0 && l.net[2].pmk[0] == 0, "forget: no PMK left behind");
  check(!known_forget(&l, "A"), "forget: unknown");

  known_init(&l);
  for (unsigned i = 0; i < KNOWN_MAX; i++) {
    char name[8];
    snprintf(name, sizeof name, "N%u", i);
    known_remember(&l, name, a, 0, 1);
  }
  check(known_remember(&l, "one more", a, 0, 1) == -1, "remember: full");
  check(known_remember(&l, "N5", b, 0, 1) == 5, "remember: full, but replacing is allowed");
}

static void settings(void)
{
  known_list_t l;
  char         text[32];

  known_init(&l);
  known_parse_settings(&l, "AutoJoin 0\n", 11);
  check(!l.autojoin, "settings: AutoJoin 0");
  known_parse_settings(&l, "# comment\nAutoJoin 1", 20);
  check(l.autojoin, "settings: AutoJoin 1 after another line, no newline");
  known_parse_settings(&l, "AutoJoin x\n", 11);
  check(l.autojoin, "settings: nonsense leaves it");
  l.autojoin = false;
  check(known_settings_text(&l, text, sizeof text) == 11 && strcmp(text, "AutoJoin 0\n") == 0,
        "settings: written");
}

static void permissions(void)
{
  known_net_t mine;
  uint32_t    ids[6 + 32];

  memset(&mine, 0, sizeof mine);
  mine.uid = 1001;
  check(known_permitted(KNOWN_OP_REMEMBER, NULL, 1002, false), "remember: anyone");
  check(known_permitted(KNOWN_OP_FORGET, &mine, 1001, false), "forget: the adder");
  check(!known_permitted(KNOWN_OP_FORGET, &mine, 1002, false), "forget: not another person");
  check(known_permitted(KNOWN_OP_FORGET, &mine, 1002, true), "forget: an administrator");
  check(known_permitted(KNOWN_OP_FLAGS, &mine, 1001, false), "flags: the adder");
  check(!known_permitted(KNOWN_OP_FLAGS, &mine, 1002, false), "flags: not another person");
  check(known_permitted(KNOWN_OP_FLAGS, &mine, 1002, true), "flags: an administrator");
  check(!known_permitted(KNOWN_OP_MOVE, &mine, 1001, false), "move: not even the adder");
  check(known_permitted(KNOWN_OP_MOVE, NULL, 1001, true), "move: an administrator");
  check(!known_permitted(KNOWN_OP_AUTOJOIN, NULL, 1001, false), "AutoJoin: not a person");
  check(known_permitted(KNOWN_OP_AUTOJOIN, NULL, 1001, true), "AutoJoin: an administrator");
  check(!known_permitted(KNOWN_OP_OFF, NULL, 1001, false), "off: not a person");
  check(known_permitted(KNOWN_OP_OFF, NULL, 1001, true), "off: an administrator");
  mine.uid = 0;
  check(!known_permitted(KNOWN_OP_FORGET, &mine, 1001, false),
        "forget: a migrated network (uid 0) only by an administrator");

  /* OS_Process 20's block (Kernel c.cred read_ids): ruid euid suid rgid
   * egid sgid, then the groups from word 6; their number is R0's. */
  memset(ids, 0, sizeof ids);
  check(known_is_admin(ids, 0, 38), "admin: root");
  ids[0] = ids[1] = ids[2] = 1001;
  ids[3] = ids[4] = ids[5] = 100;
  check(!known_is_admin(ids, 0, 38), "admin: a person in no groups");
  ids[4] = KNOWN_GID_WHEEL;
  check(known_is_admin(ids, 0, 38), "admin: effective group wheel");
  ids[4] = 100;
  ids[6] = 20;
  ids[7] = KNOWN_GID_WHEEL;
  check(known_is_admin(ids, 2, 38), "admin: wheel among the groups");
  check(!known_is_admin(ids, 1, 38), "admin: wheel past ngroups does not count");
  ids[6] = KNOWN_GID_WHEEL;
  check(!known_is_admin(ids, 0, 38), "admin: ngroups 0, groups[0] ignored");
  check(known_is_admin(ids, 1, 38), "admin: wheel as the first group (word 6)");
  check(!known_is_admin(ids, 1, 6), "admin: a short block is not read past");
  ids[6] = 20;
  ids[3] = KNOWN_GID_WHEEL;                 /* real group, not effective */
  ids[7] = 30;
  check(!known_is_admin(ids, 2, 38), "admin: the real group does not count");
}

/* Enterprise networks: the settings kept beside the list, in their own
 * file, through a round trip; flags changes keep KNOWN_EAP; a PSK
 * remembered over one clears its settings. */
static void enterprise(void)
{
  static known_list_t l, back;
  static char         text[8192], eap[8192];
  static const uint8_t pmk[32] = { 1 };
  bool                small;
  size_t              n, e;

  known_init(&l);
  check(known_remember(&l, "Home", pmk, 1000, KNOWN_AUTO) == 0, "eap: a PSK network first");
  check(known_remember_eap(&l, "eduroam", "Method PEAP\nIdentity alice@uni.ac.uk\nNTHash "
                           "8846f7eaee8fb117ad06bdd830b7586c\n", 1001, KNOWN_AUTO) == 1 &&
        l.net[1].flags == (KNOWN_AUTO | KNOWN_EAP), "eap: an Enterprise network, flags 3");
  check(known_set_flags(&l, "eduroam", 0) && l.net[1].flags == KNOWN_EAP,
        "eap: auto-join off keeps KNOWN_EAP");
  n = known_text(&l, text, sizeof text);
  e = known_eap_text(&l, eap, sizeof eap, &small);
  check(n != 0 && e != 0 && !small && strstr(eap, "Network eduroam\nMethod PEAP\n") == eap &&
        strstr(eap, "End\n") != NULL && strstr(eap, "Home") == NULL,
        "eap: the Enterprise file has the one block");
  known_init(&back);
  check(known_parse(&back, text, n, false) == 2 && known_parse_eap(&back, eap, e) == 1,
        "eap: both files read back");
  check(strcmp(back.net[1].eap, l.net[1].eap) == 0 && back.net[1].flags == KNOWN_EAP &&
        back.net[0].eap[0] == 0, "eap: the settings come back as they were");
  check(known_eap_text(&l, eap, 20, &small) == 0 && small, "eap: too small a buffer says so");
  check(known_remember(&l, "eduroam", pmk, 1001, KNOWN_AUTO) == 1 && l.net[1].eap[0] == 0 &&
        l.net[1].flags == KNOWN_AUTO, "eap: a PSK remembered over it clears the settings");
  {
    char big[KNOWN_EAP_MAX + 10];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = 0;
    check(known_remember_eap(&l, "Big", big, 0, 0) == -3, "eap: settings too long refused");
  }
  /* A block for a network that is not KNOWN_EAP is skipped. */
  known_init(&back);
  (void)known_parse(&back, text, n, false);
  back.net[1].flags = 0;
  check(known_parse_eap(&back, "Network eduroam\nMethod TLS\nEnd\n", 32) == 0 &&
        back.net[1].eap[0] == 0, "eap: a block for a PSK network is skipped");
}

int main(void)
{
  old_format();
  new_format();
  bad_lines();
  round_trip();
  changes();
  settings();
  permissions();
  enterprise();
  printf("knowntest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
