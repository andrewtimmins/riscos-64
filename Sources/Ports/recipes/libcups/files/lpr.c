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

/* lpr.c: lpr and lp for !Unix, on libcups (and so on PrintSpool): the
 * files named, or standard input, put on the print queue.  The options
 * people use: lpr -P printer -# copies -T title -o key=value; lp -d
 * printer -n copies -t title -o key=value.  Standard input is gathered in
 * a file first (Create-Job and its document). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct { char *name, *value; } cups_option_t;
typedef struct { char *name, *instance; int is_default, num_options; cups_option_t *options; } cups_dest_t;

int          cupsPrintFile(const char *, const char *, const char *, int, cups_option_t *);
int          cupsAddOption(const char *, const char *, int, cups_option_t **);
int          cupsParseOptions(const char *, int, cups_option_t **);
const char  *cupsGetDefault(void);
const char  *cupsLastErrorString(void);
cups_dest_t *cupsGetNamedDest(void *, const char *, const char *);
int          cupsCreateDestJob(void *, cups_dest_t *, void *, int *, const char *, int, cups_option_t *);
int          cupsStartDestDocument(void *, cups_dest_t *, void *, int, const char *, const char *, int,
                                   cups_option_t *, int);
int          cupsWriteRequestData(void *, const char *, size_t);
int          cupsFinishDestDocument(void *, cups_dest_t *, void *);

int main(int argc, char **argv)
{
  const char    *me = strrchr(argv[0], '/') != NULL ? strrchr(argv[0], '/') + 1 : argv[0];
  int            lp = strcmp(me, "lp") == 0, c, n = 0, files = 0, id = 0;
  const char    *printer = getenv(lp ? "LPDEST" : "PRINTER"), *title = NULL;
  cups_option_t *o = NULL;

  while ((c = getopt(argc, argv, lp ? "d:n:t:o:" : "P:#:T:o:")) != -1)
    switch (c) {
    case 'd': case 'P': printer = optarg; break;
    case 'n': case '#': n = cupsAddOption("copies", optarg, n, &o); break;
    case 't': case 'T': title = optarg; break;
    case 'o': n = cupsParseOptions(optarg, n, &o); break;
    default:
      fprintf(stderr, lp ? "Usage: lp [-d printer] [-n copies] [-t title] [-o option=value] [file ...]\n"
                         : "Usage: lpr [-P printer] [-# copies] [-T title] [-o option=value] [file ...]\n");
      return 1;
    }
  if (printer == NULL)
    printer = cupsGetDefault();
  if (printer == NULL) {
    fprintf(stderr, "%s: no printer (add one on the Printers page)\n", me);
    return 1;
  }
  for (int i = optind; i < argc; i++, files++) {
    id = cupsPrintFile(printer, argv[i], title != NULL ? title : argv[i], n, o);
    if (id == 0) {
      fprintf(stderr, "%s: %s: %s\n", me, argv[i], cupsLastErrorString());
      return 1;
    }
  }
  if (files == 0) {
    cups_dest_t *d = cupsGetNamedDest(NULL, printer, NULL);
    char         buf[16384];
    size_t       got;
    if (d == NULL || cupsCreateDestJob(NULL, d, NULL, &id, title != NULL ? title : "(stdin)", n, o) != 0 ||
        cupsStartDestDocument(NULL, d, NULL, id, "(stdin)", "application/octet-stream", 0, NULL, 1) != 100) {
      fprintf(stderr, "%s: %s\n", me, cupsLastErrorString());
      return 1;
    }
    while ((got = fread(buf, 1, sizeof buf, stdin)) > 0)
      cupsWriteRequestData(NULL, buf, got);
    if (cupsFinishDestDocument(NULL, d, NULL) != 0) {
      fprintf(stderr, "%s: %s\n", me, cupsLastErrorString());
      return 1;
    }
  }
  if (lp)
    printf("request id is %s-%d (%d file(s))\n", printer, id, files > 0 ? files : 1);
  return 0;
}
