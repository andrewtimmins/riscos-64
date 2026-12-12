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

/* rdpusers: drives the Users module's remote sign-in (Doc.Plans.RDPServer
 * phase R3) as RDPServer will, before RDPServer exists: an NTLMv2 answer
 * made as a client makes one (KernelLib c.ntlm), Users_CheckNTLM with bit
 * 1, a test seat (Users_RemoteSettings 8), Users_AttachSession and
 * DetachSession.  Every result is written to the file named last, for rd
 * get.  Build (from this directory, the tree built):
 *
 *   aarch64-elf-gcc -B../../Sources/Lib/CLib/work/sdk/ -specs=riscos64.specs -O1 \
 *     -idirafter ../../Sources/Lib/KernelLib/work/inc -o rdpusers rdpusers.c \
 *     ../../Sources/Lib/KernelLib/c/ntlm -x none
 *
 * Run with *WimpTask <path>.rdpusers <arguments> <file> (as root, from rd):
 *   -create <name> <password> <0|1> an account (1: an administrator)
 *   -smb <name> <password>          allow Windows sign-in with the password
 *   -pending <name>                 allow it, the hash made at the next password typed
 *   -auth <name> <password>         Users_Authenticate (types the password once)
 *   -group <name> <0|1>             leave or join "remote"
 *   -settings <flags> <minutes>     Users_RemoteSettings 1
 *   -status                         Users_RemoteSettings 0, then ReadConsole and the sessions
 *   -clear                          Users_RemoteSettings 2
 *   -seat <width> <height>          a test seat: "seat N token T"
 *   -endseat <seat> <token>
 *   -check <name> <password> <address>          the NLA check: "proof P" or the error
 *   -signin <name> <password> <address> <seat> <token>   the check, then AttachSession
 *   -detach <seat> <token> <0|1>                DetachSession (1: sign out)
 *   -switch <name> <password>       Users_SwitchSession (the screen)
 *   -end <session>                  Users_LogOff 8 (signed out from outside)
 *   -chmod <path> <octal mode>      chmod, for an /etc copied to a RAM disc whose
 *                                   shadow must be private before passwords
 *                                   can be set (the R5 test, Doc.Plans.RDPServer 17) */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "kernel.h"
#include "swis.h"
#include "ntlm.h"

#define Users_Authenticate   0x81E00
#define Users_Modify         0x81E07
#define Users_Enumerate      0x81E08
#define Users_ReadConsole    0x81E09
#define Users_CheckNTLM      0x81E13
#define Users_SwitchSession  0x81E15
#define Users_AttachSession  0x81E17
#define Users_DetachSession  0x81E18
#define Users_RemoteSettings 0x81E19

static FILE    *out;
static uint64_t seed;

static uint64_t stir(void)
{
  seed ^= seed << 13;
  seed ^= seed >> 7;
  seed ^= seed << 17;
  return seed;
}

static int said(_kernel_oserror *e, const char *what)
{
  if (e != NULL)
    fprintf(out, "%s: error &%X %s\n", what, (unsigned)e->errnum, e->errmess);
  else
    fprintf(out, "%s: ok\n", what);
  return e != NULL;
}

static int check(const char *name, const char *password, const char *address, uint64_t *proof)
{
  static const uint8_t challenge[8] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88 };
  uint8_t          blob[36], resp[16 + 36], h[16], key[16], key2[16];
  long             uid = 0, admin = 0, token = 0;
  char             who[33];
  _kernel_oserror *e;

  memset(blob, 0, sizeof blob);
  blob[0] = blob[1] = 1;
  for (int i = 0; i < 8; i++)
    blob[16 + i] = (uint8_t)(stir() & 0xFF);
  (void)ntlm_nt_hash(password, h);
  ntlm_v2_respond(h, name, "RDPCLIENT", challenge, blob, sizeof blob, resp, key);
  /* R8: bit 0 the caller waits after a failure (it does not here: the
   * test is not a server), bit 1 a sign-in from another computer. */
  e = _swix(Users_CheckNTLM, _INR(0, 9) | _OUT(0) | _OUT(2) | _OUT(3), name, "RDPCLIENT",
            challenge, resp, (long)sizeof resp, key2, address, 0L, 3L, who, &uid, &admin, &token);
  if (e == NULL)
    fprintf(out, "check %s from %s: ok uid %ld admin %ld account %s proof %016llx key %s\n", name,
            address, uid, admin, who, (unsigned long long)token,
            memcmp(key, key2, 16) == 0 ? "matches" : "DIFFERS");
  else
    fprintf(out, "check %s from %s: error &%X %s\n", name, address, (unsigned)e->errnum,
            e->errmess);
  *proof = e == NULL ? (uint64_t)token : 0;
  return e != NULL;
}

static void sessions(void)
{
  long next = 1L << 30;

  for (;;) {
    uint8_t  s[116];
    uint32_t id, uid, flags, tasks, seat, state, since;

    memset(s, 0, sizeof s);
    if (_swix(Users_Enumerate, _INR(0, 2) | _OUT(0), next, s, (long)sizeof s, &next) != NULL ||
        next == -1)
      break;
    memcpy(&id, s, 4);
    memcpy(&uid, s + 4, 4);
    memcpy(&flags, s + 8, 4);
    memcpy(&tasks, s + 52, 4);
    memcpy(&seat, s + 56, 4);
    memcpy(&state, s + 60, 4);
    memcpy(&since, s + 64, 4);
    fprintf(out, "session %u uid %u flags &%X name %s tasks %u seat %u state %u from '%s'\n", id,
            uid, flags, (const char *)s + 12, tasks, seat, state, (const char *)s + 68);
  }
}

int main(int argc, char *argv[])
{
  int rc = 0;

  if (argc < 3 || (out = fopen(argv[argc - 1], "w")) == NULL)
    return 1;
  {
    long cs = 0;
    (void)_swix(OS_ReadMonotonicTime, _OUT(0), &cs);
    seed = 0x9E3779B97F4A7C15ull ^ (uint64_t)cs;
  }
  if (strcmp(argv[1], "-chmod") == 0 && argc == 5) {
    rc = chmod(argv[2], (mode_t)strtoul(argv[3], NULL, 8)) != 0;
    fprintf(out, "chmod %s %s: %s\n", argv[2], argv[3], rc ? "failed" : "ok");
  } else if (strcmp(argv[1], "-create") == 0 && argc == 6)
    rc = said(_swix(0x81E05 /* Users_Create */, _INR(0, 3), argv[2], argv[2], atol(argv[4]),
                    argv[3]), "create");
  else if (strcmp(argv[1], "-smb") == 0 && argc == 5)
    rc = said(_swix(Users_Modify, _INR(0, 3), argv[2], 7L, 1L, argv[3]), "smb");
  else if (strcmp(argv[1], "-pending") == 0 && argc == 4)
    rc = said(_swix(Users_Modify, _INR(0, 3), argv[2], 7L, 2L, 0L), "pending");
  else if (strcmp(argv[1], "-auth") == 0 && argc == 5)
    rc = said(_swix(Users_Authenticate, _INR(0, 1), argv[2], argv[3]), "auth");
  else if (strcmp(argv[1], "-group") == 0 && argc == 5)
    rc = said(_swix(Users_Modify, _INR(0, 3), argv[2], 6L, "remote", atol(argv[3])), "group");
  else if (strcmp(argv[1], "-settings") == 0 && argc == 5)
    rc = said(_swix(Users_RemoteSettings, _INR(0, 2), 1L, atol(argv[2]), atol(argv[3])),
              "settings");
  else if (strcmp(argv[1], "-clear") == 0)
    rc = said(_swix(Users_RemoteSettings, _IN(0), 2L), "clear");
  else if (strcmp(argv[1], "-status") == 0) {
    long r[7] = { 0 }, flags = 0;
    char name[40] = "";

    rc = said(_swix(Users_RemoteSettings, _IN(0) | _OUTR(1, 6), 0L, &r[1], &r[2], &r[3], &r[4],
                    &r[5], &r[6]), "status");
    fprintf(out, "flags %ld minutes %ld blocked %ld paused %ld blocks %ld pauses %ld\n", r[1],
            r[2], r[3], r[4], r[5], r[6]);
    (void)_swix(Users_ReadConsole, _INR(1, 2) | _OUT(3), name, (long)sizeof name, &flags);
    fprintf(out, "console %s flags &%lX\n", name, flags);
    sessions();
    for (long n = 0;;) {
      uint8_t  a[12 + 33 + 64];
      uint32_t uid, fl;

      memset(a, 0, sizeof a);
      if (_swix(Users_Enumerate, _INR(0, 2) | _OUT(0), n, a, (long)sizeof a, &n) != NULL || n < 0)
        break;
      memcpy(&uid, a, 4);
      memcpy(&fl, a + 8, 4);
      fprintf(out, "account %s uid %u flags &%X\n", (const char *)a + 12, uid, fl);
    }
  } else if (strcmp(argv[1], "-seat") == 0 && argc == 5) {
    long seat = 0, token = 0;

    rc = said(_swix(Users_RemoteSettings, _INR(0, 2) | _OUTR(1, 2), 8L, atol(argv[2]),
                    atol(argv[3]), &seat, &token), "seat");
    fprintf(out, "seat %ld token %lu\n", seat, (unsigned long)token);
  } else if (strcmp(argv[1], "-endseat") == 0 && argc == 5)
    rc = said(_swix(Users_RemoteSettings, _INR(0, 2), 9L, atol(argv[2]),
                    (long)strtoul(argv[3], NULL, 10)), "endseat");
  else if (strcmp(argv[1], "-check") == 0 && argc == 6) {
    uint64_t proof;

    rc = check(argv[2], argv[3], argv[4], &proof);
  } else if (strcmp(argv[1], "-signin") == 0 && argc == 8) {
    uint64_t proof = 0;
    long     id = 0, why = 0, was = 0, lock = 0;
    _kernel_oserror *e;

    if ((rc = check(argv[2], argv[3], argv[4], &proof)) == 0) {
      e = _swix(Users_AttachSession, _INR(0, 5) | _OUTR(0, 3), 0L, atol(argv[5]), (long)proof,
                argv[4], "rdpusers", (long)strtoul(argv[6], NULL, 10), &id, &why, &was, &lock);
      rc = said(e, "attach");
      if (e == NULL)
        fprintf(out, "attached: session %ld why %ld was seat %ld lock %ld\n", id, why, was,
                lock);
      /* The proof once more: refused (one use). */
      e = _swix(Users_AttachSession, _INR(0, 5), 0L, atol(argv[5]), (long)proof, argv[4], 0L,
                (long)strtoul(argv[6], NULL, 10));
      fprintf(out, "the same proof again: %s\n", e != NULL ? e->errmess : "TAKEN (wrong)");
    }
  } else if (strcmp(argv[1], "-detach") == 0 && argc == 6) {
    long id = 0;

    rc = said(_swix(Users_DetachSession, _INR(0, 2) | _OUT(0), atol(argv[4]), atol(argv[2]),
                    (long)strtoul(argv[3], NULL, 10), &id), "detach");
    fprintf(out, "detached session %ld\n", id);
  } else if (strcmp(argv[1], "-end") == 0 && argc == 4)
    rc = said(_swix(0x81E02 /* Users_LogOff */, _INR(0, 1), 8L, atol(argv[2])), "end");
  else if (strcmp(argv[1], "-switch") == 0 && argc == 5)
    rc = said(_swix(Users_SwitchSession, _INR(0, 2), 0L, argv[2],
                    strcmp(argv[3], "-") == 0 ? 0L : (long)argv[3]), "switch");
  else {
    fprintf(out, "rdpusers: arguments?\n");
    rc = 1;
  }
  fclose(out);
  return rc;
}
