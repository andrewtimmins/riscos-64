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

/* test/report.c: App c.report and c.md5 on this computer, with the words
 * from App Resources.Messages itself: a program fault, a module fault, a
 * translated program's own report, a stall and the last boot's stop, each
 * checked for what a report must say and must not (the home directory,
 * the user name, a log line with a password), and MD5 against RFC 1321's
 * test suite.  Prints the program fault's report with -v. */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "md5.h"
#include "report.h"

static char     messages[16384];
static unsigned failures;

static void check(bool ok, const char *what)
{
  printf("%s: %s\n", ok ? "right" : "WRONG", what);
  if (!ok)
    failures++;
}

static const char *msg(const char *token, const char *a0, const char *a1, char *buf, size_t size)
{
  char        key[64];
  const char *p;
  size_t      o = 0;

  snprintf(key, sizeof key, "\n%s:", token);
  p = strstr(messages, key);
  if (p == NULL) {
    snprintf(buf, size, "%s", token);
    return buf;
  }
  for (p += strlen(key); *p != '\n' && *p != '\0' && o + 1 < size; p++) {
    if (p[0] == '%' && (p[1] == '0' || p[1] == '1')) {
      const char *a = p[1] == '0' ? a0 : a1;
      for (; a != NULL && *a != '\0' && o + 1 < size; a++)
        buf[o++] = *a;
      p++;
      continue;
    }
    buf[o++] = *p;
  }
  buf[o] = '\0';
  return buf;
}

static const char *LOG =
  "[  41.000] Kernel: processes: 41, TestProg: crashed: signal 11 (SIGSEGV), a fault the program does not handle, thread 57 (TestProg)\n"
  "[  41.001] Kernel: processes: 41, TestProg: PC &0000000000081A2C (TestProg+&1A2C)\n"
  "[  41.002] Kernel: wifi: joining \"Home\" with password hunter2\n"
  "[  41.003] Kernel: files: HostFS::HardDisc4.$.Home.andy.Choices opened by andy\n";

int main(int argc, char *argv[])
{
  FILE             *f = fopen(argc > 1 && strcmp(argv[1], "-v") != 0 ? argv[1] : "App/Resources/Messages", "r");
  size_t            n;
  crashlog_record_t r;
  report_facts_t    facts;
  static char       out[65536];
  char              line[256];
  bool              verbose = argc > 1 && strcmp(argv[argc - 1], "-v") == 0;

  if (f == NULL) {
    printf("no Messages\n");
    return 1;
  }
  messages[0] = '\n';
  n = fread(messages + 1, 1, sizeof messages - 2, f);
  messages[n + 1] = '\0';
  fclose(f);

  memset(&r, 0, sizeof r);
  r.size = sizeof r;
  r.version = 1;
  r.kind = CRASHLOG_PROGRAM_FAULT;
  r.seq = 3;
  r.monotonic_ns = 41000000000ull;
  r.task = 41;
  r.thread = 57;
  r.signal = 11;
  r.esr = 0x96000045u;
  r.far = 0;
  r.pc = 0x81A2C;
  r.lr = 0x81B00;
  r.x[0] = 0x1234;
  snprintf(r.task_name, sizeof r.task_name, "TestProg");
  snprintf(r.thread_name, sizeof r.thread_name, "TestProg");
  snprintf(r.module, sizeof r.module, "TestProg");
  r.pc_offset = 0x1A2C;
  snprintf(r.lr_module, sizeof r.lr_module, "TestProg");
  r.lr_offset = 0x1B00;
  snprintf(r.exe, sizeof r.exe, "HostFS::HardDisc4.$.Home.andy.Apps.TestProg");
  snprintf(r.why, sizeof r.why, "a fault the program does not handle");
  r.frames = 2;
  r.frame[0].address = 0x81A2C;
  r.frame[0].offset = 0x1A2C;
  snprintf(r.frame[0].object, sizeof r.frame[0].object, "TestProg");
  r.frame[1].address = 0x100061F44;
  r.frame[1].offset = 0x61F44;
  snprintf(r.frame[1].object, sizeof r.frame[1].object, "ld-musl-aarch64.so.1");

  memset(&facts, 0, sizeof facts);
  facts.rec = &r;
  facts.machine = "Raspberry Pi 3 Model B (BCM2837, 1024 MB)";
  facts.os = "RISC OS 8.00 (17 Nov 2026)";
  facts.kernel = "!Boot.Loader.kernel8/img MD5 0123456789abcdef0123456789abcdef";
  facts.version = "1.00";
  facts.log = LOG;
  facts.tasks = "Filer\nTask Manager\n";
  facts.modules = "UtilityModule   8.00 (17 Nov 2026)\nTestLegacy      0.01 (26 Sep 2026)\n";
  facts.home = "HostFS::HardDisc4.$.Home.andy";
  facts.user = "andy";
  facts.when = "18/12/2026 09:41:12 UTC";
  report_write(&facts, msg, out, sizeof out);
  if (verbose)
    fputs(out, stdout);
  check(strstr(out, "TestProg stopped: a fault it did not handle (SIGSEGV)") != NULL,
        "a program fault says what stopped and how");
  check(strstr(out, "nothing is mapped at that address (a write)") != NULL,
        "the abort's fault status and direction are in words");
  check(strstr(out, "TestProg+&1A2C") != NULL && strstr(out, "ld-musl-aarch64.so.1+&61F44") != NULL,
        "the PC and the backtrace are object+offset");
  check(strstr(out, "X0  &0000000000001234") != NULL, "the registers are there");
  check(strstr(out, "andy") == NULL && strstr(out, "<home>.Apps.TestProg") != NULL,
        "the home directory and user name are written <home> and <user>");
  check(strstr(out, "hunter2") == NULL && strstr(out, "were left out: 1.") != NULL,
        "a log line with a password is left out, and counted");
  check(strstr(out, "processes: 41, TestProg: crashed") != NULL, "the log's lines about it are there");
  check(strstr(out, "nothing has been sent") != NULL || strstr(out, "Nothing has been sent") != NULL,
        "it says nothing has been sent");
  check(strstr(out, "TestLegacy      0.01") != NULL && strstr(out, "Task Manager") != NULL,
        "the modules and tasks are listed");
  check(strstr(out, "MD5 0123456789abcdef") != NULL, "the kernel file's MD5 is there");
  {
    char name[64], how[200];

    report_row(out, msg, name, sizeof name, how, sizeof how);
    check(strcmp(name, "TestProg") == 0 && strcmp(how, "A fault it did not handle (SIGSEGV)") == 0,
          "a program fault's row in the list: the program and how, in short");
  }

  /* A module fault. */
  memset(&r, 0, sizeof r);
  r.kind = CRASHLOG_MODULE_FAULT;
  r.esr = 0x96000046u;
  r.far = 8;
  r.pc = 0xFFFFFF8001234568ull;
  snprintf(r.module, sizeof r.module, "TestLegacy");
  r.pc_offset = 0x568;
  snprintf(r.why, sizeof r.why, "a fault in its code");
  facts.version = "0.01 (26 Sep 2026)";
  report_write(&facts, msg, out, sizeof out);
  check(strstr(out, "The module TestLegacy had a fault, and was stopped and started again") != NULL,
        "a module fault says which module, and that it was started again");
  check(strstr(out, "TestLegacy+&568") != NULL && strstr(out, "&0000000000000008") != NULL,
        "the module's offset and the address");
  check(strstr(out, "Backtrace") == NULL, "no backtrace is claimed for a module");
  {
    char name[64], how[200];

    report_row(out, msg, name, sizeof name, how, sizeof how);
    check(strcmp(name, "TestLegacy") == 0 && strcmp(how, "Had a fault, and was stopped and started again") == 0,
          "a module fault's row: the module and what happened to it");
  }
  report_summary(&r, msg, line, sizeof line);
  check(strcmp(line, "The module TestLegacy had a fault, and was stopped and started again") == 0,
        "the summary line");

  /* A translated program's own report. */
  memset(&r, 0, sizeof r);
  r.kind = CRASHLOG_PROGRAM_SAID;
  r.flags = CRASHLOG_ARM32;
  r.task = 50;
  snprintf(r.task_name, sizeof r.task_name, "SciCalc");
  snprintf(r.why, sizeof r.why, "Internal error: abort on data transfer at &00009004");
  r.x[15] = 0x9004;
  r.pc = 0x9004;
  report_write(&facts, msg, out, sizeof out);
  check(strstr(out, "SciCalc had a fault: Internal error: abort on data transfer at &00009004") != NULL,
        "a translated program's report says what the translator said");
  check(strstr(out, "R15 &00009004") != NULL, "with its 32-bit registers");

  snprintf(r.task_name, sizeof r.task_name, "Translator Resources:$.Resource");
  report_name(&r, line, sizeof line);
  check(strcmp(line, "Resource") == 0, "a translated program is named by its file's leaf");
  snprintf(r.task_name, sizeof r.task_name, "!RunImage");
  snprintf(r.exe, sizeof r.exe, "/FatFS/RISCOS/Apps/!Edit/!RunImage");
  report_name(&r, line, sizeof line);
  check(strcmp(line, "Edit") == 0, "an application's !RunImage is named by its application");

  /* A stall, and the last boot. */
  memset(&r, 0, sizeof r);
  r.kind = CRASHLOG_STALL;
  snprintf(r.why, sizeof r.why, "Wimp: a thread has waited 30 s for the Wimp's lock");
  report_summary(&r, msg, line, sizeof line);
  check(strstr(line, "stopped responding: Wimp: a thread has waited") != NULL, "a stall's summary");
  facts.rec = NULL;
  facts.lastboot = "The report of the stop, and what led to it:\n\nwatchdog: no progress: a module says its work has stopped: Wimp\n";
  report_write(&facts, msg, out, sizeof out);
  check(strstr(out, "The computer restarted after a problem") != NULL &&
        strstr(out, "watchdog: no progress") != NULL, "the last boot's stop is reported with its text");
  {
    char name[64], how[200];

    report_row(out, msg, name, sizeof name, how, sizeof how);
    check(name[0] == '\0' && strcmp(how, "The computer restarted after a problem") == 0,
          "the last start's row names no program and says what happened");
  }

  /* A GitHub issue from the program fault's report (written again). */
  {
    static char rep[65536], title[256], body[16384], url[65536];
    char        note[300];
    bool        cut;
    size_t      n;

    memset(&r, 0, sizeof r);
    r.kind = CRASHLOG_PROGRAM_FAULT;
    r.task = 41;
    r.signal = 11;
    r.esr = 0x96000045u;
    r.pc = 0x81A2C;
    snprintf(r.task_name, sizeof r.task_name, "TestProg");
    snprintf(r.module, sizeof r.module, "TestProg");
    snprintf(r.exe, sizeof r.exe, "HostFS::HardDisc4.$.Home.andy.Apps.TestProg");
    r.frames = 12;
    for (unsigned i = 0; i < 12; i++) {
      r.frame[i].address = 0x8000 + i;
      snprintf(r.frame[i].object, sizeof r.frame[i].object, "TestProg");
    }
    facts.rec = &r;
    facts.lastboot = NULL;
    facts.home = "HostFS::HardDisc4.$.Home.andy";
    facts.user = "andy";
    facts.kernel = "!Boot.Loader.kernel8/img  MD5 0123456789abcdef0123456789abcdef";
    report_write(&facts, msg, rep, sizeof rep);
    report_issue(rep, msg, title, sizeof title, body, sizeof body);
    check(strcmp(title, "Crash: TestProg stopped: a fault it did not handle (SIGSEGV) "
                        "(Raspberry Pi 3 Model B, kernel 01234567)") == 0, "the issue's title");
    check(strstr(body, "#7 ") != NULL && strstr(body, "#8 ") == NULL, "the backtrace's top eight frames");
    check(strstr(body, "Modules list MD5:** ") != NULL, "the modules list's MD5");
    check(strstr(body, "andy") == NULL && strstr(body, "hunter2") == NULL, "the body is redacted as the report is");
    n = report_issue_url("andrewtimmins/riscos-64", title, body, "", 6144, url, sizeof url, &cut);
    check(!cut && n == strlen(url) && n <= 6144, "the summary fits in 6 KB");
    check(strstr(url, "https://github.com/andrewtimmins/riscos-64/issues/new?title=Crash%3A%20TestProg%20stopped%3A") == url,
          "the address and the title, percent-encoded");
    check(strstr(url, "&labels=crash") != NULL && strstr(url, "&body=") != NULL && strchr(url, ' ') == NULL &&
          strchr(url, '\n') == NULL && strstr(url, "%0A") != NULL, "body encoded, newlines as %0A, label crash");
    /* The full report does not fit: cut at a line, with the note. */
    snprintf(note, sizeof note, "\n\nFull report attached: drag the file onto this issue.");
    n = report_issue_url("o/r", title, rep, note, 3000, url, sizeof url, &cut);
    check(cut && n <= 3000 && n > 2500 && n == strlen(url) && strstr(url, "Full%20report%20attached") != NULL,
          "a body over the cap is cut at a line to fit and says the full report is attached");
    n = report_issue_url("o/r", title, rep, note, 200, url, sizeof url, &cut);
    check(cut && strstr(url, "&labels=crash") != NULL, "a tiny cap still gives a whole address");
    {
      char enc[256];
      bool c2;
      report_issue_url("o/r", "a b&c=d/é", "", "", 100000, enc, sizeof enc, &c2);
      check(strstr(enc, "title=a%20b%26c%3Dd%2F%C3%A9&body=") != NULL, "reserved and UTF-8 bytes are encoded");
    }
  }

  /* MD5, RFC 1321 A.5. */
  {
    static const char *const in[] = { "", "a", "abc", "message digest", "abcdefghijklmnopqrstuvwxyz",
      "12345678901234567890123456789012345678901234567890123456789012345678901234567890" };
    static const char *const want[] = { "d41d8cd98f00b204e9800998ecf8427e", "0cc175b9c0f1b6a831c399e269772661",
      "900150983cd24fb0d6963f7d28e17f72", "f96b697d7cb7938d525a2f31aaf161d0",
      "c3fcd3d76192e4007dfb496cca67e13b", "57edf4a22be3c955ac49da2e2107b67a" };
    bool ok = true;
    for (unsigned i = 0; i < 6; i++) {
      md5_t m;
      char  hex[33];
      md5_start(&m);
      for (const char *p = in[i]; *p != '\0'; p++)
        md5_add(&m, p, 1);              /* a byte at a time, as a file read in pieces */
      md5_end(&m, hex);
      ok = ok && strcmp(hex, want[i]) == 0;
    }
    check(ok, "MD5 gives RFC 1321's test suite");
  }
  printf("report: %u wrong\n", failures);
  return failures != 0;
}
