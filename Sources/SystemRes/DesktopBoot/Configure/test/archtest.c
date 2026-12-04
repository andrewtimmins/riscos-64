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

/* archtest: the Archives page's text (c.archfiles), on this computer: its
 * reading of *ArchiveFormats (Doc.Plans.Archives 2: one line a format,
 * "<Name> on" or "<Name> off"), the command Set runs and the boot file it
 * writes. */

#include <stdio.h>
#include <string.h>

#include "archfiles.h"

static int checks, failed;

static void check(int ok, const char *what)
{
  checks++;
  if (!ok) {
    failed++;
    printf("archtest: FAILED: %s\n", what);
  }
}

static void all(bool on[ARCHFILES_FORMATS], bool to)
{
  for (unsigned i = 0; i < ARCHFILES_FORMATS; i++)
    on[i] = to;
}

int main(void)
{
  bool on[ARCHFILES_FORMATS];
  char line[200], text[400];

  check(strcmp(archfiles_names[0], "Zip") == 0 && strcmp(archfiles_names[7], "ISO") == 0,
        "the names in the page's order, as the module spells them");

  all(on, true);
  check(archfiles_parse("Zip on\nArchive off\nTar on\nGZip on\nBZip2 off\n7z on\nRAR off\n"
                        "ISO on\n", on),
        "the module's list is read");
  check(on[0] && !on[1] && on[2] && on[3] && !on[4] && on[5] && !on[6] && on[7],
        "each format's on or off");

  all(on, true);
  check(archfiles_parse("Zip off\r\n  iso   OFF\r\n", on) && !on[0] && !on[7] && on[1],
        "CR LF, spaces and case; the others kept");
  all(on, true);
  check(!archfiles_parse("File 'ArchiveFormats' not found\n", on) && on[0] && on[7],
        "an error's text names no format");
  check(!archfiles_parse("", on) && !archfiles_parse(NULL, on), "nothing at all");
  check(!archfiles_parse("Zip maybe\n", on) && on[0], "neither on nor off is not a line");

  all(on, true);
  archfiles_command(line, sizeof line, on);
  check(strcmp(line, "ArchiveFormats Zip Archive Tar GZip BZip2 7z RAR ISO") == 0,
        "all on: every name");
  all(on, false);
  archfiles_command(line, sizeof line, on);
  check(strcmp(line, "ArchiveFormats None") == 0, "all off: None");
  on[2] = on[6] = true;
  archfiles_command(line, sizeof line, on);
  check(strcmp(line, "ArchiveFormats Tar RAR") == 0, "some on: those, in order");

  archfiles_boot(text, sizeof text, on);
  check(text[0] == '|' && strstr(text, "\nArchiveFormats Tar RAR\n") != NULL &&
        text[strlen(text) - 1] == '\n',
        "the boot file: a comment line, then the command");
  archfiles_command(line, 10, on);
  check(strlen(line) == 9, "a short buffer is cut, not overrun");

  printf("archtest: %d checks, %d failed\n", checks, failed);
  return failed != 0;
}
