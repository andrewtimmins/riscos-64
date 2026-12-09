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

/* oslibtest: the OSLib-style headers (Include.OSLib) used as an OSLib
 * program uses them, on the machine: files, handles, OS_Byte, variables,
 * modules, the territory, and an error through the plain and the x form.
 * It saves a line for each check to <Scratch$Dir>.log with osfile_save,
 * the last being
 * "oslibtest: N failures".
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "oslib/os.h"
#include "oslib/osbyte.h"
#include "oslib/osfile.h"
#include "oslib/osfind.h"
#include "oslib/osgbpb.h"
#include "oslib/osargs.h"
#include "oslib/osmodule.h"
#include "oslib/territory.h"
#include "oslib/osfscontrol.h"

/* The log is kept in memory and saved at the end with osfile_save, so the
 * program needs no C library files: only the OSLib functions it tests. */
static char  log_text[8192];
static int   log_length;
static int   failures;
static char  log_name[300];
static char  data_name[300];

/* OS_File does not expand <Variable>: the name is made from the variable's
 * value, read with xos_read_var_val. */
static void make_name(char *out, size_t size, const char *leaf)
{
  char value[200];
  int  used = 0, context = 0;
  os_var_type vt;

  if (xos_read_var_val("Scratch$Dir", value, sizeof value - 1, 0, os_VARTYPE_STRING, &used,
                       &context, &vt) != NULL || used <= 0)
    used = 0;
  while (used > 0 && value[used - 1] <= ' ')       /* a trailing space is the variable's, not ours */
    used--;
  value[used] = '\0';
  snprintf(out, size, "%s.%s", value, leaf);
}

/* Saved after every line, so a program that stops shows where. */
static void save_log(void)
{
  xosfile_save_stamped(log_name, 0xFFF, (byte const *)log_text, (byte const *)log_text + log_length);
}

static void log_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void log_line(const char *fmt, ...)
{
  va_list ap;
  int     n;

  va_start(ap, fmt);
  n = vsnprintf(log_text + log_length, sizeof log_text - (size_t)log_length, fmt, ap);
  va_end(ap);
  if (n > 0 && log_length + n < (int)sizeof log_text)
    log_length += n;
}

static void check(int ok, const char *what, const char *detail)
{
  log_line("%s: %s%s%s\n", ok ? "ok  " : "FAIL", what, detail[0] ? " " : "", detail);
  if (!ok)
    failures++;
  save_log();
}

int main(int argc, char **argv)
{
  const char *name = data_name;
  static const byte data[] = "OSLib on RiscOS-64: 0123456789";
  static byte back[64];
  char       detail[300];
  os_error  *e;
  os_f       f;
  bits       load, exec;
  int        size, unwritten;
  fileswitch_attr attr;
  fileswitch_object_type type;

  make_name(log_name, sizeof log_name, "log");
  make_name(data_name, sizeof data_name, "data");
  (void)argv;
  (void)argc;
  log_line("oslibtest started\n");
  save_log();

  /* osfile: save, read the catalogue information, delete. */
  e = xosfile_save_stamped(name, 0xFFF, data, data + sizeof data);
  check(e == NULL, "xosfile_save_stamped", e ? e->errmess : "");
  type = osfile_read(name, &load, &exec, &size, &attr);
  snprintf(detail, sizeof detail, "type %d size %d filetype &%03X", (int)type, size,
           (load >> osfile_FILE_TYPE_SHIFT) & 0xFFF);
  check(type == osfile_IS_FILE && size == (int)sizeof data && ((load >> 8) & 0xFFF) == 0xFFF,
        "osfile_read", detail);

  /* osfind and osgbpb and osargs: open, read the extent, read back, close. */
  f = osfind_openin(osfind_NO_PATH, name, NULL);
  check(f != 0, "osfind_openin", "");
  snprintf(detail, sizeof detail, "extent %d", osargs_read_ext(f));
  check(osargs_read_ext(f) == (int)sizeof data, "osargs_read_ext", detail);
  unwritten = osgbpb_read(f, back, (int)sizeof data);
  check(unwritten == 0 && memcmp(back, data, sizeof data) == 0, "osgbpb_read", "");
  osfind_close(f);

  /* osfile_delete, and what an error looks like through the x form. */
  osfile_delete(name, &load, &exec, &size, &attr);
  e = xosfile_read(name, &type, &load, &exec, &size, &attr);
  check(e == NULL && type == osfile_NOT_FOUND, "deleted", "");
  e = xosfind_openin(osfind_NO_PATH | osfind_ERROR_IF_ABSENT, "ADFS::HardDisc.$.Scratch.nothing.here", NULL, &f);
  snprintf(detail, sizeof detail, "error &%X \"%s\"", e ? e->errnum : 0, e ? e->errmess : "");
  check(e != NULL, "xosfind_openin of a missing file gives an error", detail);

  /* os: the clock, a variable, OS_Byte, a module, the territory. */
  {
    os_t t = os_read_monotonic_time();
    snprintf(detail, sizeof detail, "%d cs", (int)t);
    check(t > 0, "os_read_monotonic_time", detail);
  }
  {
    char value[80];
    int  used = 0;
    os_var_type vt;
    int  context;
    e = xos_read_var_val("Scratch$Dir", value, sizeof value - 1, 0, os_VARTYPE_STRING, &used, &context, &vt);
    value[used < 0 ? 0 : used] = '\0';
    snprintf(detail, sizeof detail, "Scratch$Dir = %s", value);
    check(e == NULL && used > 0, "xos_read_var_val", detail);
  }
  {
    int r1 = 0, r2 = 0;
    e = xos_byte(osbyte_VERSION, 1, 0, &r1, &r2);    /* R1 = 1: the version number */
    snprintf(detail, sizeof detail, "OS version byte &%02X", r1);
    check(e == NULL && r1 != 0, "xos_byte (OS version)", detail);
  }
  {
    int module_no = 0, instance = 0, n = 0;
    byte *module;
    void *workspace;
    char *postfix;
    while (n < 4 && !xosmodule_enumerate(module_no, instance, &module_no, &instance, &module, &workspace, &postfix) &&
           module_no != -1)
      n++;
    snprintf(detail, sizeof detail, "%d module instances read", n);
    check(n > 0, "xosmodule_enumerate", detail);
  }
  {
    territory_t territory = 0;
    e = xterritory_number(&territory);
    snprintf(detail, sizeof detail, "territory %d", (int)territory);
    check(e == NULL, "xterritory_number", detail);
  }

  log_line("oslibtest: %d failures\n", failures);
  save_log();
  return failures != 0;
}
