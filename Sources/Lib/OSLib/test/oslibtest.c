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
 * It writes a line for each check to the log file (argv[1], or
 * <Scratch$Dir>.oslibtest.log) and prints "oslibtest: N failures".
 */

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

static FILE *log_file;
static int   failures;

static void check(int ok, const char *what, const char *detail)
{
  fprintf(log_file, "%s: %s%s%s\n", ok ? "ok  " : "FAIL", what, detail[0] ? " " : "", detail);
  if (!ok)
    failures++;
}

int main(int argc, char **argv)
{
  const char *name = "<Scratch$Dir>.oslibtest.data";
  static const byte data[] = "OSLib on RiscOS-64: 0123456789";
  static byte back[64];
  char       detail[300];
  os_error  *e;
  os_f       f;
  bits       load, exec;
  int        size, unwritten;
  fileswitch_attr attr;
  fileswitch_object_type type;

  log_file = fopen(argc > 1 ? argv[1] : "<Scratch$Dir>.oslibtest.log", "w");
  if (log_file == NULL)
    return 1;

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
  e = xosfind_openin(osfind_NO_PATH | osfind_ERROR_IF_ABSENT, "<Scratch$Dir>.nothing.here", NULL, &f);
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
    e = xos_byte(osbyte_VERSION, 0, 0, &r1, &r2);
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

  fprintf(log_file, "oslibtest: %d failures\n", failures);
  fclose(log_file);
  return failures != 0;
}
